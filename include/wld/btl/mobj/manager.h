#pragma once

// The battle's map object manager (RTTI wld::btl::mobj::Manager, a wld::chr::Manager;
// BattleWork::m_MobjManager).

#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/btl/handle.h"
#include "wld/chr/manager.h"

namespace wld {
namespace btl {

class BattleWork;

namespace mobj {

class Mobj;

/** The battle's map objects. */
class Manager : public chr::Manager {
public:
    /** `group` is the battle work (BattleWork::init). */
    explicit Manager(BattleWork* work);
    ~Manager() override;

    /** As the item manager's (slots 2 to 4). */
    void update() override;
    void updateBefore() override;
    void remove(chr::Chr* chr) override;

    /** Makes a map object called `name` ("mobj<n>" for null) of the model `modelId` (btl::mobj::Entry). */
    MobjHandle entry(const char* name, const char* modelId);

    // The battle the objects belong to.
    BattleWork* m_BattleWork;  // 0x28
    // The objects' slots (sizeof(Mobj) bytes each; BattleWork::init sizes it).
    util::FastAllocLite<Mobj, 0> m_MobjAlloc;  // 0x30 (0x28 bytes)
    // Counts the unnamed objects, for their "mobj%d" names.
    s32 m_EntryCount;  // 0x58
};
static_assert(sizeof(Manager) == 0x60, "Manager layout");
static_assert(offsetof(Manager, m_BattleWork) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_EntryCount) == 0x58, "Manager layout");

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace mobj
}  // namespace btl
}  // namespace wld
