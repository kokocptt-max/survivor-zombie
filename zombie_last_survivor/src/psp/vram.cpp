#include "psp/vram.hpp"
#include <pspgu.h>

namespace {
uint32_t g_staticVramOffset = 0;

uint32_t getPixelSize(int psm) {
    switch (psm) {
        case GU_PSM_5650:
        case GU_PSM_5551:
        case GU_PSM_4444:
        case GU_PSM_T16: return 2;
        case GU_PSM_8888:
        case GU_PSM_T32: return 4;
        default: return 4;
    }
}
} // namespace

namespace zls {

void* allocStaticVramBuffer(uint32_t width, uint32_t height, int psm) {
    uint32_t bytes = width * height * getPixelSize(psm);
    uint32_t alignedOffset = (g_staticVramOffset + 63u) & ~63u;
    g_staticVramOffset = alignedOffset + bytes;
    return reinterpret_cast<void*>(static_cast<uintptr_t>(alignedOffset));
}

uint32_t getVramUsedBytes() {
    return g_staticVramOffset;
}

} // namespace zls
