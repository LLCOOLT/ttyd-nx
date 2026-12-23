#pragma once

// A battle item (RTTI wld::btl::item::Item, a wld::item::ItemBase; that class is not mapped, so the item derives from the character here) and its state machine (RTTI
// wld::btl::item::ItemStateManager). Only what the state machine uses is mapped.

#include "types.h"
#include "wld/base/state.h"
#include "wld/btl/handle.h"
#include "wld/chr/chr.h"
#include "wld/item/item_base.h"

namespace wld {
namespace btl {
namespace item {

class Item;

// The ids the ItemStateManager constructor stores each state at.
enum ItemStateId {
    ITEM_STATE_IDLE = 0,
    ITEM_STATE_INIT = 1,
    ITEM_STATE_MAIN = 2,
    ITEM_STATE_FALL = 3,
    ITEM_STATE_GET = 4,
    ITEM_STATE_BOUND = 5,
    ITEM_STATE_NUM = 6,
};

// The state machine of a battle item (RTTI wld::btl::item::ItemStateManager, 0x48 bytes).
class ItemStateManager : public base::StateManager<Item, ItemStateId> {
public:
    explicit ItemStateManager(Item* owner);  // 0x710079d4b0
    ~ItemStateManager() override;  // 0x710079d824 (deleting)

    Item* m_Item;  // 0x40: the owner again
};
static_assert(sizeof(ItemStateManager) == 0x48, "ItemStateManager layout");
static_assert(offsetof(ItemStateManager, m_Item) == 0x40, "ItemStateManager layout");

// 0x1060 bytes (the manager's pool slots, 0x710079c440).
class Manager;

// The node of wld::item::ItemBase, between Chr's and the item's.
struct ItemBaseNode {
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<wld::item::ItemBase, chr::Chr>(); }
};

class Item : public wld::item::ItemBase {
public:
    // Made in a slot of the manager's pool (inlined into the Manager::entry functions).
    explicit Item(Manager* manager);

    // The type node (slot 7).
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Item, ItemBaseNode>(); }

    // Names the item `name`, gives it the data of item `id` and loads its model; `time` (in
    // milliseconds), `speed` and `height` drive its entry jump (0x710079b1b4; the meaning of the
    // three floats is guessed from the callers).
    void setup(const char* name, const char* id, f32 time, f32 speed, f32 height);
    // Builds the model of the item's data: its "Mt_Item" icon texture, the star stone's and the
    // coin's materials, no shadows, and the reflection off (0x710079b460; the Init state, once
    // the model is loaded).
    void setupModel();

    ~Item() override = default;        // 0x710079ad04 (deleting 0x710079af14)
    void updateVisibility() override;  // 0x710079b040: and the state's postCollision
    void updateBefore() override;      // 0x710079b090: and the model's reflection off
    void* getDefaultParam() override;  // 0x710079bd38: the type node

    void* m_Group;       // 0xf20: the manager's (Manager::m_Group)
    Manager* m_Manager;  // 0xf28
    ItemStateManager m_StateManager;  // 0xf30
    s32 m_NextState;     // 0xf78: the state the Init state changes to once the setup is done
    // Set by the entries that end in the item being got (Manager::entryBound, entryFallGet).
    bool m_GetOnLand;    // 0xf7c
    bool m_Landed;       // 0xf7d
    u8 pad_f7e[0xf80 - 0xf7e];
    f32 m_EntryFrame;    // 0xf80: setup's `time` in frames
    f32 m_EntrySpeed;    // 0xf84
    f32 m_EntryHeight;   // 0xf88
    // The height the Fall state's bound ends at (chr::Bound::groundY).
    f32 m_FallGroundY;   // 0xf8c
    // Where the item first bounces (btl::item::SetFirstBoundPos).
    math::Vec3 m_FirstBoundPos;  // 0xf90
    // The bounces so far (btl::item::IsBound: more than zero).
    s32 m_BoundCount;  // 0xfa0
    // The coins the item is worth (1 from setup).
    s32 m_Count;  // 0xfa4
    const void* m_Data;  // 0xfa8: the item's data record (item::GetData of the field)
    effect::EffectHandle m_Effect;  // 0xfb0
    // A move in progress (btl::item::JumpPosition, JumpContinue, FallPosition, MovePosition and
    // DivePosition): where it started, the position it has reached, where it ends, the frames
    // left and the speeds, as the units' (BTLUNIT::m_MovePosition and the rest).
    math::Vec3 m_MoveStartPosition;   // 0xfd0
    math::Vec3 m_MovePosition;        // 0xfe0
    math::Vec3 m_MoveTargetPosition;  // 0xff0
    f32 m_MoveFrame;      // 0x1000
    f32 m_MoveSpeed;      // 0x1004 (btl::item::SetMoveSpeed)
    f32 m_FallAccel;      // 0x1008 (btl::item::SetFallAccel)
    f32 m_JumpSpeed;      // 0x100c (btl::item::SetJumpSpeed)
    // The move's direction on the XZ plane (degrees) and its length.
    f32 m_MoveAngle;      // 0x1010
    f32 m_MoveDistance;   // 0x1014
    // The frames DivePosition has run.
    f32 m_MoveElapsed;    // 0x1018
    s32 m_MoveDirection;  // 0x101c: 1 toward +X, -1 toward -X
    u8 pad_1020[0x1030 - 0x1020];
    // As BTLUNIT::m_JumpStep (the same place in the move block, 0x980 bytes later).
    math::Vec3 m_JumpStep;  // 0x1030
    u8 pad_1040[0x1050 - 0x1040];
    // 1 once a move native has started (BTLUNIT's MOVEMODE_MOVE).
    s32 m_MoveMode;  // 0x1050
    u8 pad_1054[0x1060 - 0x1054];
};
static_assert(sizeof(Item) == 0x1060, "Item layout");
static_assert(offsetof(Item, m_Group) == 0xf20, "Item layout");
static_assert(offsetof(Item, m_BoundCount) == 0xfa0, "Item layout");
static_assert(offsetof(Item, m_MoveFrame) == 0x1000, "Item layout");
static_assert(offsetof(Item, m_MoveMode) == 0x1050, "Item layout");

// Gives the current model of `chr` the fade that keeps its own opacity (fade type 4;
// 0x710079ba38, sac::DekaMain).
void SetOriginalOpacityFade(chr::Chr* chr);

}  // namespace item
}  // namespace btl
}  // namespace wld

// Instantiated in src/wld/btl/item/item.cpp (the manager's destructor reaches the base's vtable
// through the GOT).
// Kept (possibly original): instantiated in another file, as in main.
extern template class wld::base::StateManager<wld::btl::item::Item, wld::btl::item::ItemStateId>;

namespace wld {
namespace chr {
// Out of line (0x710079bf30; the callers in the script unit, the manager and the disp natives
// call it): defined in src/wld/btl/item/manager.cpp.
template <>
btl::item::Item* DynamicCast<btl::item::Item>(Chr* chr);
}  // namespace chr
}  // namespace wld

namespace wld {
namespace chr {
// Out of line (0x710079bf30; called from the script natives and the manager): defined in
// src/wld/btl/item/item.cpp.
template <>
btl::item::Item* DynamicCast<btl::item::Item>(Chr* chr);
}  // namespace chr
}  // namespace wld
