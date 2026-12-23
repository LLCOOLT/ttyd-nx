// wld::fld::player::Player: the style tests that the party and player code inline at link time
// from another unit (their literals are loaded from memory, not folded into immediates). The game
// has no out-of-line copies.

#include <string_view>

#include "pouch/pouch.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace player {

// FAKE: false, but known only at the link (see player.h).
bool SwitchOff() { return false; }

// FAKE: helpers of Player::updateVisibility (player.cpp), here so that they are inlined only at the link.
void SetSlitDepth(s32 depth) { g_MoveWork.slitDepth = depth; }
bool IsNot(bool value) { return !value; }

bool Player::isYoshiRide() const {
    return std::string_view(m_Style->m_Name) == "MarioYoshiRide";
}

bool Player::isJabaraJumpData() const {
    return std::string_view(m_Jump.data->name) == "mario_jabarajump";
}

bool Player::isJumpStandData() const {
    return std::string_view(m_Jump.data->name) == "mario_jumpstand";
}

bool Player::isBarrelLift() const {
    return std::string_view(m_Style->m_Name) == "MarioBarrelLift";
}

bool Player::isYoshiRideFall() const {
    return (m_Flags->action & ACTION_YOSHI_RIDE_FALL) != 0;
}

// In player_local.h, which is not included here (its helpers would be emitted in this unit as well).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) bool IsMapEki04();
bool IsMapEki04() {
    return std::string_view(pouch::g_PouchData->mapName.c_str()) == "eki_04";
}

}  // namespace player
}  // namespace fld
}  // namespace wld
