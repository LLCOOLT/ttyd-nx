// An NPC's Damage state (wld::fld::npc::state::Damage).

#include "as/variable.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {
namespace state {

Damage::Damage(const char* name, s32 id) : NpcState(name, id) {}

void Damage::postCollision(Npc* npc) {}

void Damage::exit(Npc* npc) {}

/** Runs a script for the hit; it is the entry's one that the game starts here, not that of ACTION_TYPE_DAMAGE. */
void Damage::enter(Npc* npc) {
    npc->m_ActionScripts.run(ACTION_TYPE_ENTRY, ACTION_RUN_CTRL_LEVEL1);
    npc->m_DamageEventStarted = true;
    npc->m_DamageEventCount = 1;
    as::Context* ctx = npc->m_ActionScripts.m_Current.get();
    as::Context* res;
    u32 idx;
    as::HandleEntry* entry;
    if (ctx == nullptr)
        goto empty_event;
    idx = ctx->m_HandleIndex;
    if (idx == as::HandlePtr::INVALID_INDEX)
        goto empty_event;
    entry = &as::g_HandleTable[idx];
    // FAKE: keeps `entry` a value of its own.
    FAKE_VALUE(entry);
    if (entry->ptr == ctx)
        goto valid_event;
empty_event:
    npc->m_DamageEvent.m_Serial = 0;
    npc->m_DamageEvent.m_Index = as::HandlePtr::INVALID_INDEX;
    res = nullptr;
    goto join_event;
valid_event:
    {
        // FAKE: the handle table's address is taken again here.
        const u8* tbl2 = reinterpret_cast<const u8*>(
            __builtin_annotation(reinterpret_cast<u64>(as::g_HandleTable), "fake"));
        u64 serial = *reinterpret_cast<const u64*>(tbl2 + (static_cast<u64>(idx) << 4));
        npc->m_DamageEvent.m_Serial = serial;
        npc->m_DamageEvent.m_Index = idx;
        as::HandlePtr* p = entry->ptr;
        if (p != nullptr) {
            // FAKE: the handle table's address is taken again here.
            const u8* tbl3 = reinterpret_cast<const u8*>(
                __builtin_annotation(reinterpret_cast<u64>(as::g_HandleTable), "fake"));
            res = (*reinterpret_cast<const u64*>(tbl3 + (static_cast<u64>(idx) << 4)) == serial)
                      ? static_cast<as::Context*>(p)
                      : nullptr;
        } else {
            res = nullptr;
        }
    }
join_event:
    npc->m_DamageEvent.m_Ptr = res;
    npc->m_DamageHitChr.assign(npc->m_HitChr.get());
}

/** After the script the NPC leaves the field, or goes back to normal if it has HP left. */
void Damage::update(Npc* npc) {
    if (npc->m_ActionScripts.isBusy()) {
        return;
    }
    // Private work 3 holds what the NPC has left after the hit.
    npc->changeState(npc->m_Works[3]->getInt() < 1 ? NPC_STATE_EXIT : NPC_STATE_NORMAL, false);
}

}  // namespace state
}  // namespace npc
}  // namespace fld
}  // namespace wld
