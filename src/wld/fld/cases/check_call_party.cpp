// The check of the cases the party natives set up: wld::fld::cases::Check_CallParty (the player
// calls the partner).

#include "script/game.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace cases {

// 0x710056feb4
bool Check_CallParty::check(Obj* obj, chr::Chr* chr) {
    player::Player* player = static_cast<player::Player*>(chr);
    // The release build keeps the type walk of the cast and not its result.
    static_cast<void>(chr::DynamicCast<player::Player>(chr));
    if (player->m_StopWait->request) {
        return false;
    }
    return player->isStartPartyAbility();
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
