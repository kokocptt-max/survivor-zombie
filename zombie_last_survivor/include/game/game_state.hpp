#pragma once

#include "core/types.hpp"
#include "audio/audio_system.hpp"
#include "world/items.hpp"
#include <cstdint>

namespace zls {

constexpr int MAX_ZOMBIES = 24;
constexpr int MAX_SURVIVORS = 12;
constexpr int MAX_BASE_STRUCTURES = 24;
constexpr int MAX_VEHICLES = 5;
constexpr int MAX_PROJECTILES = 32;
constexpr int MAX_QUESTS = 6;
constexpr int MAX_RAIN_DROPS = 48;

enum class WeatherType : uint8_t {
    Clear = 0,
    Cloudy,
    Overcast,
    Rain,
    Fog,
    Thunderstorm,
    Count
};

enum class ZombieType : uint8_t {
    Normal = 0,
    Runner,
    Tank,
    Screamer,
    Crawler,
    Armored,
    Special,
    Count
};

enum class ZombieAIState : uint8_t {
    Idle = 0,
    Patrol,
    Detect,
    Chase,
    Attack,
    Search,
    ReactToSound
};

struct ZombieEntity {
    bool active = false;
    bool isRaidZombie = false;
    ZombieType type = ZombieType::Normal;
    ZombieAIState ai = ZombieAIState::Patrol;
    Vec3 pos;
    Vec3 vel;
    Vec3 patrolTarget;
    Vec3 investigatePos;
    float yaw = 0.0f;
    float hp = 60.0f;
    float maxHp = 60.0f;
    float speed = 2.4f;
    float damage = 10.0f;
    float detectRange = 18.0f;
    float attackCooldown = 0.0f;
    float groanTimer = 2.0f;
    float stepTimer = 0.0f;
    float stateTimer = 0.0f;
    float screamCooldown = 0.0f;
    float hitFlash = 0.0f;
    float animPhase = 0.0f;
};

enum class SurvivorJob : uint8_t {
    Builder = 0,
    Soldier,
    Medic,
    Villager,
    Farmer,
    Gatherer,
    Scavenger,
    Hunter,
    Guard,
    Engineer,
    Cook,
    Quartermaster,
    Count
};

struct SurvivorEntity {
    bool active = false;
    bool recruited = false;
    char name[20]{};
    SurvivorJob job = SurvivorJob::Villager;
    int level = 1;
    int xp = 0;
    float hp = 100.0f;
    float maxHp = 100.0f;
    Vec3 pos;
    Vec3 homePos;
    Vec3 targetPos;
    float yaw = 0.0f;
    float actionTimer = 0.0f;
    float voiceTimer = 6.0f;
    float fireCooldown = 0.0f;
    int magAmmo = 12;
    float reloadTimer = 0.0f;
    float animPhase = 0.0f;
    int ridingVehicleIdx = -1;
};

enum class StructureType : uint8_t {
    WoodFence = 0,
    IronFence,
    DefenseWall,
    Gate,
    ReinforcedDoor,
    Barricade,
    Watchtower,
    GuardPost,
    DefenseLight,
    AlarmPost,
    Generator,
    SpikeTrap,
    Count
};

struct BaseStructure {
    bool built = false;
    bool gateOpen = false;
    StructureType type = StructureType::WoodFence;
    Vec3 pos;
    Vec3 halfSize;
    float hp = 120.0f;
    float maxHp = 120.0f;
    float durability = 100.0f;
    float trapCooldown = 0.0f;
};

enum class VehicleType : uint8_t {
    Pickup = 0,
    Sedan,
    Van,
    Motorcycle,
    Military,
    Count
};

struct VehicleEntity {
    bool active = true;
    VehicleType type = VehicleType::Pickup;
    Vec3 pos;
    float yaw = 0.0f;
    float speed = 0.0f;
    float hp = 150.0f;
    float maxHp = 150.0f;
    float fuel = 80.0f;
    float maxFuel = 100.0f;
    float maxSpeed = 16.0f;
    float accelRate = 9.0f;
    float turnRate = 2.0f;
    int maxPassengers = 2;
    int passengerCount = 0;
    bool engineOn = false;
    bool needsRepair = false;
    float lowFuelTimer = 0.0f;
    float suspTimer = 0.0f;
    Inventory trunk{};
};

struct Projectile {
    bool active = false;
    bool fromPlayer = true;
    Vec3 pos;
    Vec3 vel;
    float damage = 25.0f;
    float life = 1.2f;
};

enum class QuestCategory : uint8_t {
    Main = 0,
    Gather,
    Rescue,
    Explore,
    Defense
};

struct QuestEntry {
    char title[40]{};
    char desc[64]{};
    QuestCategory category = QuestCategory::Main;
    int progress = 0;
    int target = 1;
    bool completed = false;
    bool rewardClaimed = false;
    ItemId rewardItem = ItemId::Ammo;
    int rewardCount = 10;
};

struct PlayerState {
    Vec3 pos{ 0.0f, 0.0f, 12.0f };
    Vec3 vel{ 0.0f, 0.0f, 0.0f };
    float yaw = 0.0f;
    float pitch = 0.0f;
    bool grounded = true;
    bool sprinting = false;
    bool aiming = false;

    float health = 100.0f;
    float maxHealth = 100.0f;
    float stamina = 100.0f;
    float maxStamina = 100.0f;
    float hunger = 100.0f;
    float thirst = 100.0f;

    EquipSlot equipped = EquipSlot::Pistol;
    int magAmmo[3]{ 12, 6, 24 }; // Pistol, Shotgun, Rifle
    float reloadTimer = 0.0f;
    float fireCooldown = 0.0f;
    float meleeSwingTimer = 0.0f;
    float muzzleFlashTimer = 0.0f;

    int inVehicleIdx = -1;
    float bobTimer = 0.0f;
    float stepTimer = 0.0f;
    float breathTimer = 0.0f;
    float weatherReactTimer = 8.0f;
    float hurtFlash = 0.0f;
    int kills = 0;
};

struct RaidState {
    bool warningActive = false;
    bool raidActive = false;
    int waveNumber = 0;
    float warningTimer = 0.0f;
    float nextRaidTimer = 95.0f;
    int zombiesSpawned = 0;
    int zombiesTotal = 0;
    int zombiesKilled = 0;
    int structuresDamaged = 0;
    float reportTimer = 0.0f;
};

enum class MenuTab : uint8_t {
    InventoryCraft = 0,
    SurvivorsJobs,
    BaseDefense,
    Quests,
    SystemAudioSave,
    Count
};

struct MenuState {
    bool open = false;
    MenuTab tab = MenuTab::InventoryCraft;
    int cursor = 0;
    int subMode = 0; // misal 0=Inventori, 1=Crafting; atau pilihan aksi menu
    char statusMsg[64]{};
    float statusTimer = 0.0f;
};

struct StructureBlueprint {
    const char* name;
    StructureType type;
    Vec3 defaultPos;
    Vec3 halfSize;
    int woodCost;
    int stoneCost;
    int metalCost;
    int compCost;
    float maxHp;
};

struct GameState {
    PlayerState player{};
    Inventory playerInv{};
    Inventory baseStorage{};
    ZombieEntity zombies[MAX_ZOMBIES]{};
    SurvivorEntity survivors[MAX_SURVIVORS]{};
    BaseStructure structures[MAX_BASE_STRUCTURES]{};
    VehicleEntity vehicles[MAX_VEHICLES]{};
    Projectile projectiles[MAX_PROJECTILES]{};
    QuestEntry quests[MAX_QUESTS]{};
    RaidState raid{};
    MenuState menu{};

    int dayNumber = 1;
    float timeOfDay = 9.5f; // Jam 09:30 pagi
    WeatherType weather = WeatherType::Clear;
    float weatherTimer = 55.0f;
    float lightningFlash = 0.0f;
    float nextThunderTimer = 6.0f;
    bool basePowerActive = false;
    bool visitedVillage = false;
    bool visitedMilitary = false;
    bool gameOver = false;

    int lastFrustumCulled = 0;
    int lastVisibleChunks = 0;
};

const char* getJobName(SurvivorJob job);
const char* getWeatherName(WeatherType w);
const char* getVehicleName(VehicleType v);
const char* getZombieName(ZombieType z);
const StructureBlueprint& getStructureBlueprint(int index);
constexpr int NUM_STRUCTURE_BLUEPRINTS = 12;

} // namespace zls
