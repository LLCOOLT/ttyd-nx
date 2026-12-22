#pragma once

#include "types.h"
#include "wld/fld/handles.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {

class Manager;

// The NPCs of the battle the field is about to enter (Manager::m_BattleEntries).
// FAKE: not in main, which inlines them at the link (fld::StateFieldEncount::update); see docs/FAKES.md.
__attribute__((visibility("hidden"))) s32 GetBattleEntryNum(const Manager* manager);
__attribute__((visibility("hidden"))) NpcHandle GetBattleEntry(const Manager* manager, s32 index);
// Puts every entry but the first, the NPC that was met, in the state `state`.
__attribute__((visibility("hidden"))) void ChangeStateBattleEntries(Manager* manager, NpcStateId state);

}  // namespace npc
}  // namespace fld
}  // namespace wld
