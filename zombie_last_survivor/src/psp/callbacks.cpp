#include "psp/callbacks.hpp"
#include <pspkernel.h>

namespace {
volatile int g_running = 1;

int exitCallback(int, int, void*) {
    g_running = 0;
    return 0;
}

int callbackThread(SceSize, void*) {
    int cbid = sceKernelCreateCallback("Exit Callback", exitCallback, nullptr);
    sceKernelRegisterExitCallback(cbid);
    sceKernelSleepThreadCB();
    return 0;
}
} // namespace

namespace zls {

int setupCallbacks() {
    int thid = sceKernelCreateThread("update_thread", callbackThread, 0x11, 0xFA0, 0, nullptr);
    if (thid >= 0) sceKernelStartThread(thid, 0, nullptr);
    return thid;
}

bool isRunning() {
    return g_running != 0;
}

} // namespace zls
