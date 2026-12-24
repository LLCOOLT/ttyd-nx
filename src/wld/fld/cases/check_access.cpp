// The check of the cases the access natives set up: wld::fld::cases::Check_Access (the player
// talks to a character; its access balloon shows over it).

#include <string.h>

#include <string_view>

#include "collision/hit/relay_point.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/player/manager.h"

namespace wld {
namespace fld {
namespace cases {

// The hit places whose cases show their balloon over the object.
const u32 ACCESS_HIT_PLACES = collision::hit::HIT_PLACE_FLAG_ACCESS_RANGE | collision::hit::HIT_PLACE_FLAG_FRONT;

/** The one instance, which holds nothing itself. */
Check_Access* Check_Access::instance() {
    static Check_Access s_Instance;
    return &s_Instance;
}

/** Shows the access balloon over the object, for the hit places that have one. */
void Check_Access::onEntry(Obj* obj) {
    if ((obj->m_TypeMask & ACCESS_HIT_PLACES) != 0) {
        ShowBalloon(obj);
    }
}

/** Gives the character the case belongs to the balloon of the case's parameter. */
void Check_Access::ShowBalloon(Obj* obj) {
    chr::ChrHandle handle = chr::GetFieldHandle(obj->m_Locate, chr::ChrHandle());
    chr::Chr* chr = handle.get();
    if (chr == nullptr) {
        return;
    }
    const std::type_info& type = obj->m_Param.type();
    (void)type;
    Param* param = static_cast<any_unique::any_ptr<Param>*>(obj->m_Param.m_Ptr)->m_Ptr;
    handle.get()->setAccessBalloonType(param->m_BalloonType, 0);
}

/**
 * Pressing the button at the object takes the access at once. Otherwise it is offered while the player touches the
 * object, or, for a case of the access range, only taken back.
 */
bool Check_Access::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    const char* locate = obj->m_Locate;
    collision::hit::RelayPoint* point = collision::hit::GetRelayTable().find(collision::hit::HIT_PLACE_BUTTON, chr, locate);
    if (point != nullptr && (point->m_Flags & CONTACT_BEGAN) != 0 &&
        player::g_Manager->m_Param->canAccess(param->m_BalloonType)) {
        return true;
    }
    _checkAccess(obj, chr, param->m_BalloonType, (obj->m_TypeMask & collision::hit::HIT_PLACE_FLAG_ACCESS_RANGE) == 0);
    return player::g_Manager->m_Param->isActionBalloon(std::string_view(obj->m_Locate, strlen(obj->m_Locate)));
}

/** A cancelled case gives up the player's access to its object. */
void Check_Access::onCancel(Obj* obj) {
    player::CancelAccess(std::string_view(obj->m_Name, strlen(obj->m_Name)),
                         std::string_view(obj->m_Locate, strlen(obj->m_Locate)));
}

/** Shows the balloon again as the case is taken back. */
void Check_Access::onUncancel(Obj* obj) {
    if ((obj->m_TypeMask & ACCESS_HIT_PLACES) != 0) {
        ShowBalloon(obj);
    }
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
