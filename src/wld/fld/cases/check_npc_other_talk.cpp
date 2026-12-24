// The check of the cases npc::EntryOtherTalk sets up: wld::fld::cases::Check_NpcOtherTalk.

#include "wld/fld/cases/check_npc_other_talk.h"

#include "collision/hit/relay_point.h"
#include "wld/fld/cases/check_hit.h"
#include "wld/fld/constants.h"
#include "wld/fld/npc/npc.h"

namespace wld {
namespace fld {
namespace cases {

/**
 * By hit object: pressing the button, with the talk balloon while the NPC is visible;
 * by handle: the contact with the character.
 */
bool Check_NpcOtherTalk::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    bool visible = false;
    if (npc::Npc* npc = param->m_Npc.get()) {
        if (util::GetRegistered(npc) != nullptr) {
            visible = npc->isVisible();
        }
    }
    if (!param->m_ByChr) {
        const char* locate = obj->m_Locate;
        collision::hit::RelayPoint* point = collision::hit::GetRelayTable().find(collision::hit::HIT_PLACE_BUTTON, chr, locate);
        if (point != nullptr && (point->m_Flags & CONTACT_BEGAN) != 0) {
            return true;
        }
        _checkAccess(obj, chr, ACTION_BALLOON_TYPE_TALK, visible);
        return false;
    }
    if (param->m_Chr.get() != nullptr) {
        return _isHit(obj, chr) != nullptr;
    }
    return false;
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
