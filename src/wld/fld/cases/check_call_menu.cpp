// The check of the cases the menu natives set up: wld::fld::cases::Check_CallMenu (the player
// opens the pause menu).

#include "script/game.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace cases {

/** Whether Mario may open the menu: he can be controlled and nothing has asked him to stop. */
bool Check_CallMenu::check(Obj* obj, chr::Chr* chr) {
    player::Player* player = static_cast<player::Player*>(chr);
    // The release build keeps the type walk of the cast and not its result.
    const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getDefaultParam());
    const chr::ChrType* target = player::Player::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
    }
    if (player->m_StopWait->request) {
        return false;
    }
    return player->isEnableMenu();
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
