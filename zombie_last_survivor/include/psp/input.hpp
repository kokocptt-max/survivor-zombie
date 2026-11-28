#pragma once
#include <pspctrl.h>

namespace zls {

enum class ControlScheme {
    FaceLookAnalogMove = 0,
    AnalogLookDpadMove = 1
};

struct InputState {
    float moveX = 0.0f;
    float moveZ = 0.0f;
    float lookX = 0.0f;
    float lookY = 0.0f;

    bool fireHeld = false;
    bool firePressed = false;
    bool aimHeld = false;
    bool jumpPressed = false;
    bool sprintHeld = false;
    bool interactPressed = false;
    bool reloadOrUsePressed = false;
    bool nextItemPressed = false;
    bool hornPressed = false;
    bool menuTogglePressed = false;

    unsigned int rawButtons = 0;
    unsigned int newlyPressed = 0;
    ControlScheme scheme = ControlScheme::FaceLookAnalogMove;
};

class InputSystem {
public:
    void init();
    void update(bool inMenu, bool inVehicle);

    const InputState& state() const { return m_state; }

private:
    SceCtrlData m_pad{};
    unsigned int m_prevButtons = 0;
    ControlScheme m_scheme = ControlScheme::FaceLookAnalogMove;
    bool m_aimToggle = false;
    InputState m_state{};
};

} // namespace zls
