// An NPC's Zombie state (wld::fld::npc::state::Zombie).

#include "wld/fld/npc/manager.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Zombie::Zombie(const char* name, s32 id) : State(name, id) {}

void Zombie::postCollision(Npc* npc) {}

void Zombie::exit(Npc* npc) {}

// 0x7100548b0c
void Zombie::update(Npc* npc) {
    if (npc->m_ActionScripts.isBusy()) {
        return;
    }
    // Skip NPCs that are in a battle entry. The handle is read through the out-of-line
    // GetHandleObject, which ThinLTO inlines only at link time: main counts the entries with its own
    // shift (lsr) apart from at()'s bound. The index is bumped before the match test, so the found
    // test closes the loop and it is not rotated (header test against max(count, 0)).
    s32 count = static_cast<s32>(g_Manager->m_BattleEntries.size());
    s32 i = 0;
    for (;;) {
        if (i >= count) {
            break;
        }
        Npc* p =
            util::GetRegistered(static_cast<Npc*>(util::GetHandleObject(g_Manager->m_BattleEntries.at(i))));
        i++;
        if (p == npc) {
            i--;
            break;
        }
    }
    if (static_cast<s64>(i) < count) {
        return;
    }
    if (npc->m_IsChild) {
        npc->hide();
        npc->m_StatusFlags |= chr::STATUS_REMOVABLE;
        if (npc->m_Parent != nullptr) {
            npc->m_Parent->removeChild(npc);
        }
        npc->m_ExistState = chr::EXIST_STATE_REMOVED;
    } else {
        npc->changeState(NPC_STATE_DEAD, false);
    }
}

void Zombie::enter(Npc* npc) {
    if (!npc->m_IsChild) {
        npc->m_StateManager.setDefeat(true);
    }
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
