#pragma once

#include <cmath>
#include <cstdint>

namespace zls {

constexpr float PI = 3.14159265358979323846f;
constexpr uint32_t PSP_SCR_WIDTH = 480;
constexpr uint32_t PSP_SCR_HEIGHT = 272;
constexpr uint32_t PSP_BUF_WIDTH = 512;

constexpr uint32_t rgba8(uint8_t r, uint8_t g, uint8_t b, uint8_t a = 255) {
    return (static_cast<uint32_t>(a) << 24) |
           (static_cast<uint32_t>(b) << 16) |
           (static_cast<uint32_t>(g) << 8)  |
           static_cast<uint32_t>(r);
}

inline float clampf(float v, float minVal, float maxVal) {
    if (v < minVal) return minVal;
    if (v > maxVal) return maxVal;
    return v;
}

inline int clampi(int v, int minVal, int maxVal) {
    if (v < minVal) return minVal;
    if (v > maxVal) return maxVal;
    return v;
}

inline float lerpf(float a, float b, float t) {
    return a + (b - a) * t;
}

inline uint32_t lerpColor(uint32_t c0, uint32_t c1, float t) {
    t = clampf(t, 0.0f, 1.0f);
    uint8_t r0 = c0 & 0xFF, g0 = (c0 >> 8) & 0xFF, b0 = (c0 >> 16) & 0xFF, a0 = (c0 >> 24) & 0xFF;
    uint8_t r1 = c1 & 0xFF, g1 = (c1 >> 8) & 0xFF, b1 = (c1 >> 16) & 0xFF, a1 = (c1 >> 24) & 0xFF;
    return rgba8(
        static_cast<uint8_t>(r0 + (r1 - r0) * t),
        static_cast<uint8_t>(g0 + (g1 - g0) * t),
        static_cast<uint8_t>(b0 + (b1 - b0) * t),
        static_cast<uint8_t>(a0 + (a1 - a0) * t)
    );
}

struct Vec3 {
    float x;
    float y;
    float z;

    Vec3() : x(0.0f), y(0.0f), z(0.0f) {}
    Vec3(float x_, float y_, float z_) : x(x_), y(y_), z(z_) {}

    Vec3 operator+(const Vec3& o) const { return Vec3(x + o.x, y + o.y, z + o.z); }
    Vec3 operator-(const Vec3& o) const { return Vec3(x - o.x, y - o.y, z - o.z); }
    Vec3 operator*(float s) const { return Vec3(x * s, y * s, z * s); }

    Vec3& operator+=(const Vec3& o) {
        x += o.x;
        y += o.y;
        z += o.z;
        return *this;
    }

    float lengthSq() const { return x * x + y * y + z * z; }
    float length() const { return std::sqrt(lengthSq()); }

    float distXZ(const Vec3& o) const {
        const float dx = x - o.x;
        const float dz = z - o.z;
        return std::sqrt(dx * dx + dz * dz);
    }

    float distSqXZ(const Vec3& o) const {
        const float dx = x - o.x;
        const float dz = z - o.z;
        return dx * dx + dz * dz;
    }

    Vec3 normalized() const {
        float len = length();
        if (len > 0.00001f) {
            float inv = 1.0f / len;
            return Vec3(x * inv, y * inv, z * inv);
        }
        return Vec3(0.0f, 0.0f, 0.0f);
    }
};

inline Vec3 crossVec(const Vec3& a, const Vec3& b) {
    return Vec3(
        a.y * b.z - a.z * b.y,
        a.z * b.x - a.x * b.z,
        a.x * b.y - a.y * b.x
    );
}

inline float dotVec(const Vec3& a, const Vec3& b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

struct AABB {
    float minX, minY, minZ;
    float maxX, maxY, maxZ;

    bool intersects(const AABB& o) const {
        return (minX < o.maxX && maxX > o.minX) &&
               (minY < o.maxY && maxY > o.minY) &&
               (minZ < o.maxZ && maxZ > o.minZ);
    }
};

struct FastRng {
    uint32_t state = 0x13579BDFu;

    void seed(uint32_t s) { state = s ? s : 0x13579BDFu; }

    uint32_t nextU32() {
        uint32_t x = state;
        x ^= x << 13;
        x ^= x >> 17;
        x ^= x << 5;
        state = x;
        return x;
    }

    float nextFloat() {
        return static_cast<float>(nextU32() & 0xFFFFu) / 65535.0f;
    }

    float range(float lo, float hi) {
        return lo + (hi - lo) * nextFloat();
    }

    int rangeInt(int lo, int hiInclusive) {
        if (hiInclusive <= lo) return lo;
        return lo + static_cast<int>(nextU32() % static_cast<uint32_t>(hiInclusive - lo + 1));
    }
};

} // namespace zls
