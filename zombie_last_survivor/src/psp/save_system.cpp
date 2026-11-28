#include "psp/save_system.hpp"
#include <pspiofilemgr.h>
#include <cstring>

namespace {

constexpr uint32_t SAVE_MAGIC = 0x31534C5Au; // "ZLS1"
constexpr uint32_t SAVE_VERSION = 1;

struct SaveBlob {
    uint32_t magic;
    uint32_t version;
    zls::AudioVolumes volumes;
    zls::PlayerState player;
    zls::Inventory playerInv;
    zls::Inventory baseStorage;
    zls::SurvivorEntity survivors[zls::MAX_SURVIVORS];
    zls::BaseStructure structures[zls::MAX_BASE_STRUCTURES];
    zls::VehicleEntity vehicles[zls::MAX_VEHICLES];
    zls::QuestEntry quests[zls::MAX_QUESTS];
    zls::RaidState raid;
    int dayNumber;
    float timeOfDay;
    zls::WeatherType weather;
    bool basePowerActive;
    bool visitedVillage;
    bool visitedMilitary;
};

static SaveBlob g_saveScratch;

void ensureSaveDirs() {
    sceIoMkdir("ms0:/PSP", 0777);
    sceIoMkdir("ms0:/PSP/SAVEDATA", 0777);
    sceIoMkdir("ms0:/PSP/SAVEDATA/ZLSU00001", 0777);
}

const char* kSavePaths[2] = {
    "ms0:/PSP/SAVEDATA/ZLSU00001/SAVE.DAT",
    "SAVE.DAT"
};

} // namespace

namespace zls {

bool SaveSystem::saveGame(const GameState& state, const AudioVolumes& volumes) {
    ensureSaveDirs();

    g_saveScratch.magic = SAVE_MAGIC;
    g_saveScratch.version = SAVE_VERSION;
    g_saveScratch.volumes = volumes;
    g_saveScratch.player = state.player;
    g_saveScratch.playerInv = state.playerInv;
    g_saveScratch.baseStorage = state.baseStorage;
    std::memcpy(g_saveScratch.survivors, state.survivors, sizeof(state.survivors));
    std::memcpy(g_saveScratch.structures, state.structures, sizeof(state.structures));
    std::memcpy(g_saveScratch.vehicles, state.vehicles, sizeof(state.vehicles));
    std::memcpy(g_saveScratch.quests, state.quests, sizeof(state.quests));
    g_saveScratch.raid = state.raid;
    g_saveScratch.dayNumber = state.dayNumber;
    g_saveScratch.timeOfDay = state.timeOfDay;
    g_saveScratch.weather = state.weather;
    g_saveScratch.basePowerActive = state.basePowerActive;
    g_saveScratch.visitedVillage = state.visitedVillage;
    g_saveScratch.visitedMilitary = state.visitedMilitary;

    for (int p = 0; p < 2; ++p) {
        SceUID fd = sceIoOpen(kSavePaths[p], PSP_O_WRONLY | PSP_O_CREAT | PSP_O_TRUNC, 0777);
        if (fd >= 0) {
            int written = sceIoWrite(fd, &g_saveScratch, sizeof(SaveBlob));
            sceIoClose(fd);
            if (written == static_cast<int>(sizeof(SaveBlob))) {
                return true;
            }
        }
    }
    return false;
}

bool SaveSystem::loadGame(GameState& state, AudioVolumes& volumes) {
    for (int p = 0; p < 2; ++p) {
        SceUID fd = sceIoOpen(kSavePaths[p], PSP_O_RDONLY, 0777);
        if (fd >= 0) {
            int readBytes = sceIoRead(fd, &g_saveScratch, sizeof(SaveBlob));
            sceIoClose(fd);
            if (readBytes == static_cast<int>(sizeof(SaveBlob)) &&
                g_saveScratch.magic == SAVE_MAGIC &&
                g_saveScratch.version == SAVE_VERSION) {
                volumes = g_saveScratch.volumes;
                state.player = g_saveScratch.player;
                state.playerInv = g_saveScratch.playerInv;
                state.baseStorage = g_saveScratch.baseStorage;
                std::memcpy(state.survivors, g_saveScratch.survivors, sizeof(state.survivors));
                std::memcpy(state.structures, g_saveScratch.structures, sizeof(state.structures));
                std::memcpy(state.vehicles, g_saveScratch.vehicles, sizeof(state.vehicles));
                std::memcpy(state.quests, g_saveScratch.quests, sizeof(state.quests));
                state.raid = g_saveScratch.raid;
                state.dayNumber = g_saveScratch.dayNumber;
                state.timeOfDay = g_saveScratch.timeOfDay;
                state.weather = g_saveScratch.weather;
                state.basePowerActive = g_saveScratch.basePowerActive;
                state.visitedVillage = g_saveScratch.visitedVillage;
                state.visitedMilitary = g_saveScratch.visitedMilitary;
                state.gameOver = false;
                return true;
            }
        }
    }
    return false;
}

} // namespace zls
