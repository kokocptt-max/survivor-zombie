#include "world/world_map.hpp"
#include <cmath>

namespace zls {

bool WorldMap::init(CollisionWorld& collision) {
    collision.clearStatic();
    m_lootCount = 0;
    for (int i = 0; i < MAX_LOOT_NODES; ++i) {
        m_loot[i] = LootNode{};
        m_loot[i].active = false;
    }

    for (int gz = 0; gz < WORLD_GRID_CHUNKS; ++gz) {
        for (int gx = 0; gx < WORLD_GRID_CHUNKS; ++gx) {
            buildChunk(gx, gz, collision);
        }
    }

    // Sebar titik loot di Base, Hutan, Desa, Jalan Raya & Pos Militer
    addLoot(Vec3(-4.0f, 0.3f,  5.0f), ItemId::Wood,       4, rgba8(165, 115, 65));
    addLoot(Vec3( 5.0f, 0.3f,  6.0f), ItemId::Stone,      4, rgba8(140, 145, 140));
    addLoot(Vec3(-2.5f, 0.3f, -7.0f), ItemId::Water,      2, rgba8(70, 165, 235));
    addLoot(Vec3( 4.5f, 0.3f, -6.5f), ItemId::CookedFood, 2, rgba8(230, 165, 75));
    addLoot(Vec3(-7.0f, 0.3f, -2.0f), ItemId::Ammo,      10, rgba8(230, 210, 75));

    // Hutan Barat (Kayu, Batu, Bibit, Makanan)
    addLoot(Vec3(-32.0f, 0.3f,  10.0f), ItemId::Wood,     6, rgba8(165, 115, 65));
    addLoot(Vec3(-48.0f, 0.3f,  -8.0f), ItemId::Wood,     6, rgba8(165, 115, 65));
    addLoot(Vec3(-55.0f, 0.3f,  25.0f), ItemId::RawFood,  3, rgba8(210, 95, 75));
    addLoot(Vec3(-42.0f, 0.3f, -35.0f), ItemId::Seeds,    3, rgba8(120, 210, 95));
    addLoot(Vec3(-62.0f, 0.3f, -20.0f), ItemId::Stone,    5, rgba8(140, 145, 140));

    // Desa Utara (Makanan, Air, Perban, Bibit, Besi)
    addLoot(Vec3(-10.0f, 0.3f, -46.0f), ItemId::CookedFood, 2, rgba8(230, 165, 75));
    addLoot(Vec3(  4.0f, 0.3f, -52.0f), ItemId::Water,      3, rgba8(70, 165, 235));
    addLoot(Vec3( 12.0f, 0.3f, -42.0f), ItemId::Bandage,    2, rgba8(235, 235, 235));
    addLoot(Vec3( -4.0f, 0.3f, -60.0f), ItemId::Metal,      4, rgba8(165, 175, 185));
    addLoot(Vec3(-16.0f, 0.3f, -55.0f), ItemId::Seeds,      3, rgba8(120, 210, 95));

    // Jalan Raya & SPBU Timur (BBM, Komponen, Alat Servis, Shotgun)
    addLoot(Vec3( 44.0f, 0.3f,  12.0f), ItemId::Fuel,       2, rgba8(225, 65, 55));
    addLoot(Vec3( 50.0f, 0.3f,  18.0f), ItemId::Components, 4, rgba8(95, 195, 215));
    addLoot(Vec3( 36.0f, 0.3f,  26.0f), ItemId::Metal,      5, rgba8(165, 175, 185));
    addLoot(Vec3( 52.0f, 0.3f,   6.0f), ItemId::RepairKit,  1, rgba8(235, 140, 45));
    addLoot(Vec3( 46.0f, 0.3f,  14.0f), ItemId::Shotgun,    1, rgba8(190, 195, 200));

    // Pos Militer Timur Laut (Senjata Rifle, Amunisi, Medkit, Komponen, BBM)
    addLoot(Vec3( 50.0f, 0.3f, -48.0f), ItemId::Ammo,      24, rgba8(230, 210, 75));
    addLoot(Vec3( 58.0f, 0.3f, -56.0f), ItemId::Medkit,     2, rgba8(240, 80, 80));
    addLoot(Vec3( 45.0f, 0.3f, -60.0f), ItemId::Rifle,      1, rgba8(110, 130, 115));
    addLoot(Vec3( 62.0f, 0.3f, -44.0f), ItemId::Components, 5, rgba8(95, 195, 215));
    addLoot(Vec3( 54.0f, 0.3f, -38.0f), ItemId::Fuel,       2, rgba8(225, 65, 55));

    // Area Selatan (Batu, Kayu, Air)
    addLoot(Vec3(-15.0f, 0.3f,  48.0f), ItemId::Stone,      5, rgba8(140, 145, 140));
    addLoot(Vec3( 16.0f, 0.3f,  52.0f), ItemId::Wood,       5, rgba8(165, 115, 65));
    addLoot(Vec3(  2.0f, 0.3f,  58.0f), ItemId::Water,      2, rgba8(70, 165, 235));

    return true;
}

void WorldMap::addLoot(const Vec3& pos, ItemId item, int amount, uint32_t color) {
    if (m_lootCount >= MAX_LOOT_NODES) return;
    LootNode& n = m_loot[m_lootCount++];
    n.active = true;
    n.pos = pos;
    n.item = item;
    n.amount = amount;
    n.respawnTimer = 0.0f;
    n.color = color;
}

void WorldMap::addSolidToChunk(WorldChunk& ch, CollisionWorld& col,
                               const Vec3& minPt, const Vec3& maxPt, uint32_t color, bool includeInLowLod) {
    ch.highLod.addBox(minPt, maxPt, color);
    if (includeInLowLod) {
        ch.lowLod.addBox(minPt, maxPt, color);
    }
    col.addStaticBox(minPt, maxPt);
}

void WorldMap::buildChunk(int gx, int gz, CollisionWorld& col) {
    WorldChunk& ch = m_chunks[gz * WORLD_GRID_CHUNKS + gx];
    const float startX = -WORLD_HALF_EXTENT + static_cast<float>(gx) * CHUNK_SIZE;
    const float startZ = -WORLD_HALF_EXTENT + static_cast<float>(gz) * CHUNK_SIZE;
    ch.center = Vec3(startX + CHUNK_SIZE * 0.5f, 0.0f, startZ + CHUNK_SIZE * 0.5f);
    ch.radius = 29.0f;

    ch.highLod.init(1600);
    ch.lowLod.init(420);

    // 1. Lantai / Medan chunk (4x4 ubin @ 10m untuk highLOD, 1 quad untuk lowLOD)
    constexpr int TILES = 4;
    constexpr float TSIZE = CHUNK_SIZE / static_cast<float>(TILES);
    for (int tz = 0; tz < TILES; ++tz) {
        for (int tx = 0; tx < TILES; ++tx) {
            const float x0 = startX + static_cast<float>(tx) * TSIZE;
            const float z0 = startZ + static_cast<float>(tz) * TSIZE;
            const float x1 = x0 + TSIZE;
            const float z1 = z0 + TSIZE;
            const float cx = (x0 + x1) * 0.5f;
            const float cz = (z0 + z1) * 0.5f;

            uint32_t colTile = (((tx + tz) & 1) == 0) ? rgba8(62, 90, 50) : rgba8(54, 80, 44);
            if (isOnRoad(Vec3(cx, 0.0f, cz))) {
                colTile = rgba8(72, 74, 78); // Jalan aspal
            } else if (cx > -18.0f && cx < 18.0f && cz > -18.0f && cz < 18.0f) {
                colTile = rgba8(96, 86, 68); // Tanah halaman Base
            } else if (cx > 35.0f && cz < -30.0f) {
                colTile = rgba8(88, 92, 82); // Beton Pos Militer
            }

            ch.highLod.addQuadCW(Vec3(x0, 0, z1), Vec3(x0, 0, z0), Vec3(x1, 0, z0), Vec3(x1, 0, z1), Vec3(0, 1, 0), colTile);
        }
    }
    ch.lowLod.addQuadCW(
        Vec3(startX, 0, startZ + CHUNK_SIZE), Vec3(startX, 0, startZ),
        Vec3(startX + CHUNK_SIZE, 0, startZ), Vec3(startX + CHUNK_SIZE, 0, startZ + CHUNK_SIZE),
        Vec3(0, 1, 0), rgba8(58, 84, 48)
    );

    // 2. Dinding batas dunia agar pemain/kendaraan tidak keluar peta 160x160m
    if (gx == 0)  addSolidToChunk(ch, col, Vec3(-WORLD_HALF_EXTENT, 0, startZ), Vec3(-WORLD_HALF_EXTENT + 0.6f, 2.5f, startZ + CHUNK_SIZE), rgba8(70, 52, 38));
    if (gx == 3)  addSolidToChunk(ch, col, Vec3(WORLD_HALF_EXTENT - 0.6f, 0, startZ), Vec3(WORLD_HALF_EXTENT, 2.5f, startZ + CHUNK_SIZE), rgba8(70, 52, 38));
    if (gz == 0)  addSolidToChunk(ch, col, Vec3(startX, 0, -WORLD_HALF_EXTENT), Vec3(startX + CHUNK_SIZE, 2.5f, -WORLD_HALF_EXTENT + 0.6f), rgba8(70, 52, 38));
    if (gz == 3)  addSolidToChunk(ch, col, Vec3(startX, 0, WORLD_HALF_EXTENT - 0.6f), Vec3(startX + CHUNK_SIZE, 2.5f, WORLD_HALF_EXTENT), rgba8(70, 52, 38));

    // 3. Landmark per Wilayah
    // A. Base Utama (tengah peta: gx=1, gz=1 dan gx=2, gz=1)
    if (gx == 1 && gz == 1) {
        // Rumah Utama Survivor (ada pintu masuk di +Z)
        const float cx = -7.0f, cz = -7.0f;
        addSolidToChunk(ch, col, Vec3(cx - 4.0f, 0, cz - 3.0f), Vec3(cx + 4.0f, 0.16f, cz + 3.0f), rgba8(92, 70, 48), false);
        addSolidToChunk(ch, col, Vec3(cx - 4.0f, 0.16f, cz - 3.0f), Vec3(cx + 4.0f, 3.0f, cz - 2.65f), rgba8(126, 90, 58));
        addSolidToChunk(ch, col, Vec3(cx - 4.0f, 0.16f, cz - 2.65f), Vec3(cx - 3.65f, 3.0f, cz + 2.65f), rgba8(126, 90, 58));
        addSolidToChunk(ch, col, Vec3(cx + 3.65f, 0.16f, cz - 2.65f), Vec3(cx + 4.0f, 3.0f, cz + 2.65f), rgba8(126, 90, 58));
        addSolidToChunk(ch, col, Vec3(cx - 4.0f, 0.16f, cz + 2.65f), Vec3(cx - 1.1f, 3.0f, cz + 3.0f), rgba8(126, 90, 58));
        addSolidToChunk(ch, col, Vec3(cx + 1.1f, 0.16f, cz + 2.65f), Vec3(cx + 4.0f, 3.0f, cz + 3.0f), rgba8(126, 90, 58));
        ch.highLod.addPyramid(Vec3(cx - 4.3f, 3.0f, cz - 3.3f), Vec3(cx + 4.3f, 3.0f, cz + 3.3f), 4.8f, rgba8(76, 48, 36));
        ch.lowLod.addPyramid(Vec3(cx - 4.3f, 3.0f, cz - 3.3f), Vec3(cx + 4.3f, 3.0f, cz + 3.3f), 4.8f, rgba8(76, 48, 36));
    }
    if (gx == 2 && gz == 1) {
        // Gudang Base (tengah timur base)
        const float cx = 8.0f, cz = -7.0f;
        addSolidToChunk(ch, col, Vec3(cx - 3.0f, 0, cz - 2.5f), Vec3(cx + 3.0f, 2.8f, cz + 2.5f), rgba8(105, 110, 114));
        ch.highLod.addPyramid(Vec3(cx - 3.2f, 2.8f, cz - 2.7f), Vec3(cx + 3.2f, 2.8f, cz + 2.7f), 4.1f, rgba8(72, 76, 80));
    }

    // B. Desa Terbengkalai (Utara: gx=1..2, gz=0)
    if ((gx == 1 || gx == 2) && gz == 0) {
        const float bx = (gx == 1) ? -12.0f : 12.0f;
        const float bz = -52.0f;
        addSolidToChunk(ch, col, Vec3(bx - 3.5f, 0, bz - 3.0f), Vec3(bx + 3.5f, 3.2f, bz - 2.6f), rgba8(145, 138, 124));
        addSolidToChunk(ch, col, Vec3(bx - 3.5f, 0, bz - 2.6f), Vec3(bx - 3.1f, 3.2f, bz + 3.0f), rgba8(145, 138, 124));
        addSolidToChunk(ch, col, Vec3(bx + 3.1f, 0, bz - 2.6f), Vec3(bx + 3.5f, 3.2f, bz + 3.0f), rgba8(145, 138, 124));
        ch.highLod.addPyramid(Vec3(bx - 3.8f, 3.2f, bz - 3.3f), Vec3(bx + 3.8f, 3.2f, bz + 3.3f), 5.0f, rgba8(120, 58, 46));
        ch.lowLod.addPyramid(Vec3(bx - 3.8f, 3.2f, bz - 3.3f), Vec3(bx + 3.8f, 3.2f, bz + 3.3f), 5.0f, rgba8(120, 58, 46));
    }

    // C. Pos Militer (Timur Laut: gx=3, gz=0)
    if (gx == 3 && gz == 0) {
        addSolidToChunk(ch, col, Vec3(46.0f, 0, -56.0f), Vec3(58.0f, 3.4f, -54.8f), rgba8(95, 102, 88));
        addSolidToChunk(ch, col, Vec3(46.0f, 0, -54.8f), Vec3(47.2f, 3.4f, -44.0f), rgba8(95, 102, 88));
        addSolidToChunk(ch, col, Vec3(58.0f, 0, -48.0f), Vec3(66.0f, 3.8f, -42.0f), rgba8(82, 88, 76));
        // Barikade beton militer
        addSolidToChunk(ch, col, Vec3(44.0f, 0, -38.0f), Vec3(50.0f, 1.2f, -37.0f), rgba8(120, 122, 118));
    }

    // D. SPBU & Jalan Raya Timur (gx=3, gz=2)
    if (gx == 3 && gz == 2) {
        // Kanopi SPBU + tiang
        addSolidToChunk(ch, col, Vec3(44.0f, 0, 10.0f), Vec3(44.6f, 3.6f, 10.6f), rgba8(170, 55, 50));
        addSolidToChunk(ch, col, Vec3(52.0f, 0, 10.0f), Vec3(52.6f, 3.6f, 10.6f), rgba8(170, 55, 50));
        ch.highLod.addBox(Vec3(42.5f, 3.6f, 7.5f), Vec3(54.0f, 4.2f, 13.5f), rgba8(210, 65, 55));
        ch.lowLod.addBox(Vec3(42.5f, 3.6f, 7.5f), Vec3(54.0f, 4.2f, 13.5f), rgba8(210, 65, 55));
        // Toko SPBU
        addSolidToChunk(ch, col, Vec3(45.0f, 0, 16.0f), Vec3(53.0f, 3.0f, 22.0f), rgba8(170, 165, 150));
    }

    // 4. Pepohonan & Batu tersebar prosedural per chunk (hindari jalan & base tengah)
    FastRng rng;
    rng.seed(static_cast<uint32_t>((gx + 1) * 73856093u ^ (gz + 1) * 19349663u));
    const int numTrees = (gx == 0) ? 7 : 4;
    for (int t = 0; t < numTrees; ++t) {
        const float tx = startX + rng.range(4.0f, CHUNK_SIZE - 4.0f);
        const float tz = startZ + rng.range(4.0f, CHUNK_SIZE - 4.0f);
        if (isOnRoad(Vec3(tx, 0, tz))) continue;
        if (std::fabs(tx) < 19.0f && std::fabs(tz) < 19.0f) continue;

        const float sc = rng.range(0.9f, 1.35f);
        const float r = 0.35f * sc;
        const float th = 2.6f * sc;
        addSolidToChunk(ch, col, Vec3(tx - r, 0, tz - r), Vec3(tx + r, th, tz + r), rgba8(84, 58, 38), false);
        ch.highLod.addPyramid(Vec3(tx - 1.8f * sc, th - 0.2f, tz - 1.8f * sc),
                              Vec3(tx + 1.8f * sc, th - 0.2f, tz + 1.8f * sc),
                              th + 2.8f * sc, rgba8(44, 78, 42));
        ch.lowLod.addPyramid(Vec3(tx - 1.8f * sc, 0.2f, tz - 1.8f * sc),
                             Vec3(tx + 1.8f * sc, 0.2f, tz + 1.8f * sc),
                             th + 2.6f * sc, rgba8(44, 78, 42));
    }

    // Batu besar
    for (int rIdx = 0; rIdx < 2; ++rIdx) {
        const float rx = startX + rng.range(5.0f, CHUNK_SIZE - 5.0f);
        const float rz = startZ + rng.range(5.0f, CHUNK_SIZE - 5.0f);
        if (isOnRoad(Vec3(rx, 0, rz))) continue;
        if (std::fabs(rx) < 18.0f && std::fabs(rz) < 18.0f) continue;
        addSolidToChunk(ch, col, Vec3(rx - 1.1f, 0, rz - 1.0f), Vec3(rx + 1.1f, 1.3f, rz + 1.0f), rgba8(98, 100, 96), false);
    }

    ch.highLod.flushToHardware();
    ch.lowLod.flushToHardware();
    ch.loaded = true;
}

void WorldMap::updateStreamingAndLoot(const Vec3& playerPos, float dt) {
    for (int i = 0; i < m_lootCount; ++i) {
        if (!m_loot[i].active) {
            m_loot[i].respawnTimer -= dt;
            if (m_loot[i].respawnTimer <= 0.0f && m_loot[i].pos.distXZ(playerPos) > 18.0f) {
                m_loot[i].active = true;
            }
        }
    }
}

ZoneBiome WorldMap::biomeAt(const Vec3& pos) const {
    if (std::fabs(pos.x) < 20.0f && std::fabs(pos.z) < 20.0f) return ZoneBiome::SurvivorBase;
    if (pos.x > 32.0f && pos.z < -28.0f) return ZoneBiome::MilitaryOutpost;
    if (pos.z < -30.0f && std::fabs(pos.x) <= 28.0f) return ZoneBiome::Village;
    if (isOnRoad(pos) || (pos.x > 30.0f && pos.z >= -20.0f)) return ZoneBiome::Highway;
    return ZoneBiome::Forest;
}

bool WorldMap::isOnRoad(const Vec3& pos) const {
    // Jalan utama Utara-Selatan pada X=[22..32] dan Jalan Base ke Timur pada Z=[-2..6]
    if (pos.x >= 22.0f && pos.x <= 32.0f) return true;
    if (pos.z >= -4.0f && pos.z <= 4.0f && pos.x >= 12.0f && pos.x <= 60.0f) return true;
    return false;
}

bool WorldMap::isInsideBuilding(const Vec3& pos) const {
    // Kabin Base
    if (pos.x > -10.8f && pos.x < -3.2f && pos.z > -9.8f && pos.z < -4.2f) return true;
    // Bangunan Desa
    if (pos.z > -54.8f && pos.z < -49.2f && (std::fabs(pos.x + 12.0f) < 3.4f || std::fabs(pos.x - 12.0f) < 3.4f)) return true;
    // Pos Militer
    if (pos.x > 47.0f && pos.x < 57.5f && pos.z > -55.0f && pos.z < -44.5f) return true;
    return false;
}

} // namespace zls
