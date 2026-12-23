#pragma once

// The battle's item manager (RTTI wld::btl::item::Manager, a wld::chr::Manager; BattleWork's
// m_ItemManager).

#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/btl/handle.h"
#include "wld/chr/manager.h"

namespace wld {
namespace btl {
namespace item {

class Item;

class Manager : public chr::Manager {
public:
    // `group` is the battle work (BattleWork::init).
    explicit Manager(void* group);
    ~Manager() override;  // 0x710079c068

    // Updates the items, then their debug text, unless the manager is stopped (slot 2;
    // 0x710079c288).
    void update() override;
    // The items' updateBefore, then lets go of the removed ones (slot 3; 0x710079c30c).
    void updateBefore() override;
    // Unlinks `chr` and gives its slot back (slot 4; 0x710079c3ac).
    void remove(chr::Chr* chr) override;

    // Makes an item of `id` called `name` ("item<n>" for null) that stays where it is put
    // (0x710079c440).
    ItemHandle entry(f32 time, const char* name, const char* id);
    // The same for an item that bounces away and is got when it lands (Mario's items thrown back
    // by GetBackItem; 0x710079c740).
    ItemHandle entryBound(const char* name, const char* id, f32 time, f32 speed, f32 height);
    // The same for an item that falls and is got when it lands (0x710079ca5c).
    ItemHandle entryFallGet(f32 time, const char* name, const char* id);
    // The same for an item that falls and stays (0x710079cd6c).
    ItemHandle entryFall(f32 time, const char* name, const char* id);

    // What the items are made with (copied to Item::m_Group; the class is not mapped).
    void* m_Group;  // 0x28
    // The items' slots (sizeof(Item) bytes each; BattleWork::init sizes it).
    util::FastAllocLite<Item, 0> m_ItemAlloc;  // 0x30 (0x28 bytes)
    // Counts the unnamed items, for their "item%d" names.
    s32 m_EntryCount;  // 0x58
};
static_assert(sizeof(Manager) == 0x60, "Manager layout");
static_assert(offsetof(Manager, m_Group) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_EntryCount) == 0x58, "Manager layout");

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace item
}  // namespace btl
}  // namespace wld
