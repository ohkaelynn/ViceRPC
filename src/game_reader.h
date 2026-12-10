#pragma once

#include "game_state.h"

namespace vicerpc {

// Polls GTA VI natives via ViceHook on the game script fiber thread
// and populates a plain GameState snapshot.
class GameReader {
public:
    GameState Poll();

private:
    // Used for pause detection fallback when IS_PAUSE_MENU_ACTIVE is unavailable.
    int lastGameTimer_ = -1;
    int lastSystemTime_ = -1;
    int pausedTickStreak_ = 0;
    int lastWantedLevel_ = 0;
};

}  // namespace vicerpc
