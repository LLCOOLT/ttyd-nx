#pragma once

// The battle's map object manager (RTTI wld::btl::mobj::Manager, a wld::chr::Manager;
// BattleWork::m_MobjManager).

#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/btl/handle.h"
#include "wld/chr/manager.h"

namespace wld {
namespace btl {
namespace mobj {

class Mobj;

class Manager : public chr::Manager {
public:
    // `group` is the battle work (BattleWork::init).
    explicit Manager(void* group);
    ~Manager() override;  // 0x710079daa4

    // As the item manager's (slots 2 to 4; 0x710079dc1c, 0x710079dca0, 0x710079dd40).
    void update() override;
    void updateBefore() override;
    void remove(chr::Chr* chr) override;

    // Makes a map object called `name` ("mobj<n>" for null) of the model `modelId`
    // (btl::mobj::Entry; 0x710079ddd4).
    MobjHandle entry(const char* name, const char* modelId);

    // What the objects are made with (copied to Mobj::m_Group; the class is not mapped).
    void* m_Group;  // 0x28
    // The objects' slots (sizeof(Mobj) bytes each; BattleWork::init sizes it).
    util::FastAllocLite<Mobj, 0> m_MobjAlloc;  // 0x30 (0x28 bytes)
    // Counts the unnamed objects, for their "mobj%d" names.
    s32 m_EntryCount;  // 0x58
};
static_assert(sizeof(Manager) == 0x60, "Manager layout");
static_assert(offsetof(Manager, m_Group) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_EntryCount) == 0x58, "Manager layout");

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace mobj
}  // namespace btl
}  // namespace wld
