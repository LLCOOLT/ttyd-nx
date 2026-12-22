#pragma once

// How fast the player moves.

#include "types.h"

namespace wld {
namespace fld {
namespace player {

class PlayerStateManager;

// How fast the player of `manager` moves: 0 standing, 1 walking, 2 running, 3 faster. The crowds of
// gon_03 and las_05 inline it at the link.
s32 GetMoveLevel(PlayerStateManager* manager);

}  // namespace player
}  // namespace fld
}  // namespace wld
