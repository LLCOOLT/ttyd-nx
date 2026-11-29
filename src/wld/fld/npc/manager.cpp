// The field's NPC manager (wld::fld::npc::Manager) and the NPC tests the states share
// (0x7100548d70-0x710054c0f4).

#include "wld/fld/npc/manager.h"

#include <cstring>
#include <string>

#include "collision/hit/hit_info.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/player/player.h"

namespace wld {
namespace fld {
namespace npc {

// 0x7100548d70
bool IsSameBattleSet(Npc* a, Npc* b) {
    if (a == b) {
        return false;
    }
    std::string setA = a->m_BattleSetId;
    std::string setB = b->m_BattleSetId;
    return !setA.empty() && !setB.empty() && setA == setB;
}

// 0x7100548ec8 (the pool, the battle entries and m_BattleNpc are destroyed after the body)
// 0x7100549120 (the deleting destructor)
Manager::~Manager() {}

// 0x7100549164
void Manager::remove(chr::Chr* chr) {
    if (static_cast<nn::util::IntrusiveListBaseNode<chr::Chr>*>(chr)->IsLinked()) {
        m_ChrList.erase(m_ChrList.iterator_to(*chr));
    }
    Npc* npc = chr::DynamicCast<Npc>(chr);
    npc->~Npc();
    m_Pool.Free(npc);
}

// 0x71005492dc
void Manager::drawDebugName() {
    // TODO: about 2.9 KB. For each NPC of getNpcList near the player (isDebugDrawRange) and
    // asked for (isDebugDrawTarget), draws its name and, by m_DrawDebugName, its state, action
    // and battle set over its head with the debug font.
}

// 0x7100549e84
std::list<Npc*> Manager::getNpcList() {
    std::list<Npc*> list;
    for (chr::Chr& chr : m_ChrList) {
        if (chr.m_ExistState != chr::EXIST_STATE_REMOVED && chr.m_StateReady) {
            list.push_back(chr::DynamicCast<Npc>(&chr));
        }
    }
    return list;
}

// 0x7100549fe8
Npc* Manager::find(const char* name) {
    for (chr::Chr& chr : m_ChrList) {
        if (std::strcmp(chr.m_Name, name) == 0) {
            return chr::DynamicCast<Npc>(&chr);
        }
    }
    return nullptr;
}

// 0x710054a100
NpcHandle Manager::entry(const EntryData* data) {
    // TODO: about 0.5 KB: unless an NPC called data->name exists (find), takes a slot of m_Pool,
    // constructs the Npc in it (Npc::Npc(this)), links it, runs Npc::entry(data) and, for an
    // NPC from the dispos data that is defeated (m_StateManager.isDefeated), marks it defeated
    // again (setDefeat); returns its handle.
    return NpcHandle();
}

// 0x710054a30c
void Manager::entryBattle(Npc* npc, s32 arg1, s32 arg2, s32 mode) {
    m_BattleEncountType = arg1;
    m_BattleAttackMode = arg2;
    m_BattleAttackFlag = mode;
    npc->m_BattleStarted = false;
    m_BattleEntries.push_back(NpcHandle(npc));
    // TODO: about 0.7 KB: also enters the NPCs of the same battle set (IsSameBattleSet) that are
    // not in m_BattleEntries yet, and their children.
}

// 0x710054a6e0
void Manager::onBattleEnd() {
    std::list<Npc*> npcs = getNpcList();
    for (std::list<Npc*>::iterator it = npcs.begin(); it != npcs.end(); ++it) {
        (*it)->resumeMainAction();
    }
}

// 0x710054ae24
void Manager::setBattleResult(s32 result) {
    for (std::vector<NpcHandle>::iterator it = m_BattleEntries.begin(); it != m_BattleEntries.end(); ++it) {
        Npc* npc = it->get();
        if (npc == nullptr) {
            continue;
        }
        if (result == 6) {
            npc->changeState(NPC_STATE_ESCAPED, false);
        } else if (result == 4) {
            if ((m_BattleAttackFlag & 2) == 0) {
                npc->changeState(NPC_STATE_EXIT, false);
            }
            // TODO: about 0.6 KB: the NPCs of getNpcList in the same battle set
            // (IsSameBattleSet) and not m_AreaEncountDisabled leave with it.
        }
    }
}

// The flag an NPC's defeat is kept in: "<map>_<prefix>_<name>_DEFEAT" style names built from the
// field's map, the entry's prefix and, for an NPC without a prowl route, "NPC_" or
// "NPC_MapGroup_<n>_" by the map's NPC group.
// TODO: the exact pieces (0x710054a7f8 and 0x710054ab08 build them the same way) are not
// followed: the appended strings are not read yet.
static std::string DefeatFlag(const NpcEntry* entry) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_Field' in 'wld::fld::npc::Manager').
    return {};
}

// 0x710054a7f8
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void NpcEntry::setDefeat(bool defeat) {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'pouch').
}

// 0x710054ab08
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) bool NpcEntry::isDefeated() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'pouch').
    return false;
}

// 0x710054b730
bool IsBlocked(const Npc* npc, const player::Player* player) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'getHitInfos' in 'wld::chr::HitShape').
    return false;
}

// 0x710054b870
bool IsAccessedByPlayer(const Npc* npc, const player::Player* player) {
    // TODO: write the body (the draft in da205d98 did not compile: too many arguments to function call, expected single argument 'name', have 2 arguments).
    return false;
}

// The NPC's "." part (its body), or a part of the default kind when it has none.
static const chr::HitShape::Part* GetBodyPart(const Npc* npc) {
    // TODO: write the body (the draft in da205d98 did not compile: too many arguments to function call, expected single argument 'name', have 2 arguments).
    return nullptr;
}

// 0x710054b9c0
bool IsFindPlayer(const Npc* npc, const player::Player* player) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'm_ReservedStateId' in 'wld::fld::player::Player').
    return false;
}

// 0x710054bb70
bool IsLostPlayer(const Npc* npc, const player::Player* player) {
    // TODO: write the body (the draft in da205d98 did not compile: no member named 'getView' in 'wld::fld::npc::Npc').
    return false;
}

// 0x710054bd00
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void Npc::updateFreeFall() {
    // TODO: write the body (the draft in da205d98 did not compile: use of undeclared identifier 'IsPausedByField').
}

// 0x710054c048
chr::ChrHandle NpcHandle::toChrHandle() const {
    return chr::ChrHandle(get());
}

}  // namespace npc
}  // namespace fld
}  // namespace wld
