#pragma once

#include "audio/audio_system.hpp"
#include "game/game_state.hpp"

namespace zls {

class SaveSystem {
public:
    static bool saveGame(const GameState& state, const AudioVolumes& volumes);
    static bool loadGame(GameState& state, AudioVolumes& volumes);
};

} // namespace zls
