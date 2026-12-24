// The check of the cases the door links set up: wld::fld::cases::Check_Door.

#include "wld/fld/cases/check_door.h"

#include "wld/chr/handle.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/constants.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace cases {

/** The door gets the "open" balloon. */
void Check_Door::onEntry(Obj* obj) {
    chr::ChrHandle handle = chr::GetFieldHandle(obj->m_Locate, chr::ChrHandle());
    if (chr::Chr* door = handle.get()) {
        door->setAccessBalloonType(ACTION_BALLOON_TYPE_OPEN, 0);
    }
}

/**
 * The free player touches the door; true on the frame the touch starts, and while it lasts once
 * it started after the last change.
 */
bool Check_Door::check(Obj* obj, chr::Chr* chr) {
    player::Player* player = static_cast<player::Player*>(chr);
    // The release build keeps the type walk of the cast and not its result.
    const chr::ChrType* type = static_cast<const chr::ChrType*>(chr->getDefaultParam());
    const chr::ChrType* target = player::Player::GetStaticType();
    if (type != target) {
        do {
            type = type->m_Parent;
        } while (type != nullptr && type != target);
    }
    if (!player->isFree()) {
        return false;
    }
    Param* param = obj->m_Param.get<Param>();
    collision::hit::RelayPoint* point = _isHit(obj, chr);
    if (point != nullptr && ContactHasAll(point->m_Flags, ContactStayMask(obj, point))) {
        KeepContactChr(obj, point);
        if (!param->m_Touching) {
            param->m_Entered = true;
        }
        param->m_Touching = true;
    } else {
        param->m_Touching = false;
        param->m_Entered = false;
    }
    return param->m_Entered != 0;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
