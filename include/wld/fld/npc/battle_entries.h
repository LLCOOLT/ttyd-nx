#pragma once

#include "types.h"
#include "wld/fld/handles.h"
#include "wld/fld/npc/state.h"

namespace wld {
namespace fld {
namespace npc {

class Manager;

/** The NPCs of the battle the field is about to enter (Manager::m_BattleEntries). */
// FAKE: functions of their own that the game does not have: fld::StateFieldEncount::update calls them for what
// the game has written out there.
__attribute__((visibility("hidden"))) s32 GetBattleEntryNum(const Manager* manager);
__attribute__((visibility("hidden"))) NpcHandle GetBattleEntry(const Manager* manager, s32 index);
/** Puts every entry but the first, the NPC that was met, in the state `state`. */
__attribute__((visibility("hidden"))) void ChangeStateBattleEntries(Manager* manager, NpcStateId state);

}  // namespace npc
}  // namespace fld
}  // namespace wld
