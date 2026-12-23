// The check of the cases the access natives set up: wld::fld::cases::Check_Access (the player
// talks to a character; its access balloon shows over it).

#include <string.h>

#include <string_view>

#include "collision/hit/relay_point.h"
#include "script/game.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/player/manager.h"

namespace wld {
namespace fld {
namespace cases {

/** The one instance, which holds nothing itself. */
Check_Access* Check_Access::instance() {
    static Check_Access s_Instance;
    return &s_Instance;
}

/** Shows the access balloon over the object, for the case types that have one. */
void Check_Access::onEntry(Obj* obj) {
    if ((obj->m_TypeMask & 0x1004) != 0) {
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
 * A talk through the player's partner's "access" contact (group 13) takes the balloon at once;
 * otherwise the access is offered while the player touches the character.
 */
bool Check_Access::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    const char* locate = obj->m_Locate;
    collision::hit::RelayPoint* point = collision::hit::GetRelayTable().find(0xd, chr, locate);
    if (point != nullptr && (point->m_Flags & 0x22) != 0 &&
        player::g_Manager->m_Param->canAccess(param->m_BalloonType)) {
        return true;
    }
    _checkAccess(obj, chr, param->m_BalloonType, (obj->m_TypeMask & 0x1000) == 0);
    return player::g_Manager->m_Param->isActionBalloon(std::string_view(obj->m_Locate, strlen(obj->m_Locate)));
}

/** A cancelled case gives up the player's access to its object. */
void Check_Access::onCancel(Obj* obj) {
    player::CancelAccess(std::string_view(obj->m_Name, strlen(obj->m_Name)),
                         std::string_view(obj->m_Locate, strlen(obj->m_Locate)));
}

/** Shows the balloon again as the case is taken back. */
void Check_Access::onUncancel(Obj* obj) {
    if ((obj->m_TypeMask & 0x1004) != 0) {
        ShowBalloon(obj);
    }
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
