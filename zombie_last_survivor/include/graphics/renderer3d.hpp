#pragma once

#include "audio/audio_system.hpp"
#include "core/types.hpp"
#include "game/game_state.hpp"
#include "world/world_map.hpp"

namespace zls {

class Renderer3D {
public:
    void init();
    void shutdown();

    void renderFrame(GameState& state, const WorldMap& world, const AudioSystem& audio, float elapsedSec);

private:
    void drawText2D(float x, float y, float scale, uint32_t color, const char* text);
    void drawRect2D(float x, float y, float w, float h, uint32_t color);
    void renderWorldAndEntities(GameState& state, const WorldMap& world, float elapsedSec);
    void renderViewmodel(const GameState& state, float elapsedSec);
    void renderHud(const GameState& state, const WorldMap& world, const AudioSystem& audio);
    void renderMenu(const GameState& state, const AudioSystem& audio);

    bool isSphereInFrustum(const Vec3& center, float radius,
                           const Vec3& camPos, const Vec3& camFwd, float cosHalfFov) const;
};

} // namespace zls
