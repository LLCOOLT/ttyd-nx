// The check of the cases npc::EntryOtherTalk sets up: wld::fld::cases::Check_NpcOtherTalk.

#include "wld/fld/cases/check_npc_other_talk.h"

#include "collision/hit/relay_point.h"
#include "wld/fld/npc/npc.h"

namespace wld {
namespace fld {
namespace cases {

// By hit object: the player's access to the NPC (balloon 2), shown while the NPC is visible;
// by handle: the contact with the character.
// 0x7100571850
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
        collision::hit::RelayPoint* point = collision::hit::GetRelayTable().find(0xd, chr, locate);
        if (point != nullptr && (point->m_Flags & 0x22) != 0) {
            return true;
        }
        _checkAccess(obj, chr, 2, visible);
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
