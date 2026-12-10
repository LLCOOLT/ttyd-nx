// Player state members still to move to their own state files (JabaraJump, WaterUp, HammerKaitenSwing:
// main has each with its state's unit). The basic states are in player.cpp.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <limits>

#include "collision/dbg/debug_flag.h"
#include "fade/fade.h"
#include "gfx/anim/anim_set.h"
#include "gfx/script_targets.h"
#include "pouch/pouch.h"
#include "script/game.h"
#include "snd/manager.h"
#include "snd/voice.h"
#include "sys/time/manager.h"
#include "wld/cam/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

// 0x71009076d8
HammerKaitenSwing::~HammerKaitenSwing() {}

JabaraJump::~JabaraJump() {}

void WaterUp::exit(Player* player) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
