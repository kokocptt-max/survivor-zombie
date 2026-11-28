#pragma once

#include "core/types.hpp"
#include "graphics/mesh_builder.hpp"
#include "physics/collision.hpp"
#include "world/items.hpp"
#include <cstdint>

namespace zls {

constexpr int WORLD_GRID_CHUNKS = 4;
constexpr int WORLD_NUM_CHUNKS = WORLD_GRID_CHUNKS * WORLD_GRID_CHUNKS; // 16 region (40m x 40m masing-masing = 160x160m)
constexpr float WORLD_HALF_EXTENT = 80.0f;
constexpr float CHUNK_SIZE = 40.0f;
constexpr int MAX_LOOT_NODES = 48;

enum class ZoneBiome : uint8_t {
    SurvivorBase = 0,
    Forest,
    Village,
    Highway,
    MilitaryOutpost
};

struct WorldChunk {
    Vec3 center;
    float radius = 29.0f;
    StaticMeshBuffer highLod;
    StaticMeshBuffer lowLod; // LOD rendah untuk jarak jauh (menghemat vertex & draw time PSP)
    bool loaded = false;
};

struct LootNode {
    bool active = true;
    Vec3 pos;
    ItemId item = ItemId::Wood;
    int amount = 1;
    float respawnTimer = 0.0f;
    uint32_t color = 0xFFFFFFFFu;
};

class WorldMap {
public:
    bool init(CollisionWorld& collision);
    void updateStreamingAndLoot(const Vec3& playerPos, float dt);

    const WorldChunk& chunk(int idx) const { return m_chunks[idx]; }
    LootNode* lootNodes() { return m_loot; }
    const LootNode* lootNodes() const { return m_loot; }

    ZoneBiome biomeAt(const Vec3& pos) const;
    bool isOnRoad(const Vec3& pos) const;
    bool isInsideBuilding(const Vec3& pos) const;

private:
    void buildChunk(int gx, int gz, CollisionWorld& collision);
    void addLoot(const Vec3& pos, ItemId item, int amount, uint32_t color);
    void addSolidToChunk(WorldChunk& ch, CollisionWorld& col,
                         const Vec3& minPt, const Vec3& maxPt, uint32_t color, bool includeInLowLod = true);

    WorldChunk m_chunks[WORLD_NUM_CHUNKS]{};
    LootNode m_loot[MAX_LOOT_NODES]{};
    int m_lootCount = 0;
};

} // namespace zls
