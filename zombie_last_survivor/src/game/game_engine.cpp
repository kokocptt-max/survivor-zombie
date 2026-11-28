#include "game/game_engine.hpp"
#include "psp/save_system.hpp"

#include <cmath>
#include <cstdio>
#include <cstring>

namespace zls {

static const char* kJobNames[static_cast<int>(SurvivorJob::Count)] = {
    "Builder", "Soldier", "Medic", "Villager", "Farmer", "Gatherer",
    "Scavenger", "Hunter", "Guard", "Engineer", "Cook", "Quartermstr"
};

static const char* kWeatherNames[static_cast<int>(WeatherType::Count)] = {
    "CERAH", "BERAWAN", "MENDUNG", "HUJAN", "KABUT", "BADAI PETIR"
};

static const char* kVehicleNames[static_cast<int>(VehicleType::Count)] = {
    "PICKUP TRUCK", "SEDAN", "VAN ANGKUT", "MOTORCYCLE", "TRUK MILITER"
};

static const char* kZombieNames[static_cast<int>(ZombieType::Count)] = {
    "Normal", "Runner", "Tank", "Screamer", "Crawler", "Armored", "Special"
};

static const StructureBlueprint kBlueprints[NUM_STRUCTURE_BLUEPRINTS] = {
    { "Pagar Kayu",       StructureType::WoodFence,      Vec3(  0.0f, 0.0f,  15.5f), Vec3(4.5f, 0.75f, 0.25f), 6, 0, 0, 0, 120.0f },
    { "Pagar Besi",       StructureType::IronFence,      Vec3( 15.5f, 0.0f,   0.0f), Vec3(0.25f, 0.90f, 5.0f), 2, 0, 5, 0, 220.0f },
    { "Dinding Tahan",    StructureType::DefenseWall,    Vec3(-15.5f, 0.0f,   0.0f), Vec3(0.45f, 1.40f, 6.0f), 4, 8, 2, 0, 340.0f },
    { "Gerbang Base",     StructureType::Gate,           Vec3(  0.0f, 0.0f, -15.5f), Vec3(2.4f, 1.35f, 0.35f), 6, 2, 4, 0, 260.0f },
    { "Pintu Diperkuat",  StructureType::ReinforcedDoor, Vec3( -7.0f, 0.0f,  -4.0f), Vec3(1.1f, 1.15f, 0.20f), 4, 0, 4, 1, 240.0f },
    { "Barikade Depan",   StructureType::Barricade,      Vec3(  0.0f, 0.0f,  11.0f), Vec3(2.5f, 0.65f, 0.45f), 5, 3, 0, 0, 160.0f },
    { "Menara Pengawas",  StructureType::Watchtower,     Vec3( 11.5f, 0.0f,  11.5f), Vec3(1.4f, 2.20f, 1.4f), 8, 2, 2, 0, 300.0f },
    { "Pos Penjagaan",    StructureType::GuardPost,      Vec3(-11.5f, 0.0f,  11.5f), Vec3(1.2f, 1.30f, 1.2f), 5, 3, 1, 0, 210.0f },
    { "Lampu Pertahanan", StructureType::DefenseLight,   Vec3(  4.5f, 0.0f,  13.5f), Vec3(0.3f, 1.80f, 0.3f), 2, 0, 2, 2, 100.0f },
    { "Menara Alarm",     StructureType::AlarmPost,      Vec3( -4.5f, 0.0f,  13.5f), Vec3(0.35f, 1.90f, 0.35f),2, 0, 2, 2, 110.0f },
    { "Generator Base",   StructureType::Generator,      Vec3( 12.0f, 0.0f,  -2.0f), Vec3(0.9f, 0.85f, 0.7f), 2, 0, 4, 4, 180.0f },
    { "Perangkap Duri",   StructureType::SpikeTrap,      Vec3(  0.0f, 0.0f,  17.5f), Vec3(2.4f, 0.20f, 0.9f), 4, 0, 3, 0, 140.0f }
};

const char* getJobName(SurvivorJob job) {
    int i = clampi(static_cast<int>(job), 0, static_cast<int>(SurvivorJob::Count) - 1);
    return kJobNames[i];
}
const char* getWeatherName(WeatherType w) {
    int i = clampi(static_cast<int>(w), 0, static_cast<int>(WeatherType::Count) - 1);
    return kWeatherNames[i];
}
const char* getVehicleName(VehicleType v) {
    int i = clampi(static_cast<int>(v), 0, static_cast<int>(VehicleType::Count) - 1);
    return kVehicleNames[i];
}
const char* getZombieName(ZombieType z) {
    int i = clampi(static_cast<int>(z), 0, static_cast<int>(ZombieType::Count) - 1);
    return kZombieNames[i];
}
const StructureBlueprint& getStructureBlueprint(int index) {
    return kBlueprints[clampi(index, 0, NUM_STRUCTURE_BLUEPRINTS - 1)];
}

bool GameEngine::init() {
    m_rng.seed(0x7A51B3C9u);
    m_renderer.init();
    m_audio.init();
    if (!m_world.init(m_collision)) {
        return false;
    }
    initNewGame();
    rebuildDynamicColliders();
    return true;
}

void GameEngine::shutdown() {
    m_audio.shutdown();
    m_renderer.shutdown();
}

void GameEngine::initNewGame() {
    m_state = GameState{};
    m_state.player.pos = Vec3(0.0f, 0.0f, 10.0f);
    m_state.player.yaw = 0.0f;
    m_state.player.health = 100.0f;
    m_state.player.stamina = 100.0f;
    m_state.player.hunger = 95.0f;
    m_state.player.thirst = 95.0f;
    m_state.player.equipped = EquipSlot::Pistol;
    m_state.player.magAmmo[0] = 12;
    m_state.player.magAmmo[1] = 6;
    m_state.player.magAmmo[2] = 24;

    m_state.playerInv.clear();
    m_state.playerInv.add(ItemId::Bat, 1);
    m_state.playerInv.add(ItemId::Pistol, 1);
    m_state.playerInv.add(ItemId::Ammo, 36);
    m_state.playerInv.add(ItemId::Wood, 16);
    m_state.playerInv.add(ItemId::Stone, 10);
    m_state.playerInv.add(ItemId::Metal, 8);
    m_state.playerInv.add(ItemId::Components, 6);
    m_state.playerInv.add(ItemId::CookedFood, 3);
    m_state.playerInv.add(ItemId::Water, 3);
    m_state.playerInv.add(ItemId::Bandage, 2);
    m_state.playerInv.add(ItemId::Fuel, 1);
    m_state.playerInv.add(ItemId::RepairKit, 1);
    m_state.playerInv.add(ItemId::Seeds, 2);

    m_state.baseStorage.clear();
    m_state.baseStorage.add(ItemId::Wood, 18);
    m_state.baseStorage.add(ItemId::Stone, 12);
    m_state.baseStorage.add(ItemId::Metal, 6);
    m_state.baseStorage.add(ItemId::CookedFood, 4);
    m_state.baseStorage.add(ItemId::Water, 4);

    // Struktur awal Base (2 sudah berdiri sebagai starter defense)
    for (int i = 0; i < NUM_STRUCTURE_BLUEPRINTS; ++i) {
        m_state.structures[i].type = kBlueprints[i].type;
        m_state.structures[i].pos = kBlueprints[i].defaultPos;
        m_state.structures[i].halfSize = kBlueprints[i].halfSize;
        m_state.structures[i].maxHp = kBlueprints[i].maxHp;
        m_state.structures[i].hp = kBlueprints[i].maxHp;
        m_state.structures[i].built = (i == 0 || i == 6); // Pagar kayu depan & Menara awal
    }

    // 5 Kendaraan tersebar di dunia
    auto setupVeh = [&](int idx, VehicleType type, const Vec3& pos, float yaw, float maxSpd, float acc, float turn, int pax, int cap, float hp, float fuel, bool dmg) {
        VehicleEntity& v = m_state.vehicles[idx];
        v.active = true;
        v.type = type;
        v.pos = pos;
        v.yaw = yaw;
        v.maxSpeed = maxSpd;
        v.accelRate = acc;
        v.turnRate = turn;
        v.maxPassengers = pax;
        v.trunk.clear();
        v.trunk.capacity = cap;
        v.maxHp = hp;
        v.hp = dmg ? (hp * 0.35f) : hp;
        v.fuel = fuel;
        v.needsRepair = dmg;
    };
    setupVeh(0, VehicleType::Pickup,     Vec3( 14.0f, 0.0f,  12.0f), 0.2f, 16.5f,  9.0f, 1.9f, 2, 160, 180.0f, 75.0f, false);
    setupVeh(1, VehicleType::Sedan,      Vec3( -5.0f, 0.0f, -43.0f), 1.4f, 19.5f, 11.0f, 2.2f, 3,  80, 130.0f, 55.0f, true);
    setupVeh(2, VehicleType::Van,        Vec3( 27.0f, 0.0f,  22.0f), 0.0f, 14.5f,  7.5f, 1.7f, 6, 220, 210.0f, 65.0f, false);
    setupVeh(3, VehicleType::Motorcycle, Vec3( 39.0f, 0.0f,  12.0f), 1.5f, 22.0f, 14.0f, 2.8f, 1,  35,  95.0f, 80.0f, false);
    setupVeh(4, VehicleType::Military,   Vec3( 49.0f, 0.0f, -34.0f), 0.5f, 15.5f,  8.5f, 1.6f, 4, 240, 320.0f, 60.0f, true);

    // 12 Survivor (6 sudah di base dengan job berbeda, 6 bisa direkrut di luar/quest)
    static const char* kNames[MAX_SURVIVORS] = {
        "Budi", "Raka", "Sari", "Dian", "Tono", "Wati",
        "Joko", "Rina", "Agus", "Dewi", "Hendra", "Putri"
    };
    const Vec3 baseSpots[6] = {
        Vec3(-5.0f, 0,  6.0f), Vec3( 8.0f, 0,  9.0f), Vec3(-4.0f, 0, -2.0f),
        Vec3( 4.0f, 0, -2.0f), Vec3(-9.0f, 0, 11.0f), Vec3(10.0f, 0,  2.0f)
    };
    const Vec3 wildSpots[6] = {
        Vec3(-32.0f, 0,  14.0f), Vec3(-10.0f, 0, -45.0f), Vec3(42.0f, 0,  16.0f),
        Vec3( 50.0f, 0, -46.0f), Vec3(-46.0f, 0, -28.0f), Vec3(18.0f, 0,  46.0f)
    };
    for (int i = 0; i < MAX_SURVIVORS; ++i) {
        SurvivorEntity& s = m_state.survivors[i];
        s.active = true;
        std::snprintf(s.name, sizeof(s.name), "%s", kNames[i]);
        s.job = static_cast<SurvivorJob>(i);
        s.recruited = (i < 6);
        s.pos = s.recruited ? baseSpots[i] : wildSpots[i - 6];
        s.homePos = s.recruited ? baseSpots[i] : baseSpots[i % 6];
        s.targetPos = s.pos;
        s.voiceTimer = 4.0f + static_cast<float>(i) * 1.7f;
    }

    // 6 Quest (Main + Side: Gather, Rescue, Explore, Defense)
    auto setQ = [&](int i, const char* t, const char* d, QuestCategory cat, int tgt, ItemId rw, int rwc) {
        QuestEntry& q = m_state.quests[i];
        std::snprintf(q.title, sizeof(q.title), "%s", t);
        std::snprintf(q.desc, sizeof(q.desc), "%s", d);
        q.category = cat;
        q.progress = 0;
        q.target = tgt;
        q.rewardItem = rw;
        q.rewardCount = rwc;
    };
    setQ(0, "Kumpulkan Kayu & Batu", "Kumpulkan minimal 24 Kayu untuk memperkuat base", QuestCategory::Gather, 24, ItemId::Ammo, 20);
    setQ(1, "Bangun Pertahanan Base", "Bangun minimal 4 struktur pertahanan di menu Base", QuestCategory::Main, 4, ItemId::Metal, 10);
    setQ(2, "Selamatkan Penyintas", "Temukan & rekrut survivor baru di luar base", QuestCategory::Rescue, 7, ItemId::Medkit, 2);
    setQ(3, "Eksplorasi Desa Utara", "Jelajahi desa terbengkalai di utara peta", QuestCategory::Explore, 1, ItemId::Shotgun, 1);
    setQ(4, "Eksplorasi Pos Militer", "Capai Pos Militer di timur laut peta", QuestCategory::Explore, 1, ItemId::Ammo, 30);
    setQ(5, "Bertahan Dari Raid", "Bertahan dan kalahkan gelombang Zombie Raid", QuestCategory::Defense, 1, ItemId::Components, 6);

    // Spawn zombie awal di luar zona aman Base
    for (int i = 0; i < 14; ++i) {
        float ang = (static_cast<float>(i) / 14.0f) * 2.0f * PI;
        float dist = m_rng.range(26.0f, 64.0f);
        Vec3 zp(std::cos(ang) * dist, 0.0f, std::sin(ang) * dist);
        ZombieType zt = static_cast<ZombieType>(i % static_cast<int>(ZombieType::Count));
        spawnZombie(zt, zp, false);
    }

    m_audio.emitVoiceLine(JobVoiceRole::Soldier, "Raka [Soldier]", "Radio aktif! Patroli siap menjaga perimeter base.", 1.0f, 0.95f);
}

void GameEngine::rebuildDynamicColliders() {
    m_collision.clearDynamic();
    for (int i = 0; i < MAX_BASE_STRUCTURES; ++i) {
        const BaseStructure& s = m_state.structures[i];
        if (!s.built) continue;
        if (s.type == StructureType::SpikeTrap) continue;
        if (s.type == StructureType::Gate && s.gateOpen) continue;
        m_collision.addDynamicBox(
            Vec3(s.pos.x - s.halfSize.x, 0.0f, s.pos.z - s.halfSize.z),
            Vec3(s.pos.x + s.halfSize.x, s.halfSize.y * 2.0f, s.pos.z + s.halfSize.z)
        );
    }
}

void GameEngine::spawnZombie(ZombieType type, const Vec3& pos, bool isRaid) {
    for (int i = 0; i < MAX_ZOMBIES; ++i) {
        if (m_state.zombies[i].active) continue;
        ZombieEntity& z = m_state.zombies[i];
        z = ZombieEntity{};
        z.active = true;
        z.isRaidZombie = isRaid;
        z.type = type;
        z.pos = pos;
        z.patrolTarget = pos;
        z.ai = isRaid ? ZombieAIState::Chase : ZombieAIState::Patrol;
        z.groanTimer = m_rng.range(1.5f, 5.5f);

        switch (type) {
            case ZombieType::Normal:   z.maxHp = 60;  z.speed = 2.4f; z.damage = 10; z.detectRange = 18; break;
            case ZombieType::Runner:   z.maxHp = 45;  z.speed = 4.9f; z.damage =  9; z.detectRange = 22; break;
            case ZombieType::Tank:     z.maxHp = 220; z.speed = 1.6f; z.damage = 26; z.detectRange = 18; break;
            case ZombieType::Screamer: z.maxHp = 55;  z.speed = 2.8f; z.damage =  8; z.detectRange = 26; break;
            case ZombieType::Crawler:  z.maxHp = 40;  z.speed = 2.1f; z.damage = 12; z.detectRange = 14; break;
            case ZombieType::Armored:  z.maxHp = 150; z.speed = 1.9f; z.damage = 15; z.detectRange = 17; break;
            case ZombieType::Special:  z.maxHp = 135; z.speed = 3.8f; z.damage = 18; z.detectRange = 24; break;
            default: break;
        }
        z.hp = z.maxHp;
        return;
    }
}

void GameEngine::spawnProjectile(const Vec3& origin, const Vec3& dir, float speed, float damage, bool fromPlayer) {
    for (int i = 0; i < MAX_PROJECTILES; ++i) {
        if (m_state.projectiles[i].active) continue;
        Projectile& p = m_state.projectiles[i];
        p.active = true;
        p.fromPlayer = fromPlayer;
        p.pos = origin;
        p.vel = dir * speed;
        p.damage = damage;
        p.life = 1.1f;
        return;
    }
}

void GameEngine::alertZombiesBySound(const Vec3& soundPos, float radius) {
    const float rSq = radius * radius;
    for (int i = 0; i < MAX_ZOMBIES; ++i) {
        ZombieEntity& z = m_state.zombies[i];
        if (!z.active) continue;
        if (z.pos.distSqXZ(soundPos) <= rSq && z.ai != ZombieAIState::Chase && z.ai != ZombieAIState::Attack) {
            z.ai = ZombieAIState::ReactToSound;
            z.investigatePos = soundPos;
            z.stateTimer = 7.0f;
        }
    }
}

void GameEngine::setMenuStatus(const char* msg) {
    std::snprintf(m_state.menu.statusMsg, sizeof(m_state.menu.statusMsg), "%s", msg);
    m_state.menu.statusTimer = 2.8f;
}

void GameEngine::updateDayNightAndWeather(float dt) {
    // 1 jam game = ~10 detik real time (siklus 24 jam = 4 menit)
    m_state.timeOfDay += dt * 0.1f;
    if (m_state.timeOfDay >= 24.0f) {
        m_state.timeOfDay -= 24.0f;
        m_state.dayNumber++;
    }

    m_state.weatherTimer -= dt;
    if (m_state.weatherTimer <= 0.0f) {
        m_state.weather = static_cast<WeatherType>(m_rng.rangeInt(0, static_cast<int>(WeatherType::Count) - 1));
        m_state.weatherTimer = m_rng.range(35.0f, 75.0f);
    }

    if (m_state.lightningFlash > 0.0f) {
        m_state.lightningFlash = clampf(m_state.lightningFlash - dt * 2.5f, 0.0f, 1.0f);
    }
    if (m_state.weather == WeatherType::Thunderstorm) {
        m_state.nextThunderTimer -= dt;
        if (m_state.nextThunderTimer <= 0.0f) {
            m_state.lightningFlash = 1.0f;
            m_state.nextThunderTimer = m_rng.range(7.0f, 16.0f);
            m_audio.playSfx(SfxId::Thunder, 5.0f, 3, m_world.isInsideBuilding(m_state.player.pos));
        }
    }

    // Reaksi cuaca pemain
    m_state.player.weatherReactTimer -= dt;
    if (m_state.player.weatherReactTimer <= 0.0f) {
        m_state.player.weatherReactTimer = 26.0f;
        if (m_state.weather == WeatherType::Rain || m_state.weather == WeatherType::Thunderstorm) {
            m_audio.emitVoiceLine(JobVoiceRole::Player, "Pemain", "Hujan deras... jarak pandang berkurang!", 8.0f, 1.0f);
        } else if (m_state.timeOfDay >= 21.0f || m_state.timeOfDay < 5.0f) {
            m_audio.emitVoiceLine(JobVoiceRole::Player, "Pemain", "Malam semakin gelap. Zombie lebih agresif.", 8.0f, 1.0f);
        }
    }
}

void GameEngine::tryPlayerAttack(const InputState& input) {
    PlayerState& p = m_state.player;
    if (p.fireCooldown > 0.0f || p.reloadTimer > 0.0f) return;

    // Item konsumsi cepat jika dipilih di hotbar
    if (p.equipped >= EquipSlot::CookedFood) {
        if (input.firePressed) {
            ItemId id = equipSlotToItem(p.equipped);
            if (m_state.playerInv.consume(id, 1)) {
                m_audio.playSfx(SfxId::PlayerUseItem, 0.0f, 2, false);
                if (id == ItemId::CookedFood) p.hunger = clampf(p.hunger + 40.0f, 0.0f, 100.0f);
                else if (id == ItemId::Water) p.thirst = clampf(p.thirst + 45.0f, 0.0f, 100.0f);
                else if (id == ItemId::Bandage) p.health = clampf(p.health + 30.0f, 0.0f, 100.0f);
                else if (id == ItemId::Medkit) p.health = clampf(p.health + 75.0f, 0.0f, 100.0f);
                p.fireCooldown = 0.45f;
            }
        }
        return;
    }

    if (p.equipped == EquipSlot::Bat) {
        if (!input.firePressed) return;
        p.fireCooldown = 0.48f;
        p.meleeSwingTimer = 0.28f;
        m_audio.playSfx(SfxId::MeleeSwing, 0.0f, 3, false);

        const float cp = std::cos(p.pitch);
        Vec3 fwd(std::sin(p.yaw) * cp, std::sin(p.pitch), -std::cos(p.yaw) * cp);
        for (int i = 0; i < MAX_ZOMBIES; ++i) {
            ZombieEntity& z = m_state.zombies[i];
            if (!z.active) continue;
            if (z.pos.distXZ(p.pos) <= 2.6f) {
                Vec3 toZ = (z.pos - p.pos).normalized();
                if (dotVec(Vec3(fwd.x, 0, fwd.z).normalized(), Vec3(toZ.x, 0, toZ.z)) > 0.35f) {
                    float dmg = (z.type == ZombieType::Armored) ? 16.0f : 32.0f;
                    z.hp -= dmg;
                    z.hitFlash = 0.14f;
                    m_audio.playSfx(SfxId::MeleeHit, 0.5f, 3, false);
                    m_audio.playSfx(SfxId::ZombieHurt, 1.0f, 2, false);
                    if (z.hp <= 0.0f) {
                        z.active = false;
                        p.kills++;
                        if (z.isRaidZombie) m_state.raid.zombiesKilled++;
                        m_audio.playSfx(SfxId::ZombieDeath, 1.0f, 2, false);
                    }
                    break;
                }
            }
        }
        return;
    }

    // Senjata Api: Pistol (0), Shotgun (1), Rifle (2)
    const bool wantsFire = (p.equipped == EquipSlot::Rifle) ? input.fireHeld : input.firePressed;
    if (!wantsFire) return;

    ItemId reqWeapon = equipSlotToItem(p.equipped);
    if (m_state.playerInv.get(reqWeapon) <= 0) {
        m_audio.playSfx(SfxId::EmptyMag, 0.0f, 2, false);
        p.fireCooldown = 0.25f;
        return;
    }

    int mIdx = static_cast<int>(p.equipped) - 1;
    if (p.magAmmo[mIdx] <= 0) {
        m_audio.playSfx(SfxId::EmptyMag, 0.0f, 3, false);
        p.fireCooldown = 0.25f;
        return;
    }

    p.magAmmo[mIdx]--;
    p.muzzleFlashTimer = 0.06f;

    const float cp = std::cos(p.pitch);
    Vec3 fwd(std::sin(p.yaw) * cp, std::sin(p.pitch), -std::cos(p.yaw) * cp);
    Vec3 muzzle = Vec3(p.pos.x, p.pos.y + 1.48f, p.pos.z) + fwd * 0.6f;

    if (p.equipped == EquipSlot::Pistol) {
        p.fireCooldown = 0.28f;
        spawnProjectile(muzzle, fwd, 52.0f, 34.0f, true);
        m_audio.playSfx(SfxId::ShotPistol, 0.0f, 4, false);
        m_audio.playSfx(SfxId::ShellDrop, 0.3f, 1, false);
        alertZombiesBySound(p.pos, 32.0f);
    } else if (p.equipped == EquipSlot::Shotgun) {
        p.fireCooldown = 0.72f;
        for (int s = 0; s < 5; ++s) {
            Vec3 spread(
                fwd.x + m_rng.range(-0.07f, 0.07f),
                fwd.y + m_rng.range(-0.04f, 0.04f),
                fwd.z + m_rng.range(-0.07f, 0.07f)
            );
            spawnProjectile(muzzle, spread.normalized(), 48.0f, 22.0f, true);
        }
        m_audio.playSfx(SfxId::ShotShotgun, 0.0f, 5, false);
        m_audio.playSfx(SfxId::ShotDistantEcho, 8.0f, 2, false);
        alertZombiesBySound(p.pos, 48.0f);
    } else {
        p.fireCooldown = 0.13f;
        spawnProjectile(muzzle, fwd, 60.0f, 29.0f, true);
        m_audio.playSfx(SfxId::ShotRifle, 0.0f, 4, false);
        m_audio.playSfx(SfxId::ShellDrop, 0.3f, 1, false);
        alertZombiesBySound(p.pos, 42.0f);
    }
}

void GameEngine::tryInteract() {
    PlayerState& p = m_state.player;

    // 1. Keluar jika sedang di dalam kendaraan
    if (p.inVehicleIdx >= 0) {
        VehicleEntity& v = m_state.vehicles[p.inVehicleIdx];
        v.engineOn = false;
        v.speed = 0.0f;
        m_audio.playSfx(SfxId::VehStop, 0.0f, 3, false);
        m_audio.playSfx(SfxId::VehDoor, 0.0f, 3, false);

        Vec3 exitPos(v.pos.x + std::cos(v.yaw) * 2.1f, 0.0f, v.pos.z + std::sin(v.yaw) * 2.1f);
        if (m_collision.collidesXZ(exitPos, 0.42f, 1.75f)) {
            exitPos = v.pos + Vec3(0.0f, 0.0f, 2.4f);
        }
        p.pos = exitPos;
        p.inVehicleIdx = -1;
        return;
    }

    // 2. Ambil Loot terdekat
    LootNode* nodes = m_world.lootNodes();
    for (int i = 0; i < MAX_LOOT_NODES; ++i) {
        if (!nodes[i].active) continue;
        if (nodes[i].pos.distXZ(p.pos) <= 2.4f) {
            if (m_state.playerInv.add(nodes[i].item, nodes[i].amount)) {
                nodes[i].active = false;
                nodes[i].respawnTimer = 85.0f;
                m_audio.playSfx(SfxId::PlayerUseItem, 0.0f, 2, false);
                char msg[64];
                std::snprintf(msg, sizeof(msg), "Mengambil %s +%d", getItemDef(nodes[i].item).name, nodes[i].amount);
                m_audio.emitVoiceLine(JobVoiceRole::Player, "Loot", msg, 1.0f, 1.15f);
                return;
            }
        }
    }

    // 3. Rekrut Survivor liar terdekat
    for (int i = 0; i < MAX_SURVIVORS; ++i) {
        SurvivorEntity& s = m_state.survivors[i];
        if (!s.active || s.recruited) continue;
        if (s.pos.distXZ(p.pos) <= 3.2f) {
            s.recruited = true;
            m_audio.playSfx(SfxId::QuestComplete, 0.0f, 3, false);
            m_audio.emitVoiceLine(static_cast<JobVoiceRole>(s.job), s.name,
                                  "Terima kasih! Aku akan bergabung ke base sekarang.", 1.5f, 1.05f);
            return;
        }
    }

    // 4. Buka / Tutup Gerbang Base terdekat
    for (int i = 0; i < MAX_BASE_STRUCTURES; ++i) {
        BaseStructure& st = m_state.structures[i];
        if (!st.built) continue;
        if ((st.type == StructureType::Gate || st.type == StructureType::ReinforcedDoor) &&
            st.pos.distXZ(p.pos) <= 3.6f) {
            st.gateOpen = !st.gateOpen;
            rebuildDynamicColliders();
            m_audio.playSfx(SfxId::DoorGate, 0.0f, 3, false);
            return;
        }
    }

    // 5. Interaksi dengan Kendaraan terdekat (Perbaiki / Isi BBM / Masuk Kendaraan)
    for (int i = 0; i < MAX_VEHICLES; ++i) {
        VehicleEntity& v = m_state.vehicles[i];
        if (!v.active) continue;
        if (v.pos.distXZ(p.pos) <= 3.5f) {
            if (v.needsRepair) {
                if (m_state.playerInv.consume(ItemId::RepairKit, 1) ||
                    (m_state.playerInv.get(ItemId::Metal) >= 3 && m_state.playerInv.get(ItemId::Components) >= 1 &&
                     m_state.playerInv.consume(ItemId::Metal, 3) && m_state.playerInv.consume(ItemId::Components, 1))) {
                    v.needsRepair = false;
                    v.hp = v.maxHp;
                    m_audio.playSfx(SfxId::VehRepair, 0.0f, 3, false);
                    m_audio.emitVoiceLine(JobVoiceRole::Player, "Kendaraan", "Kendaraan diperbaiki dan siap dikendarai!", 1.5f, 1.0f);
                } else {
                    m_audio.playSfx(SfxId::EmptyMag, 0.0f, 2, false);
                    m_audio.emitVoiceLine(JobVoiceRole::Player, "Kendaraan", "Kendaraan rusak! Butuh Alat Servis atau 3 Besi + 1 Komponen.", 2.0f, 0.95f);
                }
                return;
            }
            if (v.fuel <= 5.0f && m_state.playerInv.consume(ItemId::Fuel, 1)) {
                v.fuel = clampf(v.fuel + 55.0f, 0.0f, v.maxFuel);
                m_audio.playSfx(SfxId::VehRefuel, 0.0f, 3, false);
                m_audio.emitVoiceLine(JobVoiceRole::Player, "Kendaraan", "Bahan bakar diisi!", 1.5f, 1.0f);
                return;
            }
            p.inVehicleIdx = i;
            v.engineOn = true;
            m_audio.playSfx(SfxId::VehDoor, 0.0f, 3, false);
            m_audio.playSfx(v.type == VehicleType::Motorcycle ? SfxId::VehStartMoto : SfxId::VehStartCar, 0.0f, 4, false);
            return;
        }
    }
}

void GameEngine::updateVehicleDriving(const InputState& input, float dt) {
    PlayerState& p = m_state.player;
    VehicleEntity& v = m_state.vehicles[p.inVehicleIdx];

    if (input.interactPressed) {
        tryInteract();
        return;
    }
    if (input.hornPressed) {
        m_audio.playSfx(v.type == VehicleType::Motorcycle ? SfxId::VehHornMoto : SfxId::VehHornCar, 0.0f, 4, false);
        alertZombiesBySound(v.pos, 46.0f);
    }

    if (v.fuel <= 0.0f || v.hp <= 0.0f) {
        v.engineOn = false;
        if (v.hp <= 0.0f) v.needsRepair = true;
        v.speed *= clampf(1.0f - 2.5f * dt, 0.0f, 1.0f);
    } else {
        v.engineOn = true;
        if (input.fireHeld) {
            v.speed += v.accelRate * dt;
            v.fuel = clampf(v.fuel - dt * 0.55f, 0.0f, v.maxFuel);
        } else if (input.aimHeld) {
            if (v.speed > 1.0f) {
                v.speed -= v.accelRate * 1.8f * dt;
                if (std::fabs(v.speed) > 4.0f) m_audio.playSfx(SfxId::VehBrake, 0.0f, 2, false);
            } else {
                v.speed -= v.accelRate * 0.65f * dt;
            }
        } else {
            v.speed *= clampf(1.0f - 1.6f * dt, 0.0f, 1.0f);
            v.fuel = clampf(v.fuel - dt * 0.08f, 0.0f, v.maxFuel);
        }
        v.speed = clampf(v.speed, -v.maxSpeed * 0.4f, v.maxSpeed);

        if (v.fuel < 15.0f) {
            v.lowFuelTimer -= dt;
            if (v.lowFuelTimer <= 0.0f) {
                v.lowFuelTimer = 4.0f;
                m_audio.playSfx(SfxId::VehLowFuelBeep, 0.0f, 3, false);
            }
        }
    }

    if (std::fabs(v.speed) > 0.35f) {
        float dirSign = (v.speed >= 0.0f) ? 1.0f : -1.0f;
        v.yaw += input.moveX * v.turnRate * dirSign * dt;
        alertZombiesBySound(v.pos, 24.0f + std::fabs(v.speed) * 1.4f);
    }

    Vec3 fwd(std::sin(v.yaw), 0.0f, -std::cos(v.yaw));
    Vec3 nextPos = v.pos + fwd * (v.speed * dt);
    float rad = (v.type == VehicleType::Motorcycle) ? 0.65f : 1.35f;

    if (m_collision.collidesXZ(nextPos, rad, 1.6f)) {
        if (std::fabs(v.speed) > 4.0f) {
            m_audio.playSfx(SfxId::VehCollision, 0.0f, 4, false);
            v.hp = clampf(v.hp - std::fabs(v.speed) * 1.4f, 0.0f, v.maxHp);
        }
        v.speed = -v.speed * 0.25f;
    } else {
        v.pos = nextPos;
    }
    v.pos.x = clampf(v.pos.x, -WORLD_HALF_EXTENT + 2.5f, WORLD_HALF_EXTENT - 2.5f);
    v.pos.z = clampf(v.pos.z, -WORLD_HALF_EXTENT + 2.5f, WORLD_HALF_EXTENT - 2.5f);

    // Tabrak zombie dengan kendaraan
    if (std::fabs(v.speed) > 4.5f) {
        for (int i = 0; i < MAX_ZOMBIES; ++i) {
            ZombieEntity& z = m_state.zombies[i];
            if (!z.active) continue;
            if (z.pos.distXZ(v.pos) < rad + 0.6f) {
                z.hp -= std::fabs(v.speed) * 6.5f;
                z.hitFlash = 0.2f;
                m_audio.playSfx(SfxId::VehCollision, 0.0f, 3, false);
                if (z.hp <= 0.0f) {
                    z.active = false;
                    p.kills++;
                    if (z.isRaidZombie) m_state.raid.zombiesKilled++;
                    m_audio.playSfx(SfxId::ZombieDeath, 1.0f, 2, false);
                }
            }
        }
    }

    p.pos = v.pos;
    p.yaw = v.yaw;
}

void GameEngine::updatePlayer(const InputState& input, float dt) {
    PlayerState& p = m_state.player;
    if (p.hurtFlash > 0.0f) p.hurtFlash = clampf(p.hurtFlash - dt * 2.5f, 0.0f, 1.0f);
    if (p.fireCooldown > 0.0f) p.fireCooldown = clampf(p.fireCooldown - dt, 0.0f, 5.0f);
    if (p.meleeSwingTimer > 0.0f) p.meleeSwingTimer = clampf(p.meleeSwingTimer - dt, 0.0f, 1.0f);
    if (p.muzzleFlashTimer > 0.0f) p.muzzleFlashTimer = clampf(p.muzzleFlashTimer - dt, 0.0f, 1.0f);

    // Penurunan lapar & haus bertahap
    p.hunger = clampf(p.hunger - dt * 0.14f, 0.0f, 100.0f);
    p.thirst = clampf(p.thirst - dt * 0.19f, 0.0f, 100.0f);
    if (p.hunger <= 0.0f || p.thirst <= 0.0f) {
        p.health = clampf(p.health - dt * 1.4f, 0.0f, p.maxHealth);
    }

    if (p.inVehicleIdx >= 0) {
        updateVehicleDriving(input, dt);
        return;
    }

    // Ganti senjata / item
    if (input.nextItemPressed) {
        int next = (static_cast<int>(p.equipped) + 1) % static_cast<int>(EquipSlot::Count);
        p.equipped = static_cast<EquipSlot>(next);
        p.reloadTimer = 0.0f;
        m_audio.playSfx(SfxId::WeaponSwitch, 0.0f, 2, false);
    }

    // Reload / Gunakan item
    if (p.reloadTimer > 0.0f) {
        p.reloadTimer -= dt;
        if (p.reloadTimer <= 0.0f) {
            int mIdx = static_cast<int>(p.equipped) - 1;
            if (mIdx >= 0 && mIdx <= 2) {
                static const int kCap[3] = { 12, 6, 24 };
                int need = kCap[mIdx] - p.magAmmo[mIdx];
                int avail = m_state.playerInv.get(ItemId::Ammo);
                int take = (need < avail) ? need : avail;
                m_state.playerInv.consume(ItemId::Ammo, take);
                p.magAmmo[mIdx] += take;
            }
        }
    } else if (input.reloadOrUsePressed) {
        if (p.equipped >= EquipSlot::Pistol && p.equipped <= EquipSlot::Rifle) {
            int mIdx = static_cast<int>(p.equipped) - 1;
            static const int kCap[3] = { 12, 6, 24 };
            if (p.magAmmo[mIdx] < kCap[mIdx] && m_state.playerInv.get(ItemId::Ammo) > 0) {
                p.reloadTimer = 1.15f;
                m_audio.playSfx(SfxId::Reload, 0.0f, 3, false);
            }
        } else if (p.equipped >= EquipSlot::CookedFood) {
            ItemId id = equipSlotToItem(p.equipped);
            if (m_state.playerInv.consume(id, 1)) {
                m_audio.playSfx(SfxId::PlayerUseItem, 0.0f, 2, false);
                if (id == ItemId::CookedFood) p.hunger = clampf(p.hunger + 40.0f, 0.0f, 100.0f);
                else if (id == ItemId::Water) p.thirst = clampf(p.thirst + 45.0f, 0.0f, 100.0f);
                else if (id == ItemId::Bandage) p.health = clampf(p.health + 30.0f, 0.0f, 100.0f);
                else if (id == ItemId::Medkit) p.health = clampf(p.health + 75.0f, 0.0f, 100.0f);
            }
        }
    }

    if (input.interactPressed) {
        tryInteract();
    }

    p.aiming = input.aimHeld;
    const float sens = p.aiming ? 0.55f : 1.0f;
    p.yaw += input.lookX * 2.35f * sens * dt;
    p.pitch = clampf(p.pitch + input.lookY * 1.75f * sens * dt, -1.35f, 1.35f);

    Vec3 fwd(std::sin(p.yaw), 0.0f, -std::cos(p.yaw));
    Vec3 rgt(std::cos(p.yaw), 0.0f,  std::sin(p.yaw));
    Vec3 wish = fwd * input.moveZ + rgt * input.moveX;
    float wLen = wish.length();
    if (wLen > 1.0f) { wish = wish * (1.0f / wLen); wLen = 1.0f; }

    p.sprinting = input.sprintHeld && (wLen > 0.2f) && (p.stamina > 8.0f);
    if (p.sprinting) {
        p.stamina = clampf(p.stamina - dt * 15.0f, 0.0f, p.maxStamina);
    } else {
        p.stamina = clampf(p.stamina + dt * 11.0f, 0.0f, p.maxStamina);
    }

    if (p.stamina < 16.0f) {
        p.breathTimer -= dt;
        if (p.breathTimer <= 0.0f) {
            p.breathTimer = 3.2f;
            m_audio.playSfx(SfxId::PlayerBreathExhausted, 0.0f, 2, false);
        }
    }

    const float spd = p.sprinting ? 7.4f : (p.aiming ? 3.0f : 4.7f);
    const float blend = clampf((p.grounded ? 14.0f : 4.5f) * dt, 0.0f, 1.0f);
    p.vel.x += (wish.x * spd - p.vel.x) * blend;
    p.vel.z += (wish.z * spd - p.vel.z) * blend;

    if (input.jumpPressed && p.grounded) {
        p.vel.y = 7.2f;
        p.grounded = false;
    }
    p.vel.y -= 20.0f * dt;

    m_collision.moveAndSlide(p.pos, p.vel, 0.42f, 1.75f, dt, p.grounded);

    const float hSpd = std::sqrt(p.vel.x * p.vel.x + p.vel.z * p.vel.z);
    if (p.grounded && hSpd > 0.5f) {
        p.bobTimer += dt * (p.sprinting ? 13.5f : 9.0f);
        p.stepTimer -= dt;
        if (p.stepTimer <= 0.0f) {
            p.stepTimer = p.sprinting ? 0.30f : 0.46f;
            m_audio.playSfx(p.sprinting ? SfxId::PlayerSprintStep : SfxId::PlayerFootstep, 0.0f, 1, false);
            if (p.sprinting) alertZombiesBySound(p.pos, 14.0f);
        }
    }

    tryPlayerAttack(input);

    if (p.health <= 0.0f) {
        m_state.gameOver = true;
    }
}

void GameEngine::updateProjectiles(float dt) {
    for (int i = 0; i < MAX_PROJECTILES; ++i) {
        Projectile& pr = m_state.projectiles[i];
        if (!pr.active) continue;

        pr.life -= dt;
        if (pr.life <= 0.0f) { pr.active = false; continue; }

        Vec3 next = pr.pos + pr.vel * dt;
        float hitD = 0.0f;
        float stepLen = (next - pr.pos).length();
        if (m_collision.raycastHit(pr.pos, (next - pr.pos).normalized(), stepLen, hitD)) {
            pr.active = false;
            continue;
        }
        pr.pos = next;

        for (int zIdx = 0; zIdx < MAX_ZOMBIES; ++zIdx) {
            ZombieEntity& z = m_state.zombies[zIdx];
            if (!z.active) continue;
            float hitR = (z.type == ZombieType::Tank) ? 0.95f : 0.62f;
            if (z.pos.distXZ(pr.pos) <= hitR && pr.pos.y >= z.pos.y && pr.pos.y <= z.pos.y + 1.9f) {
                float dmg = pr.damage;
                if (z.type == ZombieType::Armored) dmg *= 0.62f;
                z.hp -= dmg;
                z.hitFlash = 0.16f;
                if (z.ai != ZombieAIState::Attack) {
                    z.ai = ZombieAIState::Chase;
                }
                m_audio.playSfx(SfxId::ZombieHurt, z.pos.distXZ(m_state.player.pos), 2, false);
                if (z.hp <= 0.0f) {
                    z.active = false;
                    if (pr.fromPlayer) m_state.player.kills++;
                    if (z.isRaidZombie) m_state.raid.zombiesKilled++;
                    m_audio.playSfx(SfxId::ZombieDeath, z.pos.distXZ(m_state.player.pos), 2, false);
                }
                pr.active = false;
                break;
            }
        }
    }
}

void GameEngine::updateZombies(float dt) {
    const bool isNight = (m_state.timeOfDay >= 19.5f || m_state.timeOfDay <= 5.5f);
    const float nightMul = isNight ? 1.25f : 1.0f;

    // Ambient respawn agar dunia tetap terasa hidup tanpa membebani CPU PSP
    m_ambientSpawnTimer -= dt;
    if (m_ambientSpawnTimer <= 0.0f) {
        m_ambientSpawnTimer = 9.0f;
        int activeCount = 0;
        for (int i = 0; i < MAX_ZOMBIES; ++i) {
            if (m_state.zombies[i].active) activeCount++;
        }
        if (activeCount < 14) {
            float ang = m_rng.range(0.0f, 2.0f * PI);
            float dist = m_rng.range(34.0f, 68.0f);
            Vec3 sp(clampf(m_state.player.pos.x + std::cos(ang) * dist, -74.0f, 74.0f),
                    0.0f,
                    clampf(m_state.player.pos.z + std::sin(ang) * dist, -74.0f, 74.0f));
            if (sp.distXZ(Vec3(0, 0, 0)) > 24.0f) {
                ZombieType zt = static_cast<ZombieType>(m_rng.rangeInt(0, isNight ? 6 : 5));
                spawnZombie(zt, sp, false);
            }
        }
    }

    for (int i = 0; i < MAX_ZOMBIES; ++i) {
        ZombieEntity& z = m_state.zombies[i];
        if (!z.active) continue;

        if (z.hitFlash > 0.0f) z.hitFlash = clampf(z.hitFlash - dt, 0.0f, 1.0f);
        if (z.attackCooldown > 0.0f) z.attackCooldown -= dt;
        if (z.screamCooldown > 0.0f) z.screamCooldown -= dt;

        const float distPlayer = z.pos.distXZ(m_state.player.pos);
        const float fogMult = (m_state.weather == WeatherType::Fog) ? 0.65f : 1.0f;
        const float effDetect = z.detectRange * nightMul * fogMult;

        // Cari target terdekat (Pemain atau Survivor direkrut)
        Vec3 targetPos = m_state.player.pos;
        float targetDist = distPlayer;
        int targetSurvIdx = -1;
        for (int s = 0; s < MAX_SURVIVORS; ++s) {
            if (!m_state.survivors[s].active || !m_state.survivors[s].recruited) continue;
            float ds = z.pos.distXZ(m_state.survivors[s].pos);
            if (ds < targetDist) {
                targetDist = ds;
                targetPos = m_state.survivors[s].pos;
                targetSurvIdx = s;
            }
        }

        // State Machine AI 7-State
        if (z.isRaidZombie && targetDist > effDetect) {
            z.ai = ZombieAIState::Chase;
            targetPos = Vec3(0.0f, 0.0f, 0.0f);
        } else if (targetDist <= effDetect) {
            if (z.ai == ZombieAIState::Idle || z.ai == ZombieAIState::Patrol || z.ai == ZombieAIState::ReactToSound) {
                z.ai = ZombieAIState::Detect;
                z.stateTimer = 0.45f;
                m_audio.playSfx(SfxId::ZombieDetect, distPlayer, 2, false);

                if (z.type == ZombieType::Screamer && z.screamCooldown <= 0.0f) {
                    z.screamCooldown = 14.0f;
                    m_audio.playSfx(SfxId::ZombieScreamerShriek, distPlayer, 5, false);
                    alertZombiesBySound(z.pos, 45.0f);
                }
            } else if (z.ai == ZombieAIState::Detect) {
                z.stateTimer -= dt;
                if (z.stateTimer <= 0.0f) z.ai = ZombieAIState::Chase;
            } else {
                z.ai = (targetDist <= 1.85f) ? ZombieAIState::Attack : ZombieAIState::Chase;
                z.investigatePos = targetPos;
            }
        } else if (z.ai == ZombieAIState::Chase || z.ai == ZombieAIState::Attack) {
            z.ai = ZombieAIState::Search;
            z.stateTimer = 5.0f;
        } else if (z.ai == ZombieAIState::Search || z.ai == ZombieAIState::ReactToSound) {
            z.stateTimer -= dt;
            if (z.stateTimer <= 0.0f || z.pos.distXZ(z.investigatePos) < 1.5f) {
                z.ai = ZombieAIState::Patrol;
            }
        } else if (z.ai == ZombieAIState::Idle) {
            z.stateTimer -= dt;
            if (z.stateTimer <= 0.0f) {
                z.ai = ZombieAIState::Patrol;
                z.patrolTarget = Vec3(
                    clampf(z.pos.x + m_rng.range(-12.0f, 12.0f), -72.0f, 72.0f),
                    0.0f,
                    clampf(z.pos.z + m_rng.range(-12.0f, 12.0f), -72.0f, 72.0f)
                );
            }
        } else if (z.ai == ZombieAIState::Patrol) {
            if (z.pos.distXZ(z.patrolTarget) < 1.4f) {
                z.ai = ZombieAIState::Idle;
                z.stateTimer = m_rng.range(1.2f, 3.0f);
            }
        }

        // Gerak & Serangan Zombie
        Vec3 moveDest = z.pos;
        float moveSpd = 0.0f;
        if (z.ai == ZombieAIState::Patrol) { moveDest = z.patrolTarget; moveSpd = z.speed * 0.45f; }
        else if (z.ai == ZombieAIState::Chase) { moveDest = targetPos; moveSpd = z.speed * nightMul; }
        else if (z.ai == ZombieAIState::Search || z.ai == ZombieAIState::ReactToSound) {
            moveDest = z.investigatePos; moveSpd = z.speed * 0.72f;
        }

        Vec3 delta = moveDest - z.pos;
        delta.y = 0.0f;
        float dLen = delta.length();
        if (dLen > 0.1f && moveSpd > 0.01f) {
            Vec3 dir = delta * (1.0f / dLen);
            z.yaw = std::atan2(dir.x, -dir.z);
            z.vel.x = dir.x * moveSpd;
            z.vel.z = dir.z * moveSpd;
            bool dummyG = true;
            m_collision.moveAndSlide(z.pos, z.vel, 0.40f, 1.70f, dt, dummyG);
            z.animPhase += dt * moveSpd * 2.6f;

            // Cek jika terhalang struktur pertahanan Base saat raid -> rusak struktur!
            if (z.vel.lengthSq() < 0.05f && z.attackCooldown <= 0.0f) {
                for (int b = 0; b < MAX_BASE_STRUCTURES; ++b) {
                    BaseStructure& st = m_state.structures[b];
                    if (!st.built) continue;
                    if (st.pos.distXZ(z.pos) <= (st.halfSize.x + st.halfSize.z) * 0.5f + 1.6f) {
                        st.hp -= z.damage * 0.8f;
                        z.attackCooldown = 1.3f;
                        m_state.raid.structuresDamaged++;
                        m_audio.playSfx(SfxId::ZombieAttack, distPlayer, 2, false);
                        if (st.hp <= 0.0f) {
                            st.built = false;
                            rebuildDynamicColliders();
                        }
                        break;
                    }
                }
            }

            // Langkah kaki zombie
            z.stepTimer -= dt;
            if (z.stepTimer <= 0.0f) {
                z.stepTimer = (z.type == ZombieType::Runner) ? 0.28f : 0.55f;
                if (distPlayer < 26.0f) {
                    m_audio.playSfx(z.type == ZombieType::Tank ? SfxId::ZombieFootstepHeavy : SfxId::ZombieFootstepLight,
                                    distPlayer, 1, false);
                }
            }
        }

        // Perangkap Duri Base
        for (int b = 0; b < MAX_BASE_STRUCTURES; ++b) {
            BaseStructure& st = m_state.structures[b];
            if (!st.built || st.type != StructureType::SpikeTrap) continue;
            if (st.pos.distXZ(z.pos) <= 2.4f) {
                z.hp -= 16.0f * dt;
                if (z.hp <= 0.0f) {
                    z.active = false;
                    if (z.isRaidZombie) m_state.raid.zombiesKilled++;
                    break;
                }
            }
        }
        if (!z.active) continue;

        // Serangan jarak dekat
        if (z.ai == ZombieAIState::Attack && z.attackCooldown <= 0.0f) {
            z.attackCooldown = (z.type == ZombieType::Runner) ? 0.85f : 1.25f;
            m_audio.playSfx(SfxId::ZombieAttack, distPlayer, 3, false);

            if (targetSurvIdx < 0 && m_state.player.inVehicleIdx < 0) {
                m_state.player.health = clampf(m_state.player.health - z.damage, 0.0f, m_state.player.maxHealth);
                m_state.player.hurtFlash = 0.8f;
                m_audio.playSfx(SfxId::PlayerHurt, 0.0f, 4, false);
            } else if (targetSurvIdx >= 0) {
                m_state.survivors[targetSurvIdx].hp = clampf(m_state.survivors[targetSurvIdx].hp - z.damage * 0.7f, 10.0f, 100.0f);
            }
        }

        // Suara geraman unik per jenis zombie
        z.groanTimer -= dt;
        if (z.groanTimer <= 0.0f) {
            z.groanTimer = m_rng.range(4.0f, 9.5f);
            if (distPlayer < 35.0f) {
                SfxId gId = SfxId::ZombieNormalGroan;
                switch (z.type) {
                    case ZombieType::Runner:   gId = SfxId::ZombieRunnerGroan; break;
                    case ZombieType::Tank:     gId = SfxId::ZombieTankRoar; break;
                    case ZombieType::Screamer: gId = SfxId::ZombieScreamerShriek; break;
                    case ZombieType::Crawler:  gId = SfxId::ZombieCrawlerHiss; break;
                    case ZombieType::Armored:  gId = SfxId::ZombieArmoredClank; break;
                    case ZombieType::Special:  gId = SfxId::ZombieSpecialWarble; break;
                    default: break;
                }
                m_audio.playSfx(gId, distPlayer, 1, false);
            }
        }
    }
}

void GameEngine::updateSurvivors(float dt) {
    bool generatorWorking = false;
    for (int i = 0; i < MAX_BASE_STRUCTURES; ++i) {
        if (m_state.structures[i].built && m_state.structures[i].type == StructureType::Generator &&
            m_state.structures[i].hp > 10.0f) {
            generatorWorking = true;
            break;
        }
    }
    m_state.basePowerActive = generatorWorking;

    for (int i = 0; i < MAX_SURVIVORS; ++i) {
        SurvivorEntity& s = m_state.survivors[i];
        if (!s.active) continue;

        if (!s.recruited) {
            // Survivor liar melambaikan / memanggil jika pemain dekat
            if (s.pos.distXZ(m_state.player.pos) < 16.0f) {
                s.voiceTimer -= dt;
                if (s.voiceTimer <= 0.0f) {
                    s.voiceTimer = 11.0f;
                    m_audio.emitVoiceLine(static_cast<JobVoiceRole>(s.job), s.name,
                                          "Hei! Tolong aku! Tekan BAWAH untuk merekrut.", 5.0f, 1.0f);
                }
            }
            continue;
        }

        if (s.fireCooldown > 0.0f) s.fireCooldown -= dt;
        if (s.reloadTimer > 0.0f) {
            s.reloadTimer -= dt;
            if (s.reloadTimer <= 0.0f) s.magAmmo = 12;
        }

        // Gerak menuju homePos jika masih jauh (baru direkrut dari luar)
        if (s.pos.distXZ(s.homePos) > 2.2f) {
            Vec3 d = (s.homePos - s.pos); d.y = 0.0f;
            Vec3 dir = d.normalized();
            s.yaw = std::atan2(dir.x, -dir.z);
            s.pos += dir * (3.6f * dt);
        }

        const float distP = s.pos.distXZ(m_state.player.pos);
        s.actionTimer -= dt;
        s.voiceTimer -= dt;

        // Perilaku nyata setiap dari 12 Job
        switch (s.job) {
            case SurvivorJob::Soldier:
            case SurvivorJob::Guard: {
                // Cari zombie terdekat dalam jangkauan tembak
                int bestZ = -1;
                float bestD = (s.job == SurvivorJob::Soldier) ? 26.0f : 20.0f;
                for (int z = 0; z < MAX_ZOMBIES; ++z) {
                    if (!m_state.zombies[z].active) continue;
                    float dz = s.pos.distXZ(m_state.zombies[z].pos);
                    if (dz < bestD) { bestD = dz; bestZ = z; }
                }
                if (bestZ >= 0 && s.reloadTimer <= 0.0f && s.fireCooldown <= 0.0f) {
                    const ZombieEntity& tz = m_state.zombies[bestZ];
                    Vec3 dir = (tz.pos - s.pos).normalized();
                    s.yaw = std::atan2(dir.x, -dir.z);
                    if (s.magAmmo > 0) {
                        s.magAmmo--;
                        s.fireCooldown = (s.job == SurvivorJob::Soldier) ? 0.55f : 0.85f;
                        // Suara tembakan HANYA diputar ketika Soldier/Guard benar-benar menembak!
                        spawnProjectile(s.pos + Vec3(0, 1.35f, 0), dir, 48.0f, 18.0f + s.level * 4.0f, false);
                        m_audio.playSfx(SfxId::ShotSoldier, distP, 3, false);
                        m_audio.playSfx(SfxId::ShotDistantEcho, distP + 10.0f, 1, false);
                        s.xp += 4;
                        if (s.voiceTimer <= 0.0f) {
                            s.voiceTimer = 14.0f;
                            m_audio.emitVoiceLine(static_cast<JobVoiceRole>(s.job), s.name,
                                                  s.magAmmo <= 3 ? "Amunisi hampir habis! Tetap tembak!" : "Target terlihat! Tembak!", 5.0f, 0.95f);
                        }
                    } else {
                        s.reloadTimer = 1.6f;
                        m_audio.playSfx(SfxId::Reload, distP, 2, false);
                        m_audio.emitVoiceLine(static_cast<JobVoiceRole>(s.job), s.name,
                                              "Mengisi ulang amunisi! Lindungi aku!", 4.0f, 0.95f);
                    }
                } else if (s.voiceTimer <= 0.0f && distP < 25.0f) {
                    s.voiceTimer = 26.0f;
                    m_audio.emitVoiceLine(static_cast<JobVoiceRole>(s.job), s.name,
                                          s.job == SurvivorJob::Soldier ? "Patroli sektor gerbang aman." : "Pos penjagaan aman terkendali.", 12.0f, 0.95f);
                }
                break;
            }
            case SurvivorJob::Builder: {
                if (s.actionTimer <= 0.0f) {
                    s.actionTimer = 5.0f;
                    for (int b = 0; b < MAX_BASE_STRUCTURES; ++b) {
                        BaseStructure& st = m_state.structures[b];
                        if (st.built && st.hp < st.maxHp) {
                            if (m_state.baseStorage.consume(ItemId::Wood, 1)) {
                                st.hp = clampf(st.hp + 25.0f + s.level * 5.0f, 0.0f, st.maxHp);
                                m_audio.playSfx(SfxId::BuildHammer, distP, 2, false);
                                s.xp += 6;
                                if (s.voiceTimer <= 0.0f) {
                                    s.voiceTimer = 14.0f;
                                    m_audio.emitVoiceLine(JobVoiceRole::Builder, s.name, "Memperbaiki struktur pertahanan base!", 6.0f, 0.92f);
                                }
                            } else if (s.voiceTimer <= 0.0f) {
                                s.voiceTimer = 18.0f;
                                m_audio.emitVoiceLine(JobVoiceRole::Builder, s.name, "Material kayu di gudang habis untuk perbaikan!", 8.0f, 0.92f);
                            }
                            break;
                        }
                    }
                }
                break;
            }
            case SurvivorJob::Medic: {
                if (s.actionTimer <= 0.0f) {
                    s.actionTimer = 6.0f;
                    if (m_state.player.health < 90.0f && distP < 12.0f) {
                        m_state.player.health = clampf(m_state.player.health + 8.0f + s.level * 2.0f, 0.0f, 100.0f);
                        s.xp += 5;
                        if (s.voiceTimer <= 0.0f) {
                            s.voiceTimer = 15.0f;
                            m_audio.emitVoiceLine(JobVoiceRole::Medic, s.name, "Merawat luka Anda. Kondisi stabil!", 6.0f, 1.12f);
                        }
                    }
                }
                break;
            }
            case SurvivorJob::Farmer: {
                if (s.actionTimer <= 0.0f) {
                    s.actionTimer = 22.0f;
                    m_state.baseStorage.add(ItemId::RawFood, 1 + s.level / 2);
                    m_state.baseStorage.add(ItemId::Seeds, 1);
                    s.xp += 6;
                    if (s.voiceTimer <= 0.0f && distP < 30.0f) {
                        s.voiceTimer = 22.0f;
                        m_audio.emitVoiceLine(JobVoiceRole::Farmer, s.name, "Tanaman siap dipanen! Hasil panen masuk gudang.", 10.0f, 1.05f);
                    }
                }
                break;
            }
            case SurvivorJob::Gatherer: {
                if (s.actionTimer <= 0.0f) {
                    s.actionTimer = 18.0f;
                    m_state.baseStorage.add(ItemId::Wood, 2);
                    m_state.baseStorage.add(ItemId::Stone, 1);
                    s.xp += 5;
                    if (s.voiceTimer <= 0.0f && distP < 30.0f) {
                        s.voiceTimer = 24.0f;
                        m_audio.emitVoiceLine(JobVoiceRole::Gatherer, s.name, "Kayu dan batu baru berhasil dikumpulkan!", 10.0f, 1.0f);
                    }
                }
                break;
            }
            case SurvivorJob::Scavenger: {
                if (s.actionTimer <= 0.0f) {
                    s.actionTimer = 24.0f;
                    m_state.baseStorage.add(ItemId::Metal, 1);
                    m_state.baseStorage.add(ItemId::Components, 1);
                    s.xp += 6;
                    if (s.voiceTimer <= 0.0f && distP < 32.0f) {
                        s.voiceTimer = 26.0f;
                        m_audio.emitVoiceLine(JobVoiceRole::Scavenger, s.name, "Menemukan besi dan komponen di reruntuhan!", 10.0f, 1.08f);
                    }
                }
                break;
            }
            case SurvivorJob::Hunter: {
                if (s.actionTimer <= 0.0f) {
                    s.actionTimer = 24.0f;
                    m_state.baseStorage.add(ItemId::RawFood, 2);
                    s.xp += 6;
                    if (s.voiceTimer <= 0.0f && distP < 32.0f) {
                        s.voiceTimer = 26.0f;
                        m_audio.emitVoiceLine(JobVoiceRole::Hunter, s.name, "Perburuan berhasil, daging mentah masuk gudang.", 10.0f, 0.90f);
                    }
                }
                break;
            }
            case SurvivorJob::Engineer: {
                if (s.actionTimer <= 0.0f) {
                    s.actionTimer = 12.0f;
                    if (m_state.basePowerActive && s.voiceTimer <= 0.0f && distP < 25.0f) {
                        s.voiceTimer = 30.0f;
                        m_audio.emitVoiceLine(JobVoiceRole::Engineer, s.name, "Generator beroperasi normal, listrik base aktif!", 12.0f, 0.98f);
                    }
                }
                break;
            }
            case SurvivorJob::Cook: {
                if (s.actionTimer <= 0.0f) {
                    s.actionTimer = 18.0f;
                    if (m_state.baseStorage.consume(ItemId::RawFood, 1)) {
                        m_state.baseStorage.add(ItemId::CookedFood, 2);
                        s.xp += 5;
                        if (s.voiceTimer <= 0.0f && distP < 26.0f) {
                            s.voiceTimer = 24.0f;
                            m_audio.emitVoiceLine(JobVoiceRole::Cook, s.name, "Ransum matang! Persediaan makanan bertambah.", 10.0f, 1.10f);
                        }
                    }
                }
                break;
            }
            case SurvivorJob::Quartermaster: {
                if (s.voiceTimer <= 0.0f && distP < 24.0f) {
                    s.voiceTimer = 30.0f;
                    if (m_state.baseStorage.totalItems() > m_state.baseStorage.capacity - 15) {
                        m_audio.emitVoiceLine(JobVoiceRole::Quartermaster, s.name, "Peringatan: gudang base hampir penuh!", 12.0f, 0.96f);
                    } else if (m_state.baseStorage.get(ItemId::CookedFood) < 2) {
                        m_audio.emitVoiceLine(JobVoiceRole::Quartermaster, s.name, "Persediaan makanan di gudang menipis!", 12.0f, 0.96f);
                    } else {
                        m_audio.emitVoiceLine(JobVoiceRole::Quartermaster, s.name, "Logistik keluar-masuk gudang tercatat rapi.", 14.0f, 0.96f);
                    }
                }
                break;
            }
            default: { // Villager
                if (s.voiceTimer <= 0.0f && distP < 20.0f) {
                    s.voiceTimer = 28.0f;
                    m_audio.emitVoiceLine(JobVoiceRole::Villager, s.name, "Membantu merapikan base. Tetap waspada!", 12.0f, 1.06f);
                }
                break;
            }
        }

        if (s.xp >= s.level * 40 && s.level < 5) {
            s.xp = 0;
            s.level++;
        }
    }
}

void GameEngine::updateRaidSystem(float dt) {
    RaidState& r = m_state.raid;
    if (r.reportTimer > 0.0f) r.reportTimer = clampf(r.reportTimer - dt, 0.0f, 10.0f);

    if (!r.warningActive && !r.raidActive) {
        r.nextRaidTimer -= dt;
        if (r.nextRaidTimer <= 0.0f) {
            r.warningActive = true;
            r.warningTimer = 10.0f;
            m_audio.playSfx(SfxId::AlarmSiren, 5.0f, 5, false);
            m_audio.emitVoiceLine(JobVoiceRole::Guard, "Guard", "PERINGATAN! Gerombolan zombie mendekati base dari beberapa arah!", 3.0f, 0.95f);
        }
        return;
    }

    if (r.warningActive) {
        r.warningTimer -= dt;
        if (r.warningTimer <= 0.0f) {
            r.warningActive = false;
            r.raidActive = true;
            r.waveNumber++;
            r.zombiesTotal = 4 + r.waveNumber * 2;
            if (r.zombiesTotal > 12) r.zombiesTotal = 12;
            r.zombiesSpawned = 0;
            r.zombiesKilled = 0;
            r.structuresDamaged = 0;
            m_audio.emitVoiceLine(JobVoiceRole::Soldier, "Raka [Soldier]", "SERANGAN DIMULAI! Pertahankan dinding base!", 3.0f, 0.92f);
        }
        return;
    }

    // Spawn zombie raid bertahap dari 4 arah
    if (r.zombiesSpawned < r.zombiesTotal) {
        static const Vec3 kDirs[4] = {
            Vec3(0, 0, 30), Vec3(30, 0, 0), Vec3(0, 0, -30), Vec3(-30, 0, 0)
        };
        while (r.zombiesSpawned < r.zombiesTotal) {
            Vec3 sp = kDirs[r.zombiesSpawned % 4] + Vec3(m_rng.range(-4.0f, 4.0f), 0.0f, m_rng.range(-4.0f, 4.0f));
            ZombieType zt = (r.zombiesSpawned == r.zombiesTotal - 1 && r.waveNumber >= 2)
                                ? ZombieType::Tank
                                : static_cast<ZombieType>(r.zombiesSpawned % 5);
            spawnZombie(zt, sp, true);
            r.zombiesSpawned++;
        }
    }

    int raidAlive = 0;
    for (int i = 0; i < MAX_ZOMBIES; ++i) {
        if (m_state.zombies[i].active && m_state.zombies[i].isRaidZombie) raidAlive++;
    }

    if (raidAlive == 0 && r.zombiesSpawned >= r.zombiesTotal) {
        r.raidActive = false;
        r.reportTimer = 6.0f;
        r.nextRaidTimer = 110.0f;
        m_state.quests[5].progress = 1;
        m_audio.playSfx(SfxId::QuestComplete, 0.0f, 4, false);
        m_audio.emitVoiceLine(JobVoiceRole::Soldier, "Raka [Soldier]", "Pertempuran selesai! Base berhasil dipertahankan!", 4.0f, 0.95f);
    }
}

void GameEngine::updateQuests() {
    // 0: Gather Kayu
    m_state.quests[0].progress = m_state.playerInv.get(ItemId::Wood) + m_state.baseStorage.get(ItemId::Wood);
    if (m_state.quests[0].progress >= m_state.quests[0].target) m_state.quests[0].completed = true;

    // 1: Build Structures
    int builtCnt = 0;
    for (int i = 0; i < NUM_STRUCTURE_BLUEPRINTS; ++i) {
        if (m_state.structures[i].built) builtCnt++;
    }
    m_state.quests[1].progress = builtCnt;
    if (builtCnt >= m_state.quests[1].target) m_state.quests[1].completed = true;

    // 2: Recruit Survivors
    int recCnt = 0;
    for (int i = 0; i < MAX_SURVIVORS; ++i) {
        if (m_state.survivors[i].recruited) recCnt++;
    }
    m_state.quests[2].progress = recCnt;
    if (recCnt >= m_state.quests[2].target) m_state.quests[2].completed = true;

    // 3 & 4: Explore Village & Military
    ZoneBiome b = m_world.biomeAt(m_state.player.pos);
    if (b == ZoneBiome::Village) m_state.visitedVillage = true;
    if (b == ZoneBiome::MilitaryOutpost) m_state.visitedMilitary = true;
    m_state.quests[3].progress = m_state.visitedVillage ? 1 : 0;
    m_state.quests[3].completed = m_state.visitedVillage;
    m_state.quests[4].progress = m_state.visitedMilitary ? 1 : 0;
    m_state.quests[4].completed = m_state.visitedMilitary;

    // 5: Defense Raid
    if (m_state.quests[5].progress >= m_state.quests[5].target) m_state.quests[5].completed = true;
}

void GameEngine::handleMenuInput(const InputState& input) {
    MenuState& m = m_state.menu;
    if (m.statusTimer > 0.0f) m.statusTimer = clampf(m.statusTimer - 0.016f, 0.0f, 5.0f);

    if (input.menuTogglePressed || (input.newlyPressed & PSP_CTRL_CIRCLE)) {
        m.open = false;
        m_audio.playSfx(SfxId::UiClick, 0.0f, 2, false);
        return;
    }

    if (input.newlyPressed & PSP_CTRL_LTRIGGER) {
        int t = (static_cast<int>(m.tab) + static_cast<int>(MenuTab::Count) - 1) % static_cast<int>(MenuTab::Count);
        m.tab = static_cast<MenuTab>(t);
        m.cursor = 0;
        m_audio.playSfx(SfxId::UiClick, 0.0f, 2, false);
    }
    if (input.newlyPressed & PSP_CTRL_RTRIGGER) {
        int t = (static_cast<int>(m.tab) + 1) % static_cast<int>(MenuTab::Count);
        m.tab = static_cast<MenuTab>(t);
        m.cursor = 0;
        m_audio.playSfx(SfxId::UiClick, 0.0f, 2, false);
    }

    int maxRows = 10;
    if (m.tab == MenuTab::InventoryCraft) maxRows = (m.subMode == 0) ? static_cast<int>(ItemId::Count) : NUM_CRAFT_RECIPES;
    else if (m.tab == MenuTab::SurvivorsJobs) maxRows = MAX_SURVIVORS;
    else if (m.tab == MenuTab::BaseDefense) maxRows = NUM_STRUCTURE_BLUEPRINTS;
    else if (m.tab == MenuTab::Quests) maxRows = MAX_QUESTS;
    else maxRows = 9;

    if (input.newlyPressed & PSP_CTRL_UP)   { m.cursor = (m.cursor + maxRows - 1) % maxRows; m_audio.playSfx(SfxId::UiClick, 0, 1, false); }
    if (input.newlyPressed & PSP_CTRL_DOWN) { m.cursor = (m.cursor + 1) % maxRows; m_audio.playSfx(SfxId::UiClick, 0, 1, false); }

    const bool leftP  = (input.newlyPressed & PSP_CTRL_LEFT) != 0;
    const bool rightP = (input.newlyPressed & PSP_CTRL_RIGHT) != 0;
    const bool crossP = (input.newlyPressed & PSP_CTRL_CROSS) != 0;

    if (m.tab == MenuTab::InventoryCraft) {
        if (leftP || rightP) {
            m.subMode = 1 - m.subMode;
            m.cursor = 0;
            m_audio.playSfx(SfxId::UiClick, 0, 1, false);
        } else if (crossP && m.subMode == 1) {
            if (m_state.playerInv.craft(m.cursor)) {
                m_audio.playSfx(SfxId::PlayerUseItem, 0, 3, false);
                setMenuStatus("Berhasil membuat item!");
            } else {
                m_audio.playSfx(SfxId::EmptyMag, 0, 2, false);
                setMenuStatus("Material tidak cukup untuk crafting!");
            }
        } else if (crossP && m.subMode == 0) {
            // Transfer / ambil 1 item dari gudang base ke tas jika tersedia
            ItemId id = static_cast<ItemId>(m.cursor);
            if (m_state.baseStorage.consume(id, 1)) {
                m_state.playerInv.add(id, 1);
                setMenuStatus("Mengambil 1 item dari gudang base.");
            }
        }
    } else if (m.tab == MenuTab::SurvivorsJobs) {
        SurvivorEntity& s = m_state.survivors[m.cursor];
        if (s.recruited && (leftP || rightP)) {
            int j = static_cast<int>(s.job);
            int nj = leftP ? (j + static_cast<int>(SurvivorJob::Count) - 1) % static_cast<int>(SurvivorJob::Count)
                           : (j + 1) % static_cast<int>(SurvivorJob::Count);
            s.job = static_cast<SurvivorJob>(nj);
            m_audio.emitVoiceLine(static_cast<JobVoiceRole>(s.job), s.name, "Siap menjalankan tugas baru!", 1.5f, 1.0f);
            setMenuStatus("Job survivor diubah!");
        }
    } else if (m.tab == MenuTab::BaseDefense && crossP) {
        const StructureBlueprint& bp = getStructureBlueprint(m.cursor);
        BaseStructure& st = m_state.structures[m.cursor];
        if (!st.built) {
            auto hasMat = [&](ItemId id, int cost) {
                return (m_state.playerInv.get(id) + m_state.baseStorage.get(id)) >= cost;
            };
            auto takeMat = [&](ItemId id, int cost) {
                int fromBase = (m_state.baseStorage.get(id) < cost) ? m_state.baseStorage.get(id) : cost;
                m_state.baseStorage.consume(id, fromBase);
                m_state.playerInv.consume(id, cost - fromBase);
            };
            if (hasMat(ItemId::Wood, bp.woodCost) && hasMat(ItemId::Stone, bp.stoneCost) &&
                hasMat(ItemId::Metal, bp.metalCost) && hasMat(ItemId::Components, bp.compCost)) {
                takeMat(ItemId::Wood, bp.woodCost);
                takeMat(ItemId::Stone, bp.stoneCost);
                takeMat(ItemId::Metal, bp.metalCost);
                takeMat(ItemId::Components, bp.compCost);
                st.built = true;
                st.hp = st.maxHp;
                rebuildDynamicColliders();
                m_audio.playSfx(SfxId::BuildHammer, 0, 3, false);
                m_audio.emitVoiceLine(JobVoiceRole::Builder, "Budi [Builder]", "Struktur baru selesai dibangun!", 2.0f, 0.92f);
                setMenuStatus("Struktur berhasil dibangun!");
            } else {
                m_audio.emitVoiceLine(JobVoiceRole::Builder, "Budi [Builder]", "Material tidak cukup untuk membangun!", 2.0f, 0.92f);
                setMenuStatus("Material tidak cukup!");
            }
        } else if (st.hp < st.maxHp) {
            if (m_state.playerInv.consume(ItemId::Wood, 2) || m_state.baseStorage.consume(ItemId::Wood, 2)) {
                st.hp = st.maxHp;
                m_audio.playSfx(SfxId::BuildHammer, 0, 3, false);
                setMenuStatus("Struktur diperbaiki penuh!");
            } else {
                setMenuStatus("Butuh 2 Kayu untuk perbaikan.");
            }
        } else if (st.type == StructureType::Gate || st.type == StructureType::ReinforcedDoor) {
            st.gateOpen = !st.gateOpen;
            rebuildDynamicColliders();
            m_audio.playSfx(SfxId::DoorGate, 0, 2, false);
            setMenuStatus(st.gateOpen ? "Gerbang dibuka." : "Gerbang ditutup.");
        }
    } else if (m.tab == MenuTab::Quests && crossP) {
        QuestEntry& q = m_state.quests[m.cursor];
        if (q.completed && !q.rewardClaimed) {
            q.rewardClaimed = true;
            m_state.playerInv.add(q.rewardItem, q.rewardCount);
            m_audio.playSfx(SfxId::QuestComplete, 0, 4, false);
            setMenuStatus("Hadiah quest diterima!");
        } else {
            setMenuStatus("Quest belum selesai atau hadiah sudah diambil.");
        }
    } else if (m.tab == MenuTab::SystemAudioSave) {
        AudioVolumes& v = m_audio.volumes();
        int* targets[6] = { &v.music, &v.dialog, &v.weapon, &v.zombie, &v.vehicle, &v.ambient };
        if (m.cursor >= 3 && (leftP || rightP)) {
            int& val = *targets[m.cursor - 3];
            val = clampi(val + (rightP ? 5 : -5), 0, 100);
            m_audio.playSfx(SfxId::UiClick, 0, 1, false);
        } else if (crossP) {
            if (m.cursor == 0) {
                bool ok = SaveSystem::saveGame(m_state, m_audio.volumes());
                setMenuStatus(ok ? "Game disimpan ke SAVE.DAT!" : "Gagal menyimpan game.");
            } else if (m.cursor == 1) {
                bool ok = SaveSystem::loadGame(m_state, m_audio.volumes());
                if (ok) rebuildDynamicColliders();
                setMenuStatus(ok ? "Game dimuat dari SAVE.DAT!" : "File SAVE.DAT belum ada.");
            } else if (m.cursor == 2) {
                m_state.timeOfDay += 6.0f;
                if (m_state.timeOfDay >= 24.0f) { m_state.timeOfDay -= 24.0f; m_state.dayNumber++; }
                m_state.player.stamina = 100.0f;
                m_state.player.health = clampf(m_state.player.health + 25.0f, 0.0f, 100.0f);
                setMenuStatus("Istirahat 6 jam selesai (+Stamina & HP).");
            }
        }
    }
}

void GameEngine::update(const InputState& input, float dt) {
    if (m_state.gameOver) {
        if (input.menuTogglePressed) {
            if (!SaveSystem::loadGame(m_state, m_audio.volumes())) {
                initNewGame();
            }
            rebuildDynamicColliders();
        }
        return;
    }

    if (m_state.menu.open) {
        handleMenuInput(input);
    } else if (input.menuTogglePressed) {
        m_state.menu.open = true;
        m_audio.playSfx(SfxId::UiClick, 0.0f, 2, false);
    } else {
        updateDayNightAndWeather(dt);
        updatePlayer(input, dt);
        updateProjectiles(dt);
        updateZombies(dt);
        updateSurvivors(dt);
        updateRaidSystem(dt);
        updateQuests();
        m_world.updateStreamingAndLoot(m_state.player.pos, dt);
    }

    // Update state audio kontinyu (mesin kendaraan, jarak, cuaca, malam, generator, sirine)
    ContinuousAudioState cont{};
    if (m_state.player.inVehicleIdx >= 0) {
        const VehicleEntity& v = m_state.vehicles[m_state.player.inVehicleIdx];
        cont.inVehicle = true;
        cont.vehicleType = static_cast<int>(v.type);
        cont.vehicleEngineOn = v.engineOn;
        cont.vehicleSpeedNorm = clampf(std::fabs(v.speed) / v.maxSpeed, 0.0f, 1.0f);
        cont.vehicleDamaged = v.hp < (v.maxHp * 0.4f);
        cont.vehicleOnRoad = m_world.isOnRoad(v.pos);
    }
    for (int i = 0; i < MAX_VEHICLES; ++i) {
        if (i == m_state.player.inVehicleIdx) continue;
        float d = m_state.vehicles[i].pos.distXZ(m_state.player.pos);
        if (d < cont.nearestVehicleDist) {
            cont.nearestVehicleDist = d;
            cont.nearestVehicleEngineOn = m_state.vehicles[i].engineOn;
        }
    }
    cont.weatherRain = (m_state.weather == WeatherType::Rain) ? 0.65f
                     : (m_state.weather == WeatherType::Thunderstorm ? 1.0f : 0.0f);
    cont.weatherWind = (m_state.weather == WeatherType::Thunderstorm || m_state.weather == WeatherType::Overcast) ? 0.75f : 0.25f;
    cont.isNight = (m_state.timeOfDay >= 19.5f || m_state.timeOfDay <= 5.5f);
    cont.inForest = (m_world.biomeAt(m_state.player.pos) == ZoneBiome::Forest);
    cont.inBuilding = m_world.isInsideBuilding(m_state.player.pos);
    cont.generatorActive = m_state.basePowerActive;
    cont.generatorDist = m_state.player.pos.distXZ(kBlueprints[10].defaultPos);
    cont.raidAlarmActive = m_state.raid.warningActive || m_state.raid.raidActive;

    m_audio.updateContinuous(cont, dt);
}

void GameEngine::render(float elapsedSec) {
    m_renderer.renderFrame(m_state, m_world, m_audio, elapsedSec);
}

} // namespace zls
