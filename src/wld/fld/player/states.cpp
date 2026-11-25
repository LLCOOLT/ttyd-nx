// The destructors and the small methods of the player states whose other methods are not
// decompiled yet. Each state is a file of its own in the game (0x71008e2af8 onward).

#include <limits>

#include "wld/fld/player/player.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace fld {
namespace player {
namespace state {

void AirDown::exit(Player* player) {
    player->m_FallFromWalk = false;
    if (player->m_HitObj != nullptr) {
        player->m_HitObj->fallFromWalk = false;
    }
    player->m_SystemCtrl->fallLimitY = std::numeric_limits<f32>::infinity();
}

HammerKaiten::~HammerKaiten() {}

KoopaBreath::~KoopaBreath() {}

JabaraJump::~JabaraJump() {}

BeginShipMode::~BeginShipMode() {}

void BeginShipMode::postCollision(Player* player) {}

void BeginShipMode::exit(Player* player) {
    player->m_EraseEffectForPlaceShip = false;
}

EndShipMode::~EndShipMode() {}

void EndShipMode::postCollision(Player* player) {}

void EndShipMode::exit(Player* player) {
    player->m_SystemCtrl->shipModeEnded = true;
    player->m_EraseEffectForPlaceShip = false;
}

BeginSlitMode::~BeginSlitMode() {}

EndSlitMode::~EndSlitMode() {}

BeginRollMode::~BeginRollMode() {}

void BeginRollMode::postCollision(Player* player) {}

EndRollMode::~EndRollMode() {}

void EndRollMode::postCollision(Player* player) {}

void WaterDown::exit(Player* player) {}

void WaterUp::exit(Player* player) {}

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
