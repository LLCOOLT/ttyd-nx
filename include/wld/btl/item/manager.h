#pragma once

// The battle's item manager (RTTI wld::btl::item::Manager, a wld::chr::Manager; BattleWork's
// m_ItemManager).

#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/btl/handle.h"
#include "wld/chr/manager.h"

namespace wld {
namespace btl {

class BattleWork;

namespace item {

class Item;

/** The battle's items. */
class Manager : public chr::Manager {
public:
    /** Made by BattleWork::init. */
    explicit Manager(BattleWork* work);
    ~Manager() override;

    /** Updates the items, then their debug text, unless the manager is stopped (slot 2). */
    void update() override;
    /** The items' updateBefore, then lets go of the removed ones (slot 3). */
    void updateBefore() override;
    /** Unlinks `chr` and gives its slot back (slot 4). */
    void remove(chr::Chr* chr) override;

    /** Makes an item of `id` called `name` ("item<n>" for null) that stays where it is put. */
    ItemHandle entry(f32 time, const char* name, const char* id);
    /**
     * Makes an item of `id` that bounces away and is got when it lands (Mario's items thrown back by
     * GetBackItem).
     */
    ItemHandle entryBound(const char* name, const char* id, f32 time, f32 speed, f32 height);
    /** Makes an item of `id` that falls and is got when it lands. */
    ItemHandle entryFallGet(f32 time, const char* name, const char* id);
    /** Makes an item of `id` that falls and stays where it lands. */
    ItemHandle entryFall(f32 time, const char* name, const char* id);

    // The battle the items belong to.
    BattleWork* m_BattleWork;  // 0x28
    // The items' slots (sizeof(Item) bytes each; BattleWork::init sizes it).
    util::FastAllocLite<Item, 0> m_ItemAlloc;  // 0x30 (0x28 bytes)
    // Counts the unnamed items, for their "item%d" names.
    s32 m_EntryCount;  // 0x58
};
static_assert(sizeof(Manager) == 0x60, "Manager layout");
static_assert(offsetof(Manager, m_BattleWork) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_EntryCount) == 0x58, "Manager layout");

// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace item
}  // namespace btl
}  // namespace wld
