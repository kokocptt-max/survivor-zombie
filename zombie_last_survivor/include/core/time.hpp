#pragma once
#include <cstdint>

namespace zls {

class GameClock {
public:
    void init();
    float tick();

private:
    uint64_t m_lastTick = 0;
    uint32_t m_tickResolution = 1000000;
};

} // namespace zls
