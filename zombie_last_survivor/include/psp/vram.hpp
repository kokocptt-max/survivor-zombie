#pragma once
#include <cstdint>

namespace zls {
void* allocStaticVramBuffer(uint32_t width, uint32_t height, int psm);
uint32_t getVramUsedBytes();
} // namespace zls
