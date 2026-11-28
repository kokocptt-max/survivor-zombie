#pragma once

#include "audio/audio_system.hpp"
#include "core/types.hpp"
#include "game/game_state.hpp"
#include "graphics/renderer3d.hpp"
#include "physics/collision.hpp"
#include "psp/input.hpp"
#include "world/world_map.hpp"

namespace zls {

class GameEngine {
public:
    bool init();
    void shutdown();
    void update(const InputState& input, float dt);
    void render(float elapsedSec);

    bool isMenuOpen() const { return m_state.menu.open; }
    bool isInVehicle() const { return m_state.player.inVehicleIdx >= 0; }

private:
    void initNewGame();
    void rebuildDynamicColliders();
    void updateDayNightAndWeather(float dt);
    void updatePlayer(const InputState& input, float dt);
    void updateVehicleDriving(const InputState& input, float dt);
    void updateProjectiles(float dt);
    void updateZombies(float dt);
    void updateSurvivors(float dt);
    void updateRaidSystem(float dt);
    void updateQuests();
    void handleMenuInput(const InputState& input);

    void tryInteract();
    void tryPlayerAttack(const InputState& input);
    void alertZombiesBySound(const Vec3& soundPos, float radius);
    void spawnZombie(ZombieType type, const Vec3& pos, bool isRaid);
    void spawnProjectile(const Vec3& origin, const Vec3& dir, float speed, float damage, bool fromPlayer);
    void setMenuStatus(const char* msg);

    GameState m_state{};
    WorldMap m_world{};
    CollisionWorld m_collision{};
    Renderer3D m_renderer{};
    AudioSystem m_audio{};
    FastRng m_rng{};
    float m_ambientSpawnTimer = 4.0f;
};

} // namespace zls
