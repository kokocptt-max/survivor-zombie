#pragma once

#include "core/types.hpp"
#include <cstdint>

namespace zls {

enum class SoundCategory : uint8_t {
    Weapon = 0,
    Zombie,
    Vehicle,
    Dialog,
    Ambient,
    Music
};

enum class SfxId : uint8_t {
    None = 0,
    // Senjata & Pemain
    ShotPistol,
    ShotShotgun,
    ShotRifle,
    ShotSoldier,
    ShotDistantEcho,
    MeleeSwing,
    MeleeHit,
    ShellDrop,
    Reload,
    EmptyMag,
    WeaponSwitch,
    PlayerFootstep,
    PlayerSprintStep,
    PlayerBreathExhausted,
    PlayerHurt,
    PlayerUseItem,

    // Zombie (N + 7 Jenis)
    ZombieNormalGroan,
    ZombieRunnerGroan,
    ZombieTankRoar,
    ZombieScreamerShriek,
    ZombieCrawlerHiss,
    ZombieArmoredClank,
    ZombieSpecialWarble,
    ZombieDetect,
    ZombieAttack,
    ZombieHurt,
    ZombieDeath,
    ZombieFootstepLight,
    ZombieFootstepHeavy,

    // Kendaraan
    VehStartCar,
    VehStartMoto,
    VehStop,
    VehDoor,
    VehHornCar,
    VehHornMoto,
    VehBrake,
    VehCollision,
    VehSuspension,
    VehRefuel,
    VehRepair,
    VehLowFuelBeep,

    // Base & Lingkungan
    Thunder,
    AlarmSiren,
    DoorGate,
    BuildHammer,
    QuestComplete,
    UiClick,
    RadioChirp,
    Count
};

enum class JobVoiceRole : uint8_t {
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
    Player,
    Count
};

struct AudioVolumes {
    int music   = 55;
    int dialog  = 85;
    int weapon  = 85;
    int zombie  = 80;
    int vehicle = 80;
    int ambient = 65;
};

struct SubtitleMessage {
    char speaker[24];
    char text[96];
    float timer = 0.0f;
    uint32_t color = 0xFFFFFFFFu;
};

// State lingkungan & kendaraan kontinyu yang dibaca mixer audio tiap frame
struct ContinuousAudioState {
    bool inVehicle = false;
    int vehicleType = 0;       // 0=Pickup, 1=Sedan, 2=Van, 3=Moto, 4=Military
    bool vehicleEngineOn = false;
    float vehicleSpeedNorm = 0.0f; // 0..1
    bool vehicleDamaged = false;
    bool vehicleOnRoad = false;
    float nearestVehicleDist = 999.0f;
    bool nearestVehicleEngineOn = false;

    float weatherRain = 0.0f;  // 0..1
    float weatherWind = 0.2f;  // 0..1
    bool isNight = false;
    bool inForest = false;
    bool inBuilding = false;
    float generatorDist = 999.0f;
    bool generatorActive = false;
    bool raidAlarmActive = false;
};

class AudioSystem {
public:
    void init();
    void shutdown();

    void playSfx(SfxId id, float distanceMeters = 0.0f, int priority = 1, bool muffledInside = false);
    void emitVoiceLine(JobVoiceRole role, const char* speakerName, const char* line,
                       float cooldownSec = 3.5f, float pitchShift = 1.0f);

    void updateContinuous(const ContinuousAudioState& cont, float dt);

    AudioVolumes& volumes() { return m_volumes; }
    const AudioVolumes& volumes() const { return m_volumes; }
    const SubtitleMessage& activeSubtitle() const { return m_subtitle; }

private:
    AudioVolumes m_volumes{};
    SubtitleMessage m_subtitle{};
    float m_roleCooldowns[static_cast<int>(JobVoiceRole::Count)]{};
};

} // namespace zls
