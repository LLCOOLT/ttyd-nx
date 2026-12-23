// The check of the cases the bero links set up: wld::fld::cases::Check_Bero.

#include "wld/fld/cases/check_bero.h"

#include "as/context.h"
#include "collision/hit/relay_point.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace cases {

/**
 * The player, free and with no stopping event flag, touches the link while its case's function
 * is not running.
 */
bool Check_Bero::check(Obj* obj, chr::Chr* chr) {
    player::Player* player = static_cast<player::Player*>(chr);
    // The release build keeps the type walk of the cast and not its result.
    const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getDefaultParam());
    const chr::ChrType* target = player::Player::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
    }
    if (!player->isFree() || (player->m_Flags->event & (player::EVENT_FIELD_STOP | player::EVENT_ITEMGET | player::EVENT_EXIT | player::EVENT_ENTER)) != 0) {
        return false;
    }
    if (_isHit(obj, chr) == nullptr) {
        return false;
    }
    as::Context* running = obj->m_Running.get();
    return running == nullptr || running->m_State != as::Context::STATE_RUNNING;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
