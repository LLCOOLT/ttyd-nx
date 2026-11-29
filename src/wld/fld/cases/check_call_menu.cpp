// The check of the cases the menu natives set up: wld::fld::cases::Check_CallMenu (the player
// opens the pause menu).

#include "script/game.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace cases {

// 0x71008fa264
bool Check_CallMenu::check(Obj* obj, chr::Chr* chr) {
    player::Player* player = static_cast<player::Player*>(chr);
    // The release build keeps the type walk of the cast and not its result.
    static_cast<void>(chr::DynamicCast<player::Player>(chr));
    if (player->m_StopWait->request) {
        return false;
    }
    return player->isEnableMenu();
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
