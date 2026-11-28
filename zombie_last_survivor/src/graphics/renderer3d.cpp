#include "graphics/renderer3d.hpp"
#include "graphics/font5x7.hpp"
#include "graphics/mesh_builder.hpp"
#include "psp/vram.hpp"

#include <pspdisplay.h>
#include <pspgu.h>
#include <pspgum.h>
#include <pspkernel.h>
#include <psptypes.h>
#include <cmath>
#include <cstdio>
#include <cstring>

namespace {

unsigned int __attribute__((aligned(16))) g_displayList[131072];

// Tekstur font 128x64 (32 KB di RAM aligned 16-byte, dibaca langsung oleh GE PSP)
uint32_t __attribute__((aligned(16))) g_fontTex[128 * 64];

struct Vertex2DColor {
    uint32_t color;
    float x, y, z;
};

struct Vertex2DTex {
    float u, v;
    uint32_t color;
    float x, y, z;
};

void buildFontTexture() {
    std::memset(g_fontTex, 0, sizeof(g_fontTex));
    for (int idx = 0; idx < 64; ++idx) {
        const char ch = static_cast<char>(32 + idx);
        const uint8_t* glyph = zls::getGlyph5x7(ch);
        const int cellX = (idx % 16) * 8;
        const int cellY = (idx / 16) * 8;

        for (int col = 0; col < 5; ++col) {
            const uint8_t bits = glyph[col];
            for (int row = 0; row < 7; ++row) {
                if (bits & (1 << row)) {
                    g_fontTex[(cellY + row) * 128 + (cellX + col)] = 0xFFFFFFFFu;
                }
            }
        }
    }
    sceKernelDcacheWritebackAll();
}

uint32_t colorForJob(zls::SurvivorJob job) {
    using zls::SurvivorJob;
    switch (job) {
        case SurvivorJob::Builder:       return zls::rgba8(220, 155, 55);
        case SurvivorJob::Soldier:       return zls::rgba8(68, 98, 62);
        case SurvivorJob::Medic:         return zls::rgba8(230, 235, 240);
        case SurvivorJob::Villager:      return zls::rgba8(135, 115, 95);
        case SurvivorJob::Farmer:        return zls::rgba8(115, 165, 65);
        case SurvivorJob::Gatherer:      return zls::rgba8(165, 110, 62);
        case SurvivorJob::Scavenger:     return zls::rgba8(110, 130, 150);
        case SurvivorJob::Hunter:        return zls::rgba8(105, 78, 48);
        case SurvivorJob::Guard:         return zls::rgba8(65, 95, 145);
        case SurvivorJob::Engineer:      return zls::rgba8(225, 195, 55);
        case SurvivorJob::Cook:          return zls::rgba8(215, 185, 145);
        case SurvivorJob::Quartermaster: return zls::rgba8(145, 95, 165);
        default:                         return zls::rgba8(160, 160, 160);
    }
}

} // namespace

namespace zls {

void Renderer3D::init() {
    buildFontTexture();

    void* fbp0 = allocStaticVramBuffer(PSP_BUF_WIDTH, PSP_SCR_HEIGHT, GU_PSM_8888);
    void* fbp1 = allocStaticVramBuffer(PSP_BUF_WIDTH, PSP_SCR_HEIGHT, GU_PSM_8888);
    void* zbp  = allocStaticVramBuffer(PSP_BUF_WIDTH, PSP_SCR_HEIGHT, GU_PSM_4444);

    sceGuInit();
    sceGuStart(GU_DIRECT, g_displayList);
    sceGuDrawBuffer(GU_PSM_8888, fbp0, PSP_BUF_WIDTH);
    sceGuDispBuffer(PSP_SCR_WIDTH, PSP_SCR_HEIGHT, fbp1, PSP_BUF_WIDTH);
    sceGuDepthBuffer(zbp, PSP_BUF_WIDTH);

    sceGuOffset(2048 - (PSP_SCR_WIDTH / 2), 2048 - (PSP_SCR_HEIGHT / 2));
    sceGuViewport(2048, 2048, PSP_SCR_WIDTH, PSP_SCR_HEIGHT);
    sceGuDepthRange(65535, 0);
    sceGuScissor(0, 0, PSP_SCR_WIDTH, PSP_SCR_HEIGHT);
    sceGuEnable(GU_SCISSOR_TEST);

    sceGuDepthFunc(GU_GEQUAL);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuFrontFace(GU_CW);
    sceGuShadeModel(GU_SMOOTH);
    sceGuEnable(GU_CULL_FACE);
    sceGuEnable(GU_CLIP_PLANES);

    sceGuEnable(GU_LIGHTING);
    sceGuEnable(GU_LIGHT0);
    sceGuColorMaterial(GU_AMBIENT | GU_DIFFUSE);

    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WAIT);
    sceDisplayWaitVblankStart();
    sceGuDisplay(GU_TRUE);
}

void Renderer3D::shutdown() {
    sceGuTerm();
}

bool Renderer3D::isSphereInFrustum(const Vec3& center, float radius,
                                   const Vec3& camPos, const Vec3& camFwd, float cosHalfFov) const {
    Vec3 to = center - camPos;
    float distSq = to.lengthSq();
    if (distSq <= radius * radius) return true;
    float fwdProj = dotVec(to, camFwd);
    if (fwdProj < -radius) return false;
    float dist = std::sqrt(distSq);
    return (fwdProj + radius) >= dist * cosHalfFov;
}

void Renderer3D::drawRect2D(float x, float y, float w, float h, uint32_t color) {
    sceGuDisable(GU_TEXTURE_2D);
    Vertex2DColor* v = static_cast<Vertex2DColor*>(sceGuGetMemory(sizeof(Vertex2DColor) * 6));
    v[0] = Vertex2DColor{ color, x,     y,     0.0f };
    v[1] = Vertex2DColor{ color, x + w, y,     0.0f };
    v[2] = Vertex2DColor{ color, x + w, y + h, 0.0f };
    v[3] = Vertex2DColor{ color, x,     y,     0.0f };
    v[4] = Vertex2DColor{ color, x + w, y + h, 0.0f };
    v[5] = Vertex2DColor{ color, x,     y + h, 0.0f };
    sceGuDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D, 6, nullptr, v);
}

void Renderer3D::drawText2D(float x, float y, float scale, uint32_t color, const char* text) {
    if (!text || !text[0]) return;
    int len = static_cast<int>(std::strlen(text));
    if (len > 90) len = 90;

    sceGuEnable(GU_TEXTURE_2D);
    sceGuTexMode(GU_PSM_8888, 0, 0, 0);
    sceGuTexImage(0, 128, 64, 128, g_fontTex);
    sceGuTexFunc(GU_TFX_MODULATE, GU_TCC_RGBA);
    sceGuTexFilter(GU_NEAREST, GU_NEAREST);

    Vertex2DTex* verts = static_cast<Vertex2DTex*>(sceGuGetMemory(sizeof(Vertex2DTex) * len * 2));
    int count = 0;
    float curX = x;
    const float adv = 6.0f * scale;
    const float gw = 5.0f * scale;
    const float gh = 7.0f * scale;

    for (int i = 0; i < len; ++i) {
        char ch = text[i];
        if (ch >= 'a' && ch <= 'z') ch = static_cast<char>(ch - 'a' + 'A');
        if (ch < 32 || ch > 95) ch = '?';
        int idx = static_cast<int>(ch) - 32;
        if (idx != 0) {
            const float u0 = static_cast<float>((idx % 16) * 8);
            const float v0 = static_cast<float>((idx / 16) * 8);
            verts[count++] = Vertex2DTex{ u0,        v0,        color, curX,      y,      0.0f };
            verts[count++] = Vertex2DTex{ u0 + 5.0f, v0 + 7.0f, color, curX + gw, y + gh, 0.0f };
        }
        curX += adv;
    }

    if (count > 0) {
        sceGuDrawArray(GU_SPRITES, GU_TEXTURE_32BITF | GU_COLOR_8888 | GU_VERTEX_32BITF | GU_TRANSFORM_2D,
                       count, nullptr, verts);
    }
    sceGuDisable(GU_TEXTURE_2D);
}

void Renderer3D::renderWorldAndEntities(GameState& state, const WorldMap& world, float elapsedSec) {
    // 1. Siklus Siang/Malam & Cuaca (Sky, Lighting, Fog)
    const float dayAngle = ((state.timeOfDay - 6.0f) / 24.0f) * 2.0f * PI;
    float sunFactor = clampf(std::sin(dayAngle) * 1.35f + 0.25f, 0.0f, 1.0f);

    uint32_t skyCol = lerpColor(rgba8(14, 18, 34), rgba8(135, 178, 212), sunFactor);
    float fogNear = 36.0f;
    float fogFar  = 105.0f;

    if (state.weather == WeatherType::Cloudy) {
        skyCol = lerpColor(skyCol, rgba8(115, 124, 132), 0.35f);
    } else if (state.weather == WeatherType::Overcast) {
        skyCol = lerpColor(skyCol, rgba8(88, 94, 102), 0.65f);
        fogNear = 28.0f; fogFar = 88.0f;
    } else if (state.weather == WeatherType::Rain) {
        skyCol = lerpColor(skyCol, rgba8(65, 76, 88), 0.72f);
        fogNear = 22.0f; fogFar = 74.0f;
    } else if (state.weather == WeatherType::Fog) {
        skyCol = lerpColor(skyCol, rgba8(145, 152, 156), 0.80f);
        fogNear = 10.0f; fogFar = 42.0f;
    } else if (state.weather == WeatherType::Thunderstorm) {
        skyCol = lerpColor(skyCol, rgba8(42, 48, 60), 0.82f);
        fogNear = 16.0f; fogFar = 60.0f;
    }

    if (state.lightningFlash > 0.01f) {
        skyCol = lerpColor(skyCol, rgba8(230, 235, 255), state.lightningFlash);
    }

    sceGuClearColor(skyCol);
    sceGuClearDepth(0);
    sceGuClear(GU_COLOR_BUFFER_BIT | GU_DEPTH_BUFFER_BIT);

    sceGuDisable(GU_BLEND);
    sceGuDisable(GU_TEXTURE_2D);
    sceGuEnable(GU_DEPTH_TEST);
    sceGuEnable(GU_CULL_FACE);
    sceGuEnable(GU_LIGHTING);
    sceGuEnable(GU_LIGHT0);
    sceGuEnable(GU_FOG);
    sceGuFog(fogNear, fogFar, skyCol);

    uint32_t ambientCol = lerpColor(rgba8(32, 36, 56), rgba8(105, 108, 100), sunFactor);
    if (state.basePowerActive && state.player.pos.distXZ(Vec3(0, 0, 0)) < 25.0f && sunFactor < 0.4f) {
        ambientCol = lerpColor(ambientCol, rgba8(115, 105, 85), 0.45f);
    }
    sceGuAmbient(ambientCol);

    uint32_t sunColor = lerpColor(rgba8(70, 82, 125), rgba8(240, 232, 210), sunFactor);
    if (state.lightningFlash > 0.05f) sunColor = rgba8(255, 255, 255);
    sceGuLightColor(0, GU_DIFFUSE, sunColor);

    // 2. Kamera (Kendaraan vs First-Person)
    Vec3 camPos;
    Vec3 camFwd;
    float fov = state.player.aiming ? 42.0f : 64.0f;

    if (state.player.inVehicleIdx >= 0) {
        const VehicleEntity& veh = state.vehicles[state.player.inVehicleIdx];
        Vec3 vehFwd(std::sin(veh.yaw), 0.0f, -std::cos(veh.yaw));
        camPos = Vec3(veh.pos.x - vehFwd.x * 5.2f, veh.pos.y + 2.6f, veh.pos.z - vehFwd.z * 5.2f);
        camFwd = (veh.pos + Vec3(0.0f, 1.1f, 0.0f) - camPos).normalized();
        fov = 68.0f;
    } else {
        const float cp = std::cos(state.player.pitch);
        camFwd = Vec3(std::sin(state.player.yaw) * cp, std::sin(state.player.pitch), -std::cos(state.player.yaw) * cp);
        float bob = 0.0f;
        if (state.player.grounded && (std::fabs(state.player.vel.x) + std::fabs(state.player.vel.z) > 0.5f)) {
            bob = std::sin(state.player.bobTimer) * (state.player.sprinting ? 0.05f : 0.03f);
        }
        camPos = Vec3(state.player.pos.x, state.player.pos.y + 1.58f + bob, state.player.pos.z);
    }

    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(fov, 16.0f / 9.0f, 0.25f, 118.0f);

    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();
    ScePspFVector3 eye = { camPos.x, camPos.y, camPos.z };
    ScePspFVector3 ctr = { camPos.x + camFwd.x, camPos.y + camFwd.y, camPos.z + camFwd.z };
    ScePspFVector3 up  = { 0.0f, 1.0f, 0.0f };
    sceGumLookAt(&eye, &ctr, &up);

    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();

    ScePspFVector3 sunDir = { 0.45f, 0.85f, 0.30f };
    sceGuLight(0, GU_DIRECTIONAL, GU_DIFFUSE, &sunDir);

    // 3. Gambar World Chunks dengan Frustum Culling + LOD
    const float cosHalfFov = 0.52f;
    int visChunks = 0;
    int culled = 0;

    for (int i = 0; i < WORLD_NUM_CHUNKS; ++i) {
        const WorldChunk& ch = world.chunk(i);
        if (!ch.loaded) continue;
        float dist = ch.center.distXZ(camPos);
        if (dist > fogFar + ch.radius) { culled++; continue; }
        if (!isSphereInFrustum(ch.center, ch.radius, camPos, camFwd, cosHalfFov)) { culled++; continue; }

        const StaticMeshBuffer& mesh = (dist < 64.0f) ? ch.highLod : ch.lowLod;
        if (mesh.vertexCount() > 0) {
            sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                            static_cast<int>(mesh.vertexCount()), nullptr, mesh.vertices());
            visChunks++;
        }
    }
    state.lastVisibleChunks = visChunks;
    state.lastFrustumCulled = culled;

    // 4. Gambar Struktur Pertahanan Base
    {
        const int maxV = 36 * MAX_BASE_STRUCTURES;
        Vertex3D* dyn = static_cast<Vertex3D*>(sceGuGetMemory(sizeof(Vertex3D) * maxV));
        int vCnt = 0;
        for (int i = 0; i < MAX_BASE_STRUCTURES; ++i) {
            const BaseStructure& st = state.structures[i];
            if (!st.built) continue;
            if (!isSphereInFrustum(st.pos, 4.0f, camPos, camFwd, cosHalfFov)) continue;

            uint32_t col = rgba8(126, 90, 58);
            switch (st.type) {
                case StructureType::WoodFence:      col = rgba8(135, 96, 58); break;
                case StructureType::IronFence:      col = rgba8(115, 128, 138); break;
                case StructureType::DefenseWall:    col = rgba8(110, 112, 108); break;
                case StructureType::Gate:           col = st.gateOpen ? rgba8(80, 150, 95) : rgba8(150, 105, 55); break;
                case StructureType::ReinforcedDoor: col = rgba8(88, 96, 105); break;
                case StructureType::Barricade:      col = rgba8(120, 82, 48); break;
                case StructureType::Watchtower:     col = rgba8(102, 74, 46); break;
                case StructureType::GuardPost:      col = rgba8(82, 102, 78); break;
                case StructureType::DefenseLight:   col = state.basePowerActive ? rgba8(255, 245, 160) : rgba8(95, 95, 95); break;
                case StructureType::AlarmPost:      col = state.raid.raidActive ? rgba8(245, 55, 45) : rgba8(155, 55, 50); break;
                case StructureType::Generator:      col = state.basePowerActive ? rgba8(215, 175, 45) : rgba8(120, 95, 40); break;
                case StructureType::SpikeTrap:      col = rgba8(140, 140, 145); break;
                default: break;
            }
            if (st.hp < st.maxHp * 0.45f) {
                col = lerpColor(col, rgba8(180, 55, 45), 0.45f);
            }

            if (st.type == StructureType::Gate && st.gateOpen) {
                // Gerbang terbuka digeser ke samping
                appendBoxToArray(dyn, vCnt, maxV,
                                 Vec3(st.pos.x - st.halfSize.x - 2.2f, 0.0f, st.pos.z - st.halfSize.z),
                                 Vec3(st.pos.x - 1.2f, st.halfSize.y * 2.0f, st.pos.z + st.halfSize.z), col);
            } else {
                appendBoxToArray(dyn, vCnt, maxV,
                                 Vec3(st.pos.x - st.halfSize.x, 0.0f, st.pos.z - st.halfSize.z),
                                 Vec3(st.pos.x + st.halfSize.x, st.halfSize.y * 2.0f, st.pos.z + st.halfSize.z), col);
            }
        }
        if (vCnt > 0) {
            sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                            vCnt, nullptr, dyn);
        }
    }

    // 5. Gambar Loot Nodes
    {
        const int maxV = 36 * MAX_LOOT_NODES;
        Vertex3D* dyn = static_cast<Vertex3D*>(sceGuGetMemory(sizeof(Vertex3D) * maxV));
        int vCnt = 0;
        const LootNode* nodes = world.lootNodes();
        const float bob = 0.08f * std::sin(elapsedSec * 3.2f);
        for (int i = 0; i < MAX_LOOT_NODES; ++i) {
            if (!nodes[i].active) continue;
            if (nodes[i].pos.distXZ(camPos) > 55.0f) continue;
            if (!isSphereInFrustum(nodes[i].pos, 1.0f, camPos, camFwd, cosHalfFov)) continue;
            appendBoxToArray(dyn, vCnt, maxV,
                             Vec3(nodes[i].pos.x - 0.28f, 0.05f + bob, nodes[i].pos.z - 0.28f),
                             Vec3(nodes[i].pos.x + 0.28f, 0.55f + bob, nodes[i].pos.z + 0.28f),
                             nodes[i].color);
        }
        if (vCnt > 0) {
            sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                            vCnt, nullptr, dyn);
        }
    }

    // 6. Gambar 5 Jenis Kendaraan (dengan rotasi yaw masing-masing)
    for (int i = 0; i < MAX_VEHICLES; ++i) {
        const VehicleEntity& v = state.vehicles[i];
        if (!v.active) continue;
        if (v.pos.distXZ(camPos) > fogFar) continue;
        if (!isSphereInFrustum(v.pos, 3.5f, camPos, camFwd, cosHalfFov)) continue;

        sceGumPushMatrix();
        ScePspFVector3 vt = { v.pos.x, v.pos.y, v.pos.z };
        sceGumTranslate(&vt);
        sceGumRotateY(-v.yaw);

        Vertex3D* vm = static_cast<Vertex3D*>(sceGuGetMemory(sizeof(Vertex3D) * 260));
        int cnt = 0;
        const uint32_t wheelCol = rgba8(28, 28, 30);

        // Bayangan bawah kendaraan
        appendBoxToArray(vm, cnt, 260, Vec3(-1.1f, 0.01f, -2.1f), Vec3(1.1f, 0.03f, 2.1f), rgba8(18, 20, 18), false);

        if (v.type == VehicleType::Motorcycle) {
            uint32_t mc = rgba8(205, 55, 45);
            appendBoxToArray(vm, cnt, 260, Vec3(-0.18f, 0.28f, -0.95f), Vec3(0.18f, 0.85f, 0.95f), mc);
            appendBoxToArray(vm, cnt, 260, Vec3(-0.35f, 0.85f, -0.75f), Vec3(0.35f, 1.05f, -0.45f), rgba8(180, 185, 190));
            appendBoxToArray(vm, cnt, 260, Vec3(-0.14f, 0.0f, -1.05f), Vec3(0.14f, 0.48f, -0.55f), wheelCol);
            appendBoxToArray(vm, cnt, 260, Vec3(-0.14f, 0.0f, 0.55f), Vec3(0.14f, 0.48f, 1.05f), wheelCol);
        } else if (v.type == VehicleType::Pickup) {
            uint32_t bc = rgba8(58, 115, 165);
            appendBoxToArray(vm, cnt, 260, Vec3(-1.0f, 0.35f, -2.0f), Vec3(1.0f, 1.05f, 2.0f), bc);
            appendBoxToArray(vm, cnt, 260, Vec3(-0.92f, 1.05f, -1.1f), Vec3(0.92f, 1.72f, 0.2f), bc);
            appendBoxToArray(vm, cnt, 260, Vec3(-0.82f, 1.12f, -1.15f), Vec3(0.82f, 1.58f, -1.05f), rgba8(165, 205, 225));
        } else if (v.type == VehicleType::Sedan) {
            uint32_t bc = rgba8(185, 185, 190);
            appendBoxToArray(vm, cnt, 260, Vec3(-0.92f, 0.28f, -1.95f), Vec3(0.92f, 0.90f, 1.95f), bc);
            appendBoxToArray(vm, cnt, 260, Vec3(-0.82f, 0.90f, -0.85f), Vec3(0.82f, 1.48f, 0.85f), rgba8(145, 175, 195));
        } else if (v.type == VehicleType::Van) {
            uint32_t bc = rgba8(215, 205, 185);
            appendBoxToArray(vm, cnt, 260, Vec3(-1.05f, 0.35f, -2.25f), Vec3(1.05f, 1.85f, 2.25f), bc);
            appendBoxToArray(vm, cnt, 260, Vec3(-0.95f, 1.15f, -2.28f), Vec3(0.95f, 1.65f, -2.20f), rgba8(150, 190, 210));
        } else {
            // Military Vehicle
            uint32_t bc = rgba8(74, 88, 62);
            appendBoxToArray(vm, cnt, 260, Vec3(-1.18f, 0.42f, -2.35f), Vec3(1.18f, 1.45f, 2.35f), bc);
            appendBoxToArray(vm, cnt, 260, Vec3(-1.05f, 1.45f, -1.3f), Vec3(1.05f, 2.08f, 1.1f), rgba8(62, 74, 52));
        }

        if (v.type != VehicleType::Motorcycle) {
            appendBoxToArray(vm, cnt, 260, Vec3(-1.10f, 0.0f, -1.45f), Vec3(-0.80f, 0.55f, -0.85f), wheelCol);
            appendBoxToArray(vm, cnt, 260, Vec3(0.80f, 0.0f, -1.45f), Vec3(1.10f, 0.55f, -0.85f), wheelCol);
            appendBoxToArray(vm, cnt, 260, Vec3(-1.10f, 0.0f, 0.85f), Vec3(-0.80f, 0.55f, 1.45f), wheelCol);
            appendBoxToArray(vm, cnt, 260, Vec3(0.80f, 0.0f, 0.85f), Vec3(1.10f, 0.55f, 1.45f), wheelCol);
            if (v.engineOn) {
                uint32_t lamp = rgba8(255, 245, 175);
                appendBoxToArray(vm, cnt, 260, Vec3(-0.82f, 0.58f, -2.08f), Vec3(-0.52f, 0.78f, -1.96f), lamp);
                appendBoxToArray(vm, cnt, 260, Vec3(0.52f, 0.58f, -2.08f), Vec3(0.82f, 0.78f, -1.96f), lamp);
            }
        }

        sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                        cnt, nullptr, vm);
        sceGumPopMatrix();
    }

    // 7. Gambar 7 Variasi Jenis Zombie (model & animasi berbeda)
    for (int i = 0; i < MAX_ZOMBIES; ++i) {
        const ZombieEntity& z = state.zombies[i];
        if (!z.active) continue;
        float dist = z.pos.distXZ(camPos);
        if (dist > fogFar) continue;
        if (!isSphereInFrustum(z.pos, 2.0f, camPos, camFwd, cosHalfFov)) continue;

        sceGumPushMatrix();
        ScePspFVector3 zt = { z.pos.x, z.pos.y, z.pos.z };
        sceGumTranslate(&zt);
        sceGumRotateY(-z.yaw);

        Vertex3D* zm = static_cast<Vertex3D*>(sceGuGetMemory(sizeof(Vertex3D) * 240));
        int cnt = 0;

        float sc = 1.0f;
        uint32_t bodyCol = rgba8(88, 105, 78);
        uint32_t headCol = rgba8(115, 132, 95);
        uint32_t legCol  = rgba8(58, 62, 72);

        switch (z.type) {
            case ZombieType::Runner:
                sc = 0.95f; bodyCol = rgba8(145, 62, 58); headCol = rgba8(175, 95, 85); break;
            case ZombieType::Tank:
                sc = 1.48f; bodyCol = rgba8(65, 75, 62); headCol = rgba8(90, 98, 82); break;
            case ZombieType::Screamer:
                sc = 1.02f; bodyCol = rgba8(165, 155, 165); headCol = rgba8(220, 75, 85); break;
            case ZombieType::Crawler:
                sc = 0.85f; bodyCol = rgba8(95, 110, 76); headCol = rgba8(120, 135, 95); break;
            case ZombieType::Armored:
                sc = 1.12f; bodyCol = rgba8(55, 62, 68); headCol = rgba8(75, 82, 88); break;
            case ZombieType::Special:
                sc = 1.15f; bodyCol = rgba8(72, 48, 98); headCol = rgba8(115, 225, 130); break;
            default: break;
        }
        if (z.hitFlash > 0.0f) {
            bodyCol = rgba8(245, 110, 100);
            headCol = rgba8(255, 180, 180);
        }

        const float swing = std::sin(z.animPhase) * 0.16f;
        // Bayangan dasar
        appendBoxToArray(zm, cnt, 240, Vec3(-0.38f * sc, 0.01f, -0.38f * sc), Vec3(0.38f * sc, 0.02f, 0.38f * sc), rgba8(20, 22, 20));

        if (z.type == ZombieType::Crawler) {
            // Tubuh merangkak rendah di tanah
            appendBoxToArray(zm, cnt, 240, Vec3(-0.32f, 0.06f, -0.55f), Vec3(0.32f, 0.42f, 0.45f), bodyCol);
            appendBoxToArray(zm, cnt, 240, Vec3(-0.22f, 0.18f, -0.82f), Vec3(0.22f, 0.56f, -0.45f), headCol);
            appendBoxToArray(zm, cnt, 240, Vec3(-0.42f, 0.05f, -0.85f + swing), Vec3(-0.24f, 0.24f, -0.25f), headCol);
            appendBoxToArray(zm, cnt, 240, Vec3(0.24f, 0.05f, -0.85f - swing), Vec3(0.42f, 0.24f, -0.25f), headCol);
        } else {
            // Kaki
            appendBoxToArray(zm, cnt, 240, Vec3(-0.24f * sc, 0.0f, -0.14f * sc + swing), Vec3(-0.04f * sc, 0.78f * sc, 0.14f * sc + swing), legCol);
            appendBoxToArray(zm, cnt, 240, Vec3(0.04f * sc, 0.0f, -0.14f * sc - swing), Vec3(0.24f * sc, 0.78f * sc, 0.14f * sc - swing), legCol);
            // Torso
            appendBoxToArray(zm, cnt, 240, Vec3(-0.30f * sc, 0.78f * sc, -0.18f * sc), Vec3(0.30f * sc, 1.46f * sc, 0.18f * sc), bodyCol);
            // Kepala
            appendBoxToArray(zm, cnt, 240, Vec3(-0.18f * sc, 1.46f * sc, -0.18f * sc), Vec3(0.18f * sc, 1.82f * sc, 0.18f * sc), headCol);
            // Lengan (Screamer mengangkat lengan saat berteriak)
            float armY = (z.type == ZombieType::Screamer && z.ai == ZombieAIState::Chase) ? 1.65f : 1.15f;
            appendBoxToArray(zm, cnt, 240, Vec3(-0.44f * sc, armY * sc, -0.62f * sc), Vec3(-0.28f * sc, (armY + 0.20f) * sc, 0.05f * sc), headCol);
            appendBoxToArray(zm, cnt, 240, Vec3(0.28f * sc, armY * sc, -0.62f * sc), Vec3(0.44f * sc, (armY + 0.20f) * sc, 0.05f * sc), headCol);

            if (z.type == ZombieType::Armored) {
                // Pelat helm & bahu baja
                appendBoxToArray(zm, cnt, 240, Vec3(-0.22f * sc, 1.72f * sc, -0.22f * sc), Vec3(0.22f * sc, 1.92f * sc, 0.22f * sc), rgba8(135, 145, 155));
                appendBoxToArray(zm, cnt, 240, Vec3(-0.36f * sc, 1.25f * sc, -0.22f * sc), Vec3(0.36f * sc, 1.50f * sc, 0.22f * sc), rgba8(95, 105, 115));
            } else if (z.type == ZombieType::Special) {
                // Duri bio-luminescent di punggung
                appendPyramidToArray(zm, cnt, 240, Vec3(-0.15f, 1.15f, 0.12f), Vec3(0.15f, 1.15f, 0.42f), 1.68f, rgba8(165, 255, 110));
            }
        }

        sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                        cnt, nullptr, zm);
        sceGumPopMatrix();
    }

    // 8. Gambar Survivor (12 Job)
    for (int i = 0; i < MAX_SURVIVORS; ++i) {
        const SurvivorEntity& s = state.survivors[i];
        if (!s.active || s.ridingVehicleIdx >= 0) continue;
        if (s.pos.distXZ(camPos) > fogFar) continue;
        if (!isSphereInFrustum(s.pos, 1.5f, camPos, camFwd, cosHalfFov)) continue;

        sceGumPushMatrix();
        ScePspFVector3 st = { s.pos.x, s.pos.y, s.pos.z };
        sceGumTranslate(&st);
        sceGumRotateY(-s.yaw);

        Vertex3D* sm = static_cast<Vertex3D*>(sceGuGetMemory(sizeof(Vertex3D) * 180));
        int cnt = 0;
        const uint32_t jCol = colorForJob(s.job);
        const uint32_t skin = rgba8(215, 175, 145);
        const uint32_t pants = rgba8(48, 52, 62);

        appendBoxToArray(sm, cnt, 180, Vec3(-0.22f, 0.0f, -0.14f), Vec3(-0.04f, 0.78f, 0.14f), pants);
        appendBoxToArray(sm, cnt, 180, Vec3(0.04f, 0.0f, -0.14f), Vec3(0.22f, 0.78f, 0.14f), pants);
        appendBoxToArray(sm, cnt, 180, Vec3(-0.28f, 0.78f, -0.16f), Vec3(0.28f, 1.44f, 0.16f), jCol);
        appendBoxToArray(sm, cnt, 180, Vec3(-0.16f, 1.44f, -0.16f), Vec3(0.16f, 1.76f, 0.16f), skin);

        if (!s.recruited) {
            // Penanda kuning di atas survivor liar yang bisa direkrut
            appendBoxToArray(sm, cnt, 180, Vec3(-0.10f, 1.98f, -0.10f), Vec3(0.10f, 2.18f, 0.10f), rgba8(245, 220, 65));
        }
        if (s.job == SurvivorJob::Soldier || s.job == SurvivorJob::Guard) {
            // Senjata di tangan
            appendBoxToArray(sm, cnt, 180, Vec3(0.18f, 1.08f, -0.65f), Vec3(0.28f, 1.20f, 0.05f), rgba8(45, 48, 52));
        }

        sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                        cnt, nullptr, sm);
        sceGumPopMatrix();
    }

    // 9. Gambar Proyektil Peluru & Efek Hujan 3D
    {
        const int maxV = 30 * MAX_PROJECTILES + 6 * MAX_RAIN_DROPS;
        Vertex3D* pm = static_cast<Vertex3D*>(sceGuGetMemory(sizeof(Vertex3D) * maxV));
        int cnt = 0;

        for (int i = 0; i < MAX_PROJECTILES; ++i) {
            const Projectile& p = state.projectiles[i];
            if (!p.active) continue;
            appendBoxToArray(pm, cnt, maxV,
                             Vec3(p.pos.x - 0.06f, p.pos.y - 0.06f, p.pos.z - 0.06f),
                             Vec3(p.pos.x + 0.06f, p.pos.y + 0.06f, p.pos.z + 0.06f),
                             rgba8(255, 225, 110));
        }

        if (state.weather == WeatherType::Rain || state.weather == WeatherType::Thunderstorm) {
            const uint32_t rainCol = rgba8(175, 195, 220, 180);
            for (int r = 0; r < 32; ++r) {
                float ang = static_cast<float>(r) * 0.75f;
                float rad = 3.0f + static_cast<float>(r % 7) * 1.4f;
                float rx = camPos.x + std::cos(ang) * rad;
                float rz = camPos.z + std::sin(ang) * rad;
                float ry = std::fmod(elapsedSec * 14.0f + static_cast<float>(r) * 1.3f, 8.0f);
                float yTop = 8.0f - ry;
                appendBoxToArray(pm, cnt, maxV,
                                 Vec3(rx, yTop - 0.45f, rz),
                                 Vec3(rx + 0.025f, yTop, rz + 0.025f),
                                 rainCol);
            }
        }

        if (cnt > 0) {
            sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                            cnt, nullptr, pm);
        }
    }
}

void Renderer3D::renderViewmodel(const GameState& state, float elapsedSec) {
    if (state.player.inVehicleIdx >= 0 || state.menu.open) return;

    sceGumMatrixMode(GU_PROJECTION);
    sceGumLoadIdentity();
    sceGumPerspective(55.0f, 16.0f / 9.0f, 0.05f, 10.0f);

    sceGumMatrixMode(GU_VIEW);
    sceGumLoadIdentity();

    sceGumMatrixMode(GU_MODEL);
    sceGumLoadIdentity();

    const float recoil = (state.player.fireCooldown > 0.0f) ? (state.player.fireCooldown * 0.25f) : 0.0f;
    const float swing = (state.player.meleeSwingTimer > 0.0f) ? std::sin(state.player.meleeSwingTimer * 18.0f) * 0.5f : 0.0f;
    const float reloadDrop = (state.player.reloadTimer > 0.0f) ? -0.18f : 0.0f;
    const float idleBob = std::sin(elapsedSec * 2.5f) * 0.006f;

    ScePspFVector3 pos = {
        state.player.aiming ? 0.0f : 0.24f,
        -0.22f + idleBob + reloadDrop,
        -0.48f + recoil
    };
    sceGumTranslate(&pos);
    if (swing != 0.0f) sceGumRotateX(-swing);

    Vertex3D* vm = static_cast<Vertex3D*>(sceGuGetMemory(sizeof(Vertex3D) * 120));
    int cnt = 0;

    switch (state.player.equipped) {
        case EquipSlot::Bat:
            appendBoxToArray(vm, cnt, 120, Vec3(-0.03f, -0.05f, -0.45f), Vec3(0.03f, 0.04f, 0.05f), rgba8(145, 98, 54));
            break;
        case EquipSlot::Pistol:
            appendBoxToArray(vm, cnt, 120, Vec3(-0.03f, -0.02f, -0.26f), Vec3(0.03f, 0.05f, 0.05f), rgba8(55, 58, 64));
            appendBoxToArray(vm, cnt, 120, Vec3(-0.025f, -0.12f, -0.05f), Vec3(0.025f, -0.02f, 0.04f), rgba8(85, 65, 45));
            break;
        case EquipSlot::Shotgun:
            appendBoxToArray(vm, cnt, 120, Vec3(-0.035f, -0.02f, -0.42f), Vec3(0.035f, 0.05f, 0.12f), rgba8(65, 68, 74));
            appendBoxToArray(vm, cnt, 120, Vec3(-0.04f, -0.06f, -0.18f), Vec3(0.04f, 0.0f, 0.14f), rgba8(120, 78, 46));
            break;
        case EquipSlot::Rifle:
            appendBoxToArray(vm, cnt, 120, Vec3(-0.035f, -0.02f, -0.46f), Vec3(0.035f, 0.06f, 0.14f), rgba8(48, 56, 48));
            appendBoxToArray(vm, cnt, 120, Vec3(-0.025f, -0.13f, -0.15f), Vec3(0.025f, -0.02f, -0.07f), rgba8(35, 38, 40));
            break;
        default:
            appendBoxToArray(vm, cnt, 120, Vec3(-0.06f, -0.06f, -0.18f), Vec3(0.06f, 0.06f, -0.04f), rgba8(195, 145, 75));
            break;
    }

    if (state.player.muzzleFlashTimer > 0.0f) {
        appendBoxToArray(vm, cnt, 120, Vec3(-0.05f, -0.02f, -0.56f), Vec3(0.05f, 0.08f, -0.46f), rgba8(255, 225, 95));
    }

    sceGuClearDepth(0);
    sceGuClear(GU_DEPTH_BUFFER_BIT);
    sceGumDrawArray(GU_TRIANGLES, GU_COLOR_8888 | GU_NORMAL_32BITF | GU_VERTEX_32BITF | GU_TRANSFORM_3D,
                    cnt, nullptr, vm);
}

void Renderer3D::renderHud(const GameState& state, const WorldMap& world, const AudioSystem& audio) {
    sceGuDisable(GU_LIGHTING);
    sceGuDisable(GU_DEPTH_TEST);
    sceGuDisable(GU_CULL_FACE);
    sceGuDisable(GU_FOG);
    sceGuEnable(GU_BLEND);
    sceGuBlendFunc(GU_ADD, GU_SRC_ALPHA, GU_ONE_MINUS_SRC_ALPHA, 0, 0);

    // Efek layar merah saat terluka
    if (state.player.hurtFlash > 0.01f) {
        uint8_t a = static_cast<uint8_t>(state.player.hurtFlash * 110.0f);
        drawRect2D(0, 0, PSP_SCR_WIDTH, PSP_SCR_HEIGHT, rgba8(200, 20, 20, a));
    }

    // 1. Header Atas: Hari, Jam, Cuaca, Wilayah
    drawRect2D(0, 0, PSP_SCR_WIDTH, 18, rgba8(14, 18, 20, 175));
    const int hr = static_cast<int>(state.timeOfDay) % 24;
    const int mn = static_cast<int>((state.timeOfDay - static_cast<float>(hr)) * 60.0f);
    const char* biomeStr = "HUTAN";
    switch (world.biomeAt(state.player.pos)) {
        case ZoneBiome::SurvivorBase:    biomeStr = "BASE"; break;
        case ZoneBiome::Village:         biomeStr = "DESA"; break;
        case ZoneBiome::Highway:         biomeStr = "JALAN RAYA"; break;
        case ZoneBiome::MilitaryOutpost: biomeStr = "POS MILITER"; break;
        default: break;
    }

    char topBuf[80];
    std::snprintf(topBuf, sizeof(topBuf), "HARI %d %02d:%02d | %s | %s | KILL:%d",
                  state.dayNumber, hr, mn, getWeatherName(state.weather), biomeStr, state.player.kills);
    drawText2D(6, 5, 1.0f, rgba8(230, 238, 230), topBuf);

    // 2. Quest Aktif di Kanan Atas
    for (int i = 0; i < MAX_QUESTS; ++i) {
        if (!state.quests[i].completed) {
            char qBuf[64];
            std::snprintf(qBuf, sizeof(qBuf), "Q: %s (%d/%d)",
                          state.quests[i].title, state.quests[i].progress, state.quests[i].target);
            drawRect2D(256, 20, 220, 14, rgba8(16, 20, 24, 155));
            drawText2D(260, 23, 0.9f, rgba8(245, 220, 120), qBuf);
            break;
        }
    }

    // 3. Peringatan / Status Zombie Raid
    if (state.raid.warningActive) {
        drawRect2D(110, 24, 260, 16, rgba8(160, 45, 20, 210));
        char rBuf[64];
        std::snprintf(rBuf, sizeof(rBuf), "PERINGATAN RAID WAVE %d DALAM %.0fD!",
                      state.raid.waveNumber + 1, state.raid.warningTimer);
        drawText2D(120, 28, 1.0f, rgba8(255, 245, 200), rBuf);
    } else if (state.raid.raidActive) {
        drawRect2D(125, 24, 230, 16, rgba8(180, 25, 25, 215));
        char rBuf[64];
        std::snprintf(rBuf, sizeof(rBuf), "BASE DISERANG! WAVE %d", state.raid.waveNumber);
        drawText2D(155, 28, 1.0f, rgba8(255, 240, 240), rBuf);
    } else if (state.raid.reportTimer > 0.0f) {
        drawRect2D(100, 24, 280, 16, rgba8(28, 95, 48, 215));
        char rBuf[64];
        std::snprintf(rBuf, sizeof(rBuf), "RAID SELESAI! ZOMBIE KALAH:%d", state.raid.zombiesKilled);
        drawText2D(115, 28, 1.0f, rgba8(225, 255, 225), rBuf);
    }

    // 4. Crosshair Tengah
    if (state.player.inVehicleIdx < 0 && !state.menu.open) {
        const uint32_t chCol = state.player.aiming ? rgba8(255, 110, 90, 230) : rgba8(240, 245, 240, 210);
        drawRect2D(235, 135, 3, 2, chCol);
        drawRect2D(242, 135, 3, 2, chCol);
        drawRect2D(239, 131, 2, 3, chCol);
        drawRect2D(239, 138, 2, 3, chCol);
    }

    // 5. Subtitle Radio / Suara Job / Pemain
    const SubtitleMessage& sub = audio.activeSubtitle();
    if (sub.timer > 0.0f) {
        drawRect2D(24, 198, 432, 22, rgba8(12, 15, 18, 200));
        char subLine[120];
        std::snprintf(subLine, sizeof(subLine), "[%s] %s", sub.speaker, sub.text);
        drawText2D(30, 205, 0.9f, sub.color, subLine);
    }

    // 6. Panel Survival Bawah Kiri (HP, Stamina, Lapar, Haus)
    drawRect2D(6, 224, 168, 44, rgba8(14, 18, 20, 185));
    auto drawBar = [&](float y, const char* lbl, float val, uint32_t col) {
        drawText2D(10, y, 0.85f, rgba8(215, 220, 220), lbl);
        drawRect2D(36, y, 130, 6, rgba8(40, 44, 46, 220));
        drawRect2D(36, y, 130.0f * clampf(val / 100.0f, 0.0f, 1.0f), 6, col);
    };
    drawBar(227, "HP",  state.player.health,  rgba8(215, 65, 60));
    drawBar(237, "STM", state.player.stamina, rgba8(95, 205, 115));
    drawBar(247, "LPR", state.player.hunger,  rgba8(225, 165, 65));
    drawBar(257, "HAU", state.player.thirst,  rgba8(75, 175, 235));

    // 7. Panel Senjata / Kendaraan Bawah Kanan
    drawRect2D(302, 224, 172, 44, rgba8(14, 18, 20, 185));
    if (state.player.inVehicleIdx >= 0) {
        const VehicleEntity& v = state.vehicles[state.player.inVehicleIdx];
        char v1[48], v2[48];
        std::snprintf(v1, sizeof(v1), "%s | %.0f KM/J", getVehicleName(v.type), std::fabs(v.speed) * 3.6f);
        std::snprintf(v2, sizeof(v2), "BBM:%d%% HP:%d%% PNP:%d",
                      static_cast<int>(v.fuel), static_cast<int>((v.hp / v.maxHp) * 100.0f), v.passengerCount);
        drawText2D(308, 230, 0.9f, rgba8(245, 220, 115), v1);
        drawText2D(308, 242, 0.9f, rgba8(185, 225, 240), v2);
        drawText2D(308, 255, 0.8f, rgba8(180, 190, 185), "R:GAS L:REM KIRI:KLAKSON BWH:KLR");
    } else {
        ItemId eqItem = equipSlotToItem(state.player.equipped);
        const char* eqName = getItemDef(eqItem).name;
        char w1[48], w2[48];
        if (state.player.equipped == EquipSlot::Pistol ||
            state.player.equipped == EquipSlot::Shotgun ||
            state.player.equipped == EquipSlot::Rifle) {
            int mIdx = static_cast<int>(state.player.equipped) - 1;
            std::snprintf(w1, sizeof(w1), "%s [%d/%d]", eqName, state.player.magAmmo[mIdx], state.playerInv.get(ItemId::Ammo));
        } else {
            std::snprintf(w1, sizeof(w1), "%s (x%d)", eqName, state.playerInv.get(eqItem));
        }
        std::snprintf(w2, sizeof(w2), "START:MENU  BWH:AKSI  KNN:GANTI");
        drawText2D(308, 230, 0.95f, rgba8(235, 240, 225), w1);
        drawText2D(308, 244, 0.85f, rgba8(165, 200, 175), state.player.reloadTimer > 0.0f ? "MENGISI AMUNISI..." : "R:SERANG ATAS:RELOAD/PAKAI");
        drawText2D(308, 256, 0.80f, rgba8(150, 165, 175), w2);
    }

    if (state.gameOver) {
        drawRect2D(90, 96, 300, 76, rgba8(20, 8, 8, 235));
        drawText2D(165, 112, 1.5f, rgba8(245, 75, 75), "SURVIVOR GUGUR");
        drawText2D(120, 144, 1.0f, rgba8(230, 230, 230), "TEKAN START UNTUK MUAT / ULANG");
    }
}

void Renderer3D::renderMenu(const GameState& state, const AudioSystem& audio) {
    drawRect2D(18, 16, 444, 240, rgba8(12, 16, 22, 235));
    drawRect2D(18, 16, 444, 22, rgba8(34, 48, 62, 255));

    static const char* kTabs[5] = {
        "1.INV/CRAFT", "2.SURVIVOR", "3.BASE", "4.QUEST", "5.AUDIO/SAVE"
    };
    float tx = 24.0f;
    for (int t = 0; t < 5; ++t) {
        bool sel = (static_cast<int>(state.menu.tab) == t);
        if (sel) drawRect2D(tx - 2, 18, 84, 18, rgba8(75, 125, 95, 255));
        drawText2D(tx, 23, 0.85f, sel ? rgba8(255, 255, 200) : rgba8(180, 190, 195), kTabs[t]);
        tx += 88.0f;
    }

    const int cur = state.menu.cursor;
    float y = 46.0f;

    if (state.menu.tab == MenuTab::InventoryCraft) {
        drawText2D(26, y, 0.9f, rgba8(140, 220, 255),
                   state.menu.subMode == 0 ? "MODE: INVENTORI (KIRI/KANAN -> CRAFT)" : "MODE: CRAFTING (X: BUAT ITEM)");
        y += 16.0f;
        if (state.menu.subMode == 0) {
            for (int i = 0; i < 12; ++i) {
                int idx = (cur / 12) * 12 + i;
                if (idx >= static_cast<int>(ItemId::Count)) break;
                ItemId id = static_cast<ItemId>(idx);
                char line[64];
                std::snprintf(line, sizeof(line), "%c %-14s : %d (GUDANG:%d)",
                              (idx == cur) ? '>' : ' ',
                              getItemDef(id).name, state.playerInv.get(id), state.baseStorage.get(id));
                drawText2D(28, y, 0.9f, (idx == cur) ? rgba8(255, 240, 130) : rgba8(220, 225, 220), line);
                y += 14.0f;
            }
        } else {
            for (int r = 0; r < NUM_CRAFT_RECIPES; ++r) {
                const CraftingRecipe& rec = getCraftRecipe(r);
                char line[72];
                std::snprintf(line, sizeof(line), "%c %-20s [%s:%d + %s:%d]",
                              (r == cur) ? '>' : ' ', rec.name,
                              getItemDef(rec.req1).name, rec.req1Count,
                              getItemDef(rec.req2).name, rec.req2Count);
                uint32_t col = state.playerInv.canCraft(r) ? rgba8(140, 240, 150) : rgba8(190, 120, 110);
                if (r == cur) col = rgba8(255, 240, 130);
                drawText2D(28, y, 0.85f, col, line);
                y += 18.0f;
            }
        }
    } else if (state.menu.tab == MenuTab::SurvivorsJobs) {
        drawText2D(26, y, 0.9f, rgba8(140, 220, 255), "MANAJEMEN SURVIVOR (KIRI/KANAN: GANTI JOB, X: NAIKKAN LEVEL/BERI BONUS)");
        y += 16.0f;
        for (int i = 0; i < MAX_SURVIVORS; ++i) {
            const SurvivorEntity& s = state.survivors[i];
            if (!s.active) continue;
            char line[76];
            if (s.recruited) {
                std::snprintf(line, sizeof(line), "%c %-10s | JOB:%-12s LV%d HP:%d",
                              (i == cur) ? '>' : ' ', s.name, getJobName(s.job), s.level, static_cast<int>(s.hp));
            } else {
                std::snprintf(line, sizeof(line), "%c %-10s | [BELUM DIREKRUT - TEMUKAN DI LUAR]",
                              (i == cur) ? '>' : ' ', s.name);
            }
            drawText2D(28, y, 0.82f, (i == cur) ? rgba8(255, 240, 130) : rgba8(215, 225, 215), line);
            y += 14.0f;
        }
    } else if (state.menu.tab == MenuTab::BaseDefense) {
        drawText2D(26, y, 0.9f, rgba8(140, 220, 255), "PERTAHANAN BASE (X: BANGUN / PERBAIKI / BUKA GERBANG)");
        y += 15.0f;
        for (int i = 0; i < NUM_STRUCTURE_BLUEPRINTS; ++i) {
            const StructureBlueprint& bp = getStructureBlueprint(i);
            const BaseStructure& st = state.structures[i];
            char line[80];
            if (st.built) {
                std::snprintf(line, sizeof(line), "%c %-16s [TERPASANG HP:%d/%d]",
                              (i == cur) ? '>' : ' ', bp.name, static_cast<int>(st.hp), static_cast<int>(st.maxHp));
            } else {
                std::snprintf(line, sizeof(line), "%c %-16s [KY:%d BT:%d BS:%d KM:%d]",
                              (i == cur) ? '>' : ' ', bp.name, bp.woodCost, bp.stoneCost, bp.metalCost, bp.compCost);
            }
            drawText2D(28, y, 0.82f, (i == cur) ? rgba8(255, 240, 130) : rgba8(210, 220, 210), line);
            y += 14.0f;
        }
    } else if (state.menu.tab == MenuTab::Quests) {
        drawText2D(26, y, 0.9f, rgba8(140, 220, 255), "DAFTAR QUEST (X: KLAIM HADIAH JIKA SELESAI)");
        y += 18.0f;
        for (int i = 0; i < MAX_QUESTS; ++i) {
            const QuestEntry& q = state.quests[i];
            char line[84];
            const char* stStr = q.rewardClaimed ? "SELESAI" : (q.completed ? "SIAP KLAIM!" : "AKTIF");
            std::snprintf(line, sizeof(line), "%c %-24s (%d/%d) [%s]",
                          (i == cur) ? '>' : ' ', q.title, q.progress, q.target, stStr);
            drawText2D(28, y, 0.85f, (i == cur) ? rgba8(255, 240, 130) : rgba8(220, 225, 215), line);
            y += 13.0f;
            drawText2D(42, y, 0.78f, rgba8(165, 185, 185), q.desc);
            y += 15.0f;
        }
    } else {
        drawText2D(26, y, 0.9f, rgba8(140, 220, 255), "AUDIO, ISTIRAHAT & SAVE/LOAD (KIRI/KANAN: VOLUME, X: PILIH)");
        y += 18.0f;
        const AudioVolumes& v = audio.volumes();
        const char* labels[9] = {
            "SIMPAN GAME (SAVE.DAT)", "MUAT GAME (LOAD.DAT)", "TIDUR / ISTIRAHAT (+STAMINA)",
            "VOLUME MUSIK", "VOLUME DIALOG JOB", "VOLUME SENJATA",
            "VOLUME ZOMBIE", "VOLUME KENDARAAN", "VOLUME LINGKUNGAN"
        };
        const int vals[9] = { -1, -1, -1, v.music, v.dialog, v.weapon, v.zombie, v.vehicle, v.ambient };
        for (int i = 0; i < 9; ++i) {
            char line[64];
            if (vals[i] >= 0) std::snprintf(line, sizeof(line), "%c %-24s : %d%%", (i == cur) ? '>' : ' ', labels[i], vals[i]);
            else              std::snprintf(line, sizeof(line), "%c %s", (i == cur) ? '>' : ' ', labels[i]);
            drawText2D(28, y, 0.9f, (i == cur) ? rgba8(255, 240, 130) : rgba8(220, 225, 220), line);
            y += 16.0f;
        }
    }

    if (state.menu.statusTimer > 0.0f) {
        drawRect2D(24, 218, 432, 16, rgba8(35, 70, 55, 235));
        drawText2D(30, 222, 0.85f, rgba8(245, 250, 210), state.menu.statusMsg);
    }
    drawText2D(26, 240, 0.85f, rgba8(170, 185, 195), "L/R: GANTI TAB | ATAS/BWH: PILIH | X: AKSI | O/START: TUTUP");
}

void Renderer3D::renderFrame(GameState& state, const WorldMap& world, const AudioSystem& audio, float elapsedSec) {
    sceGuStart(GU_DIRECT, g_displayList);

    renderWorldAndEntities(state, world, elapsedSec);
    renderViewmodel(state, elapsedSec);
    renderHud(state, world, audio);
    if (state.menu.open) {
        renderMenu(state, audio);
    }

    sceGuFinish();
    sceGuSync(GU_SYNC_FINISH, GU_SYNC_WAIT);
    sceDisplayWaitVblankStart();
    sceGuSwapBuffers();
}

} // namespace zls
