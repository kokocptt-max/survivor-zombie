#include "graphics/mesh_builder.hpp"

#include <pspkernel.h>
#include <malloc.h>
#include <cstdlib>

namespace zls {

StaticMeshBuffer::~StaticMeshBuffer() {
    if (m_vertices) {
        std::free(m_vertices);
        m_vertices = nullptr;
    }
    m_count = 0;
    m_capacity = 0;
}

bool StaticMeshBuffer::init(uint32_t maxVertices) {
    if (m_vertices) {
        std::free(m_vertices);
        m_vertices = nullptr;
    }
    m_count = 0;
    m_capacity = maxVertices;
    m_vertices = static_cast<Vertex3D*>(memalign(16, sizeof(Vertex3D) * maxVertices));
    return m_vertices != nullptr;
}

void StaticMeshBuffer::clear() {
    m_count = 0;
}

void StaticMeshBuffer::addTriangle(const Vec3& a, const Vec3& b, const Vec3& c,
                                   const Vec3& normal, uint32_t color) {
    if (!m_vertices || (m_count + 3) > m_capacity) return;
    m_vertices[m_count++] = Vertex3D{ color, normal.x, normal.y, normal.z, a.x, a.y, a.z };
    m_vertices[m_count++] = Vertex3D{ color, normal.x, normal.y, normal.z, b.x, b.y, b.z };
    m_vertices[m_count++] = Vertex3D{ color, normal.x, normal.y, normal.z, c.x, c.y, c.z };
}

void StaticMeshBuffer::addQuadCW(const Vec3& bl, const Vec3& tl, const Vec3& tr, const Vec3& br,
                                 const Vec3& normal, uint32_t color) {
    addTriangle(bl, tl, tr, normal, color);
    addTriangle(bl, tr, br, normal, color);
}

void StaticMeshBuffer::addBox(const Vec3& minPt, const Vec3& maxPt, uint32_t color, bool includeBottom) {
    const float x0 = minPt.x, y0 = minPt.y, z0 = minPt.z;
    const float x1 = maxPt.x, y1 = maxPt.y, z1 = maxPt.z;

    addQuadCW(Vec3(x0, y0, z1), Vec3(x0, y1, z1), Vec3(x1, y1, z1), Vec3(x1, y0, z1), Vec3(0, 0, 1), color);
    addQuadCW(Vec3(x1, y0, z0), Vec3(x1, y1, z0), Vec3(x0, y1, z0), Vec3(x0, y0, z0), Vec3(0, 0, -1), color);
    addQuadCW(Vec3(x1, y0, z1), Vec3(x1, y1, z1), Vec3(x1, y1, z0), Vec3(x1, y0, z0), Vec3(1, 0, 0), color);
    addQuadCW(Vec3(x0, y0, z0), Vec3(x0, y1, z0), Vec3(x0, y1, z1), Vec3(x0, y0, z1), Vec3(-1, 0, 0), color);
    addQuadCW(Vec3(x0, y1, z1), Vec3(x0, y1, z0), Vec3(x1, y1, z0), Vec3(x1, y1, z1), Vec3(0, 1, 0), color);
    if (includeBottom) {
        addQuadCW(Vec3(x0, y0, z0), Vec3(x0, y0, z1), Vec3(x1, y0, z1), Vec3(x1, y0, z0), Vec3(0, -1, 0), color);
    }
}

void StaticMeshBuffer::addPyramid(const Vec3& baseMin, const Vec3& baseMax, float apexY,
                                  uint32_t color, bool includeBottom) {
    const float x0 = baseMin.x, y0 = baseMin.y, z0 = baseMin.z;
    const float x1 = baseMax.x, z1 = baseMax.z;
    const Vec3 apex((x0 + x1) * 0.5f, apexY, (z0 + z1) * 0.5f);

    const Vec3 c01(x0, y0, z1);
    const Vec3 c11(x1, y0, z1);
    const Vec3 c10(x1, y0, z0);
    const Vec3 c00(x0, y0, z0);

    auto addSlope = [&](const Vec3& bl, const Vec3& br) {
        Vec3 n = crossVec(br - bl, apex - bl).normalized();
        addTriangle(bl, apex, br, n, color);
    };
    addSlope(c01, c11);
    addSlope(c11, c10);
    addSlope(c10, c00);
    addSlope(c00, c01);
    if (includeBottom) {
        addQuadCW(c00, c01, c11, c10, Vec3(0, -1, 0), color);
    }
}

void StaticMeshBuffer::flushToHardware() {
    sceKernelDcacheWritebackAll();
}

static void pushDynTri(Vertex3D* out, int& count, int maxVerts,
                       const Vec3& a, const Vec3& b, const Vec3& c,
                       const Vec3& n, uint32_t col) {
    if (count + 3 > maxVerts) return;
    out[count++] = Vertex3D{ col, n.x, n.y, n.z, a.x, a.y, a.z };
    out[count++] = Vertex3D{ col, n.x, n.y, n.z, b.x, b.y, b.z };
    out[count++] = Vertex3D{ col, n.x, n.y, n.z, c.x, c.y, c.z };
}

static void pushDynQuad(Vertex3D* out, int& count, int maxVerts,
                        const Vec3& bl, const Vec3& tl, const Vec3& tr, const Vec3& br,
                        const Vec3& n, uint32_t col) {
    pushDynTri(out, count, maxVerts, bl, tl, tr, n, col);
    pushDynTri(out, count, maxVerts, bl, tr, br, n, col);
}

void appendBoxToArray(Vertex3D* out, int& count, int maxVerts,
                      const Vec3& minPt, const Vec3& maxPt, uint32_t color, bool includeBottom) {
    const float x0 = minPt.x, y0 = minPt.y, z0 = minPt.z;
    const float x1 = maxPt.x, y1 = maxPt.y, z1 = maxPt.z;

    pushDynQuad(out, count, maxVerts, Vec3(x0, y0, z1), Vec3(x0, y1, z1), Vec3(x1, y1, z1), Vec3(x1, y0, z1), Vec3(0, 0, 1), color);
    pushDynQuad(out, count, maxVerts, Vec3(x1, y0, z0), Vec3(x1, y1, z0), Vec3(x0, y1, z0), Vec3(x0, y0, z0), Vec3(0, 0, -1), color);
    pushDynQuad(out, count, maxVerts, Vec3(x1, y0, z1), Vec3(x1, y1, z1), Vec3(x1, y1, z0), Vec3(x1, y0, z0), Vec3(1, 0, 0), color);
    pushDynQuad(out, count, maxVerts, Vec3(x0, y0, z0), Vec3(x0, y1, z0), Vec3(x0, y1, z1), Vec3(x0, y0, z1), Vec3(-1, 0, 0), color);
    pushDynQuad(out, count, maxVerts, Vec3(x0, y1, z1), Vec3(x0, y1, z0), Vec3(x1, y1, z0), Vec3(x1, y1, z1), Vec3(0, 1, 0), color);
    if (includeBottom) {
        pushDynQuad(out, count, maxVerts, Vec3(x0, y0, z0), Vec3(x0, y0, z1), Vec3(x1, y0, z1), Vec3(x1, y0, z0), Vec3(0, -1, 0), color);
    }
}

void appendPyramidToArray(Vertex3D* out, int& count, int maxVerts,
                          const Vec3& baseMin, const Vec3& baseMax, float apexY, uint32_t color) {
    const float x0 = baseMin.x, y0 = baseMin.y, z0 = baseMin.z;
    const float x1 = baseMax.x, z1 = baseMax.z;
    const Vec3 apex((x0 + x1) * 0.5f, apexY, (z0 + z1) * 0.5f);

    const Vec3 c01(x0, y0, z1), c11(x1, y0, z1), c10(x1, y0, z0), c00(x0, y0, z0);
    auto slope = [&](const Vec3& bl, const Vec3& br) {
        pushDynTri(out, count, maxVerts, bl, apex, br, crossVec(br - bl, apex - bl).normalized(), color);
    };
    slope(c01, c11);
    slope(c11, c10);
    slope(c10, c00);
    slope(c00, c01);
}

} // namespace zls
