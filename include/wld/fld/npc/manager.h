#pragma once

// The field's NPC manager (RTTI wld::fld::npc::Manager, a wld::chr::Manager).

#include <vector>

#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/handles.h"

namespace wld {
namespace fld {
namespace npc {

class Npc;

class Manager : public chr::Manager {
public:
    // The NPC called `name`, or null (0x7100549fe8).
    Npc* find(const char* name);

    u8 pad_18[0x78 - 0x18];
    // The NPCs that have started a battle the field has not entered yet (wld::fld::Manager::isBattle).
    // Clearing the list calls each handle's destructor through its vtable (D_GamePlay::exec,
    // 0x710064fdb8); an NPC in it does not leave the Zombie state.
    std::vector<NpcHandle> m_BattleEntries;  // 0x78
    u8 pad_90[0x9a - 0x90];
    // With Npc::m_DeleteOnEscaped, an NPC whose Escaped state ends is hidden and becomes a zombie
    // instead of going back to its previous state.
    bool m_DeleteEscaped;  // 0x9a
};

// The NPC manager, while a field is loaded (0x7102578e78).
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace npc
}  // namespace fld
}  // namespace wld
