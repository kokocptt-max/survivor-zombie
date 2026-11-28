#include "psp/input.hpp"
#include "core/types.hpp"
#include <cmath>

namespace {
float normalizeAnalogAxis(unsigned char raw, unsigned char deadzone) {
    int centered = static_cast<int>(raw) - 128;
    int absVal = (centered < 0) ? -centered : centered;
    if (absVal <= static_cast<int>(deadzone)) return 0.0f;
    float sign = (centered < 0) ? -1.0f : 1.0f;
    float range = 127.0f - static_cast<float>(deadzone);
    float mag = (static_cast<float>(absVal) - static_cast<float>(deadzone)) / range;
    return sign * zls::clampf(mag, 0.0f, 1.0f);
}
} // namespace

namespace zls {

void InputSystem::init() {
    sceCtrlSetSamplingCycle(0);
    sceCtrlSetSamplingMode(PSP_CTRL_MODE_ANALOG);
    m_prevButtons = 0;
    m_scheme = ControlScheme::FaceLookAnalogMove;
    m_aimToggle = false;
}

void InputSystem::update(bool inMenu, bool inVehicle) {
    sceCtrlReadBufferPositive(&m_pad, 1);

    const unsigned int buttons = m_pad.Buttons;
    const unsigned int newly = buttons & (~m_prevButtons);
    m_prevButtons = buttons;

    m_state = InputState{};
    m_state.rawButtons = buttons;
    m_state.newlyPressed = newly;

    if (newly & PSP_CTRL_SELECT) {
        m_scheme = (m_scheme == ControlScheme::FaceLookAnalogMove)
                       ? ControlScheme::AnalogLookDpadMove
                       : ControlScheme::FaceLookAnalogMove;
        m_aimToggle = false;
    }
    m_state.scheme = m_scheme;
    m_state.menuTogglePressed = (newly & PSP_CTRL_START) != 0;

    if (inMenu) {
        return;
    }

    constexpr unsigned char ANALOG_DEADZONE = 20;
    const float analogX = normalizeAnalogAxis(m_pad.Lx, ANALOG_DEADZONE);
    const float analogY = -normalizeAnalogAxis(m_pad.Ly, ANALOG_DEADZONE);

    if (inVehicle) {
        m_state.moveX = analogX;
        m_state.fireHeld = (buttons & PSP_CTRL_RTRIGGER) != 0; // Gas
        m_state.aimHeld  = (buttons & PSP_CTRL_LTRIGGER) != 0; // Rem / Mundur
        m_state.interactPressed = (newly & PSP_CTRL_DOWN) != 0 || (newly & PSP_CTRL_CIRCLE) != 0;
        m_state.hornPressed = (newly & PSP_CTRL_LEFT) != 0 || (newly & PSP_CTRL_SQUARE) != 0;
        if (buttons & PSP_CTRL_SQUARE) m_state.lookX -= 0.7f;
        if (buttons & PSP_CTRL_CIRCLE) m_state.lookX += 0.7f;
        return;
    }

    if (m_scheme == ControlScheme::FaceLookAnalogMove) {
        m_state.moveX = analogX;
        m_state.moveZ = analogY;

        if (buttons & PSP_CTRL_SQUARE)   m_state.lookX -= 1.0f;
        if (buttons & PSP_CTRL_CIRCLE)   m_state.lookX += 1.0f;
        if (buttons & PSP_CTRL_TRIANGLE) m_state.lookY += 1.0f;
        if (buttons & PSP_CTRL_CROSS)    m_state.lookY -= 1.0f;

        if (newly & PSP_CTRL_LEFT) {
            m_aimToggle = !m_aimToggle;
        }
        m_state.aimHeld = m_aimToggle;
        m_state.jumpPressed = (newly & PSP_CTRL_LTRIGGER) != 0;
        m_state.fireHeld = (buttons & PSP_CTRL_RTRIGGER) != 0;
        m_state.firePressed = (newly & PSP_CTRL_RTRIGGER) != 0;
        m_state.interactPressed = (newly & PSP_CTRL_DOWN) != 0;
        m_state.reloadOrUsePressed = (newly & PSP_CTRL_UP) != 0;
        m_state.nextItemPressed = (newly & PSP_CTRL_RIGHT) != 0;

        // Sprint otomatis saat analog didorong penuh ke depan (dan tidak sedang aim)
        m_state.sprintHeld = (!m_aimToggle) && (analogY > 0.85f);
    } else {
        if (buttons & PSP_CTRL_LEFT)  m_state.moveX -= 1.0f;
        if (buttons & PSP_CTRL_RIGHT) m_state.moveX += 1.0f;
        if (buttons & PSP_CTRL_UP)    m_state.moveZ += 1.0f;
        if (buttons & PSP_CTRL_DOWN)  m_state.moveZ -= 1.0f;

        m_state.lookX = analogX;
        m_state.lookY = analogY;

        m_state.aimHeld = (buttons & PSP_CTRL_LTRIGGER) != 0;
        m_state.fireHeld = (buttons & PSP_CTRL_RTRIGGER) != 0;
        m_state.firePressed = (newly & PSP_CTRL_RTRIGGER) != 0;
        m_state.jumpPressed = (newly & PSP_CTRL_CROSS) != 0;
        m_state.interactPressed = (newly & PSP_CTRL_CIRCLE) != 0;
        m_state.reloadOrUsePressed = (newly & PSP_CTRL_SQUARE) != 0;
        m_state.nextItemPressed = (newly & PSP_CTRL_TRIANGLE) != 0;
        m_state.sprintHeld = (!m_state.aimHeld) && ((buttons & PSP_CTRL_UP) != 0) && ((buttons & PSP_CTRL_LTRIGGER) == 0);
    }

    m_state.lookX = clampf(m_state.lookX, -1.0f, 1.0f);
    m_state.lookY = clampf(m_state.lookY, -1.0f, 1.0f);
}

} // namespace zls
