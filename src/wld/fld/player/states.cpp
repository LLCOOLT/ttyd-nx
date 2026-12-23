// State members of the player that are not in their state's file. The basic states are in manager.cpp.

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

HammerKaitenSwing::~HammerKaitenSwing() {}

JabaraJump::~JabaraJump() {}

void WaterUp::exit(Player* player) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
