// wld::fld::player::Player: the style tests that the party and player code inline at link time
// from another unit (their literals are loaded from memory, not folded into immediates). The game
// has no out-of-line copies.

#include <string_view>

#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace player {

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

}  // namespace player
}  // namespace fld
}  // namespace wld
