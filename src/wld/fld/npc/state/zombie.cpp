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
    s32 count = static_cast<s32>(g_Manager->m_BattleEntries.size());
    s64 i;
    for (i = 0; i < count; i++) {
        if (util::GetRegistered(g_Manager->m_BattleEntries.at(i).get()) == npc) {
            break;
        }
    }
    if (i < count) {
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
