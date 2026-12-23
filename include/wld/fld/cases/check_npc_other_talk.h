#pragma once

// The check of the cases npc::EntryOtherTalk sets up (RTTI
// wld::fld::cases::Check_NpcOtherTalk): an NPC talks to another character; the case runs when
// the player talks to the NPC.

#include <stddef.h>

#include "wld/chr/handle.h"
#include "wld/fld/cases/obj.h"
#include "wld/fld/handles.h"

namespace wld {
namespace fld {
namespace cases {

class Check_NpcOtherTalk : public ObjCheck {
public:
    struct Param {
        Param() : m_ByChr(false) {}
        npc::NpcHandle m_Npc;  // 0x00: the NPC that talks
        chr::ChrHandle m_Chr;  // 0x20: the character it talks to
        // Set when the character is given by handle; otherwise the case's hit object names it.
        bool m_ByChr;  // 0x40
    };

    bool check(Obj* obj, chr::Chr* chr) override;  // 0x7100571850
    static Check_NpcOtherTalk* instance() {
        static Check_NpcOtherTalk s_Instance;
        return &s_Instance;
    }
};
static_assert(sizeof(Check_NpcOtherTalk::Param) == 0x48, "Check_NpcOtherTalk::Param layout");
static_assert(offsetof(Check_NpcOtherTalk::Param, m_ByChr) == 0x40, "Check_NpcOtherTalk::Param layout");

}  // namespace cases
}  // namespace fld
}  // namespace wld
