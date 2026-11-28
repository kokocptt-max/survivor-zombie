#pragma once

#include "core/types.hpp"
#include <cstdint>

namespace zls {

// Format hardware PSP GE: GU_COLOR_8888 -> GU_NORMAL_32BITF -> GU_VERTEX_32BITF
struct Vertex3D {
    uint32_t color;
    float nx, ny, nz;
    float x, y, z;
};

class StaticMeshBuffer {
public:
    StaticMeshBuffer() = default;
    ~StaticMeshBuffer();

    StaticMeshBuffer(const StaticMeshBuffer&) = delete;
    StaticMeshBuffer& operator=(const StaticMeshBuffer&) = delete;

    bool init(uint32_t maxVertices);
    void clear();

    void addQuadCW(const Vec3& bl, const Vec3& tl, const Vec3& tr, const Vec3& br,
                   const Vec3& normal, uint32_t color);
    void addBox(const Vec3& minPt, const Vec3& maxPt, uint32_t color, bool includeBottom = false);
    void addPyramid(const Vec3& baseMin, const Vec3& baseMax, float apexY, uint32_t color, bool includeBottom = false);
    void flushToHardware();

    const Vertex3D* vertices() const { return m_vertices; }
    uint32_t vertexCount() const { return m_count; }

private:
    void addTriangle(const Vec3& a, const Vec3& b, const Vec3& c, const Vec3& normal, uint32_t color);

    Vertex3D* m_vertices = nullptr;
    uint32_t m_count = 0;
    uint32_t m_capacity = 0;
};

// Helper menulis geometri dinamis ke display list sceGuGetMemory() tanpa fragmentasi RAM
void appendBoxToArray(Vertex3D* out, int& count, int maxVerts,
                      const Vec3& minPt, const Vec3& maxPt, uint32_t color, bool includeBottom = false);
void appendPyramidToArray(Vertex3D* out, int& count, int maxVerts,
                          const Vec3& baseMin, const Vec3& baseMax, float apexY, uint32_t color);

} // namespace zls
