#pragma once

// The field's NPC manager (RTTI wld::fld::npc::Manager, a wld::chr::Manager).

#include <vector>

#include "types.h"
#include "wld/chr/manager.h"

namespace wld {
namespace fld {
namespace npc {

// A battle an NPC has started that the field has not entered yet (0x20 bytes; only the count is
// read so far: wld::fld::Manager::isBattle).
struct BattleEntry {
    u8 pad_00[0x20];
};

class Npc;

class Manager : public chr::Manager {
public:
    // The NPC called `name`, or null (0x7100549fe8).
    Npc* find(const char* name);

    u8 pad_18[0x78 - 0x18];
    std::vector<BattleEntry> m_BattleEntries;  // 0x78
};

}  // namespace npc
}  // namespace fld
}  // namespace wld
