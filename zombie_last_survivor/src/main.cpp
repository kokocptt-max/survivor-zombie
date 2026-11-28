#include <pspkernel.h>
#include <psppower.h>

#include "core/time.hpp"
#include "game/game_engine.hpp"
#include "psp/callbacks.hpp"
#include "psp/input.hpp"

PSP_MODULE_INFO("ZombieLastSurvivor", 0, 1, 0);
PSP_MAIN_THREAD_ATTR(THREAD_ATTR_USER | THREAD_ATTR_VFPU);
PSP_HEAP_SIZE_KB(14336);

int main() {
    scePowerSetClockFrequency(333, 333, 166);
    zls::setupCallbacks();

    zls::InputSystem input;
    input.init();

    zls::GameEngine engine;
    if (!engine.init()) {
        sceKernelExitGame();
        return 1;
    }

    zls::GameClock clock;
    clock.init();
    float elapsedSec = 0.0f;

    while (zls::isRunning()) {
        const float dt = clock.tick();
        elapsedSec += dt;

        input.update(engine.isMenuOpen(), engine.isInVehicle());
        engine.update(input.state(), dt);
        engine.render(elapsedSec);
    }

    engine.shutdown();
    sceKernelExitGame();
    return 0;
}
