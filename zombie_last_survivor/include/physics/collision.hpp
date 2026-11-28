#pragma once

#include "core/types.hpp"
#include <cstdint>

namespace zls {

constexpr uint32_t MAX_STATIC_COLLIDERS = 256;
constexpr uint32_t MAX_DYNAMIC_COLLIDERS = 64;

class CollisionWorld {
public:
    void clearStatic();
    void clearDynamic();

    bool addStaticBox(const Vec3& minPt, const Vec3& maxPt);
    bool addDynamicBox(const Vec3& minPt, const Vec3& maxPt);

    void moveAndSlide(Vec3& feetPos, Vec3& velocity, float radius, float height,
                      float dt, bool& outGrounded) const;

    bool collidesXZ(const Vec3& pos, float radius, float height) const;
    bool raycastHit(const Vec3& origin, const Vec3& dir, float maxDist, float& outDist) const;

    uint32_t staticCount() const { return m_staticCount; }
    uint32_t dynamicCount() const { return m_dynamicCount; }

private:
    AABB makeEntityBox(const Vec3& feetPos, float radius, float height) const;
    bool checkOverlap(const AABB& box) const;

    AABB m_static[MAX_STATIC_COLLIDERS]{};
    AABB m_dynamic[MAX_DYNAMIC_COLLIDERS]{};
    uint32_t m_staticCount = 0;
    uint32_t m_dynamicCount = 0;
};

} // namespace zls
