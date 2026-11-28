#include "core/time.hpp"
#include <psprtc.h>

namespace zls {

void GameClock::init() {
    m_tickResolution = sceRtcGetTickResolution();
    if (m_tickResolution == 0) m_tickResolution = 1000000;
    sceRtcGetCurrentTick(&m_lastTick);
}

float GameClock::tick() {
    uint64_t currentTick = 0;
    sceRtcGetCurrentTick(&currentTick);
    uint64_t deltaTicks = currentTick - m_lastTick;
    m_lastTick = currentTick;

    float dt = static_cast<float>(deltaTicks) / static_cast<float>(m_tickResolution);
    if (dt < 0.0001f) dt = 0.0001f;
    if (dt > 0.05f)   dt = 0.05f;
    return dt;
}

} // namespace zls
