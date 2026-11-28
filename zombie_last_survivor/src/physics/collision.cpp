#include "physics/collision.hpp"
#include <algorithm>

namespace zls {

void CollisionWorld::clearStatic() { m_staticCount = 0; }
void CollisionWorld::clearDynamic() { m_dynamicCount = 0; }

bool CollisionWorld::addStaticBox(const Vec3& minPt, const Vec3& maxPt) {
    if (m_staticCount >= MAX_STATIC_COLLIDERS) return false;
    m_static[m_staticCount++] = AABB{ minPt.x, minPt.y, minPt.z, maxPt.x, maxPt.y, maxPt.z };
    return true;
}

bool CollisionWorld::addDynamicBox(const Vec3& minPt, const Vec3& maxPt) {
    if (m_dynamicCount >= MAX_DYNAMIC_COLLIDERS) return false;
    m_dynamic[m_dynamicCount++] = AABB{ minPt.x, minPt.y, minPt.z, maxPt.x, maxPt.y, maxPt.z };
    return true;
}

AABB CollisionWorld::makeEntityBox(const Vec3& feetPos, float radius, float height) const {
    return AABB{
        feetPos.x - radius, feetPos.y, feetPos.z - radius,
        feetPos.x + radius, feetPos.y + height, feetPos.z + radius
    };
}

bool CollisionWorld::checkOverlap(const AABB& box) const {
    for (uint32_t i = 0; i < m_staticCount; ++i) {
        if (box.intersects(m_static[i])) return true;
    }
    for (uint32_t i = 0; i < m_dynamicCount; ++i) {
        if (box.intersects(m_dynamic[i])) return true;
    }
    return false;
}

bool CollisionWorld::collidesXZ(const Vec3& pos, float radius, float height) const {
    return checkOverlap(makeEntityBox(pos, radius, height));
}

void CollisionWorld::moveAndSlide(Vec3& feetPos, Vec3& velocity, float radius, float height,
                                  float dt, bool& outGrounded) const {
    constexpr float EPS = 0.001f;

    auto resolveList = [&](const AABB* list, uint32_t count, int axis, float delta) {
        AABB box = makeEntityBox(feetPos, radius, height);
        for (uint32_t i = 0; i < count; ++i) {
            const AABB& c = list[i];
            if (!box.intersects(c)) continue;
            if (axis == 0) {
                feetPos.x = (delta > 0.0f) ? (c.minX - radius - EPS) : (c.maxX + radius + EPS);
                velocity.x = 0.0f;
            } else if (axis == 2) {
                feetPos.z = (delta > 0.0f) ? (c.minZ - radius - EPS) : (c.maxZ + radius + EPS);
                velocity.z = 0.0f;
            } else {
                if (delta <= 0.0f) {
                    feetPos.y = c.maxY;
                    velocity.y = 0.0f;
                    outGrounded = true;
                } else {
                    feetPos.y = c.minY - height - EPS;
                    velocity.y = 0.0f;
                }
            }
            box = makeEntityBox(feetPos, radius, height);
        }
    };

    const float dx = velocity.x * dt;
    if (dx != 0.0f) {
        feetPos.x += dx;
        resolveList(m_static, m_staticCount, 0, dx);
        resolveList(m_dynamic, m_dynamicCount, 0, dx);
    }

    const float dz = velocity.z * dt;
    if (dz != 0.0f) {
        feetPos.z += dz;
        resolveList(m_static, m_staticCount, 2, dz);
        resolveList(m_dynamic, m_dynamicCount, 2, dz);
    }

    outGrounded = false;
    const float dy = velocity.y * dt;
    feetPos.y += dy;
    if (feetPos.y <= 0.0f) {
        feetPos.y = 0.0f;
        if (velocity.y < 0.0f) velocity.y = 0.0f;
        outGrounded = true;
    }
    resolveList(m_static, m_staticCount, 1, dy);
    resolveList(m_dynamic, m_dynamicCount, 1, dy);
}

static bool rayVsAABB(const Vec3& o, const Vec3& d, const AABB& b, float maxDist, float& outT) {
    float tmin = 0.0f;
    float tmax = maxDist;
    const float orig[3] = { o.x, o.y, o.z };
    const float dir[3]  = { d.x, d.y, d.z };
    const float bmin[3] = { b.minX, b.minY, b.minZ };
    const float bmax[3] = { b.maxX, b.maxY, b.maxZ };

    for (int a = 0; a < 3; ++a) {
        if (std::fabs(dir[a]) < 1e-6f) {
            if (orig[a] < bmin[a] || orig[a] > bmax[a]) return false;
        } else {
            float inv = 1.0f / dir[a];
            float t1 = (bmin[a] - orig[a]) * inv;
            float t2 = (bmax[a] - orig[a]) * inv;
            if (t1 > t2) std::swap(t1, t2);
            if (t1 > tmin) tmin = t1;
            if (t2 < tmax) tmax = t2;
            if (tmin > tmax) return false;
        }
    }
    outT = tmin;
    return true;
}

bool CollisionWorld::raycastHit(const Vec3& origin, const Vec3& dir, float maxDist, float& outDist) const {
    bool hit = false;
    float best = maxDist;
    float t = 0.0f;

    for (uint32_t i = 0; i < m_staticCount; ++i) {
        if (rayVsAABB(origin, dir, m_static[i], best, t)) {
            best = t;
            hit = true;
        }
    }
    for (uint32_t i = 0; i < m_dynamicCount; ++i) {
        if (rayVsAABB(origin, dir, m_dynamic[i], best, t)) {
            best = t;
            hit = true;
        }
    }
    outDist = best;
    return hit;
}

} // namespace zls
