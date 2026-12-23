#pragma once

// An item on the field (RTTI wld::fld::item::Item, derived from wld::item::ItemBase, a
// character; constructor 0x7100457428). Only what the natives use is mapped.

#include <memory>
#include <string>

#include "eft/handle.h"
#include "math/vector.h"
#include "types.h"
#include "wld/base/state.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"
#include "wld/fld/handles.h"
#include "wld/handle.h"
#include "wld/item/item_base.h"

namespace wld {
namespace fld {
namespace data {
struct ItemData;
}

namespace item {

class Item;
class Manager;
using data::ItemData;

// The zero vector the item set-ups start their position from (a function-local static,
// guard 0x710251c960; main reaches the same one from several files).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) inline const math::Vec3& SetupZeroPos() {
    static const math::Vec3 s_Zero = nn::util::Vector3f::ConstantZero;
    return s_Zero;
}

// What the item manager's entry sets an item up from (0x7100558e7c passes it to Item::setup;
// the class name is not known). Only what setup reads is mapped. Main builds it member by
// member (the gaps left as they are), with the speed and the entry count at 1.
struct SetupParam {
    u8 pad_0[0x8 - 0x0] = {};
    void* mobj = nullptr;           // 0x8: the map object the item comes from, or null
    const char* name = nullptr;     // 0x10: the name scripts find the item by (item::Entry)
    const char* itemId = nullptr;   // 0x18: the item's name (IC_COIN when it has no data)
    math::Vec3 pos = SetupZeroPos();  // 0x20
    f32 dir = 0.0f;                 // 0x30
    union {
        f32 moveSpeed = 0.0f;       // 0x34
        f32 unk34;                  // 0x34
    };
    f32 speed = 1.0f;               // 0x38: 1 from the script entries
    u8 pad_3c[0x40 - 0x3c];
    const char* getFlag = nullptr;  // 0x40: the flag that, once set, keeps the item from being made
    s32 noEntry = 0;                // 0x48
    s32 entryKind = 0;              // 0x4c
    s32 vanishState = 0;            // 0x50
    s32 dropKind = 0;               // 0x54: 1 from item::EntryDrop and EntryDropDiscard
    u8 pad_58[0x59 - 0x58] = {};
    bool noTypeSetup = false;       // 0x59
    u8 pad_5a = 0;
    bool noHitBox = false;          // 0x5b: sets ITEM_STATUS_NO_HIT_BOX
    u8 pad_5c[0x60 - 0x5c];
    void* dispos = nullptr;         // 0x60
    f32 unk_68 = 0.0f;              // 0x68
    bool outSideControl = false;    // 0x6c
    bool gallery = false;           // 0x6d: set by item::EntryGallery
    u8 pad_6e[0x70 - 0x6e];
    s32 entryCount = 1;             // 0x70: 1 from the script entries
};
static_assert(offsetof(SetupParam, entryKind) == 0x4c, "SetupParam layout");
static_assert(offsetof(SetupParam, entryCount) == 0x70, "SetupParam layout");
// What the item manager keeps for each item type (RTTI wld::fld::item::Action, abstract; the
// derived ones are wld::fld::item::action::IconAction, KeyItemAction and PouchAction;
// 0x7100558f9c gives it by type). Its own slots are defined in wld/fld/item/action.cpp.
class Action {
public:
    virtual ~Action() {}  // 0x710055513c
    // Sets the item's collision sizes, weight and hit object up from its model data (0x7100557648).
    virtual void setupModel(Item* item);
    // Marks the item's status for the field items (0x7100557750).
    virtual void setupStatus(Item* item);
    virtual void onSetup(Item* item);  // slot 4 (0x7100557760): empty
    virtual void onUpdate(Item* item);  // slot 5 (0x7100557764): empty
    // Whether the item can be taken now (slot 6; a pouch item needs room in its list).
    virtual bool isGettable(const ItemData* data, s32* unused) = 0;
    // Gives the item to Mario (slot 7): whether it was got.
    virtual bool canGet(const ItemData* data, Item* item) = 0;
    virtual bool onGet(Item* item);  // slot 8 (0x7100557768): false
    // Whether Mario already holds the item (slot 9; 0x7100557770: false).
    virtual bool isHeld(const ItemData* data);
    // The get sound of the item (slot 10; 0x7100557778: none).
    virtual void playGetSE(const ItemData* data, bool got, s32 arg2, s32 arg3);
    virtual bool hasGetEvent(const ItemData* data);  // slot 11 (0x710055777c): false
    // Changes the item to the state it enters the field in (slot 12).
    virtual void onEntry(Item* item) = 0;
    // Changes the item to the state it is got in once Mario touches it (slot 13).
    virtual void startGet(Item* item) = 0;
    // The get event is over and the item was not got (slot 14).
    virtual void onGetFailed(Item* item) = 0;
};
// FIXME: the name the item code used before the class name was known.
typedef Action ItemType;

// The ids the ItemStateManager constructor stores each state at.
enum ItemStateId {
    ITEM_STATE_ENTRY_WAIT = 0,
    ITEM_STATE_WAIT_ORDER = 1,
    ITEM_STATE_ENTRY = 2,
    ITEM_STATE_BOUND = 3,
    ITEM_STATE_ESCAPE_BOUND = 4,
    ITEM_STATE_FALL = 5,
    ITEM_STATE_RISE = 6,
    ITEM_STATE_WATER_FALL = 7,
    ITEM_STATE_WAIT = 8,
    ITEM_STATE_REACTION = 9,
    ITEM_STATE_AROUND_REACTION = 10,
    ITEM_STATE_GET_ACTION = 11,
    ITEM_STATE_GET_QUICK = 12,
    ITEM_STATE_NO_TOUCH_GET_QUICK = 13,
    ITEM_STATE_PAUSE = 14,
    ITEM_STATE_ZOMBIE = 15,
    ITEM_STATE_OUT_SIDE_CONTROL = 16,
    ITEM_STATE_NUM = 17,
};
// A field item's state machine (RTTI wld::fld::item::ItemStateManager).
class ItemStateManager : public base::StateManager<Item, ItemStateId> {
public:
    explicit ItemStateManager(Item* item);  // 0x710055a6c8
    ~ItemStateManager() override;

    Item* m_Item;  // 0x40
};
static_assert(sizeof(ItemStateManager) == 0x48, "ItemStateManager layout");
static_assert(offsetof(ItemStateManager, m_Item) == 0x40, "ItemStateManager layout");

// The bit of Item::m_ItemFlags that Display sets and Undisplay clears.
const u32 ITEM_FLAG_DISPLAY = 0x40;
// Bits of Item::m_ItemFlags that getItem tests: its type decides whether it can be got, it
// plays the get sound, the get effect; and the bit it sets once got.
const u32 ITEM_FLAG_CHECK_GET = 0x8;
const u32 ITEM_FLAG_GET_SE = 0x10;
const u32 ITEM_FLAG_GET_EFFECT = 0x20;
const u32 ITEM_FLAG_GOT = 0x200;
// Bits of Item::m_ItemFlags the states test: the item does not wait for its no-get frames (a
// pouch item that was not got), it lies on the ground (Wait::enter), and Mario takes it by
// touch in any of his states.
const u32 ITEM_FLAG_NO_GET_WAIT = 0x100;
const u32 ITEM_FLAG_ON_GROUND = 0x4000;
const u32 ITEM_FLAG_ANY_PLAYER_STATE = 0x40000;

class Item : public wld::item::ItemBase {
public:
    // The vanishing of a dropped item: a frame count to the start of the blinking, the blinking
    // and the change to the Zombie state once it is over.
    struct Vanish;

    // A frame counter and the frame it runs to.
    struct Timer {
        s32 elapsed;
        s32 limit;
    };
    // The frame the item starts to blink at and the interval of its blinks.
    struct BlinkSpan {
        s32 start;
        s32 interval;
    };

    // Its node has wld::item::ItemBase's between it and Chr's.
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Item, wld::item::ItemBase>(); }

    explicit Item(Manager* manager);  // 0x7100457428
    ~Item() override;                 // 0x71004575c8
    void updateVisibility() override;  // 0x71004577a8
    void updateBefore() override;      // 0x71004578f4
    void updateMove() override;        // 0x7100457904
    void updateHit() override;         // 0x7100457988
    void* getDefaultParam() override;  // 0x710045a770: the type node (GetStaticType)
    void onUpdateBegin() override;     // 0x7100457a50: empty
    const char* getId() override;      // 0x7100457a54: the data's id
    void show() override;              // 0x7100457a60
    void hide() override;              // 0x7100457aa4

    // Sets the item up from what the manager entered (0x7100457b44).
    void setup(const SetupParam* param);
    // Changes the item's state (0x7100457ac0; the Wait state calls it).
    void changeState(ItemStateId id);
    // Runs the get event `name` of the map's script (0x7100458d84).
    void runGetEvent(const char* name, bool async);
    // Gets the item: its type's get, the flag, the effect and sound, and its get event and
    // function (0x71004595c8); whether it was got.
    bool getItem(bool useEffect, bool useSe);
    // The EscapeBound state's move: the jump and the step along the direction (0x710045a05c).
    void moveEscapeBound();
    // Sets the jump "coin_one" ("coin_one_moon" on the moon map) of a bound or a fall, and slows
    // the item (0x710045a234).
    void setBoundJump();
    // Sets the jump "super_star_entry" and turns the item from Mario (0x710045a328).
    void setEscapeJump();
    // Points the item's direction away from Mario (0x710045a4f0).
    void setDirAwayFromPlayer();

    bool getItemManual();  // 0x7100459c70
    // Plays the effect and sound of getting the item (0x7100459ac8).
    void playGetEffect(bool useEffect, bool useSe);
    // Runs the get function of the map object the item came from (0x71004591d0).
    void runGetFuncForMobj();
    // Moves the item one frame along its direction at its speed (0x7100459e3c; the update of the
    // Bound, Fall and WaterFall states).
    void moveForward();
    // Sets the jump of a coin coming out (jump data "coin_entry", or "coin_entry_moon" on the moon
    // map "moo"; 0x7100459d48, Entry::enter).
    void setEntryJump();

    std::unique_ptr<ItemStateManager> m_StateManager;  // 0xf20
    const ItemData* m_Data;            // 0xf28
    void* m_Dispos;         // 0xf30: the map's placement of the item, null for a dropped one
    void* m_Mobj;           // 0xf38: the map object the item came from (runGetFuncForMobj)
    // Grouped from the flags to 0xf54: the constructor clears 0xf44 and 0xf4c as two 8-byte
    // words, each addressed from the object, which a flat member list gives as one paired store.
    struct {
        u32 m_ItemFlags;        // 0xf40 (item::SetItemFlgs, ITEM_FLG_*)
        bool m_EntryStarted;    // 0xf44: set by Entry::enter
        bool m_UnkF45;          // 0xf45: cleared by the constructor; no other use traced
        // The item took the ITEMGET system flag out of the ignored ones; it puts it back once its
        // get event is over.
        bool m_ItemGetFlagTaken;  // 0xf46
        // Set by Entry::enter: the Entry state does not move the item while it is set.
        bool m_EntryStopped;  // 0xf47
        s32 m_UnkF48;           // 0xf48: cleared by the constructor; no other use traced
        // The frames the EntryWait state waits before the item enters.
        s32 m_EntryWaitFrames;  // 0xf4c
        f32 m_UnkF50;           // 0xf50
    };
    u8 pad_f54[0xf60 - 0xf54];
    math::Vec3 m_EntryVector;  // 0xf60: zero after construction
    f32 m_EntrySpeed;          // 0xf70: remaining speed of entry horizontal push
    // The height the item started its fall or bound at (Fall::enter, Bound::enter); it is removed
    // once it falls 10000 below it.
    f32 m_FallStartY;  // 0xf74
    // The gravity scale of its jumps (1 after construction; setEntryJump passes it on).
    f32 m_JumpGravity;  // 0xf78
    u8 pad_f7c[0xf80 - 0xf7c];
    // The item's type (from its data's kind) and the manager's handler of the type.
    s32 m_Type;                 // 0xf80
    ItemType* m_TypeHandler;    // 0xf88
    s32 m_EntryKind;            // 0xf90: SetupParam::entryKind (3 for a ...)
    s32 m_VanishState;      // 0xf94 (item::DisableVanish)
    struct Vanish {
        // Runs a frame of the vanishing of `item` (0x710045a62c).
        void update(Item* item);

        bool active = false;       // 0x00
        Timer timer = {};       // 0x04: frames to the start of the blinking
        BlinkSpan blink = {};   // 0x0c: how long it blinks, and the period of a blink
        Timer blinkTimer = {};  // 0x14: the frame in the period, and the frame it shows at
        s32 hideFrame = 0;     // 0x1c: the frame in the period it hides at
    } m_Vanish;
    s32 m_GetEventType;     // 0xfb8: 1 once item::SetItemGetEvent names an event
    bool m_GetItem;         // 0xfbc (item::IsGetItem)
    bool m_UnkFbd;          // 0xfbd: cleared by the constructor; no other use traced
    // Set while the item is not displayed (updateMove; the O_BOOK items keep it clear).
    bool m_Undisplayed;     // 0xfbe
    u8 pad_fbf[0xfc0 - 0xfbf];
    s32 m_NoGetCounter;     // 0xfc0: frames the item cannot be got for (item::SetNoGetCounter)
    f32 m_VanishFrames;     // 0xfc4 (item::SetVanishMsec)
    std::string m_GetFlag;  // 0xfc8: the flag item::SetItemGetFlag sets
    std::string m_GetEventName;    // 0xfe0 (item::SetItemGetEvent, GetItemGetEvent)
    std::string m_GetFunc;         // 0xff8 (item::SetItemGetFunc)
    std::string m_BoundSE;         // 0x1010 (item::SetBoundSE)
    as::ContextHandle m_GetEvent;  // 0x1028: the script run when the item is got
    as::ContextHandle m_GetFuncForMobjEvent;  // 0x1040: the script run for m_Mobj
    eft::Handle m_StayEffect;      // 0x1058 (item::SetStayEffect)
    std::string m_GettableEffect;  // 0x1070 (item::SetGettableEffect)
    bool m_FirstInvisible;         // 0x1088 (item::IsFirstInvisible)
    bool m_CheckWaitFall;   // 0x1089 (item::SetCheckWaitFall)
};
static_assert(sizeof(Item) == 0x1090, "Item layout");
static_assert(offsetof(Item, m_StateManager) == 0xf20, "Item layout");
static_assert(offsetof(Item, m_EntrySpeed) == 0xf70, "Item layout");
static_assert(offsetof(Item, m_VanishState) == 0xf94, "Item layout");
static_assert(offsetof(Item, m_GetFunc) == 0xff8, "Item layout");
static_assert(offsetof(Item, m_CheckWaitFall) == 0x1089, "Item layout");
static_assert(sizeof(Item::Vanish) == 0x20, "Item::Vanish layout");
static_assert(offsetof(Item::Vanish, hideFrame) == 0x1c, "Item::Vanish layout");

}  // namespace item
}  // namespace fld

namespace chr {
// Out of line (0x7100510550): three levels of the type tree are not inlined.
template <>
fld::item::Item* DynamicCast<fld::item::Item>(Chr* chr);
}  // namespace chr

namespace fld {
namespace item {

// The script type item::Handle: wld/fld/handles.h. Its constructors:
inline ItemHandle::ItemHandle(Item* item) : Handle<Item>(item) {}
inline ItemHandle::ItemHandle(Item* item, typename util::Handle<Item>::DeferredTag tag)
    : Handle<Item>(item, tag) {}
#ifdef TTYD_ITEM_HANDLE_COPY_DEFERRED
// FAKE: a unit that defines this copies with the out-of-line setLink (inlined only at link time), so
// the copy keeps util::Handle<Item>'s vtable store before ItemHandle's, as main does in badgeshop's
// name_disp_all lambda __clone (0x710067a060). Not the default: the script native GetItemHandle
// loses its owner's base vtable store when every unit copies this way.
inline ItemHandle::ItemHandle(const ItemHandle& h)
    : Handle<Item>(h.get(), typename util::Handle<Item>::DeferredTag()) {}
#else
inline ItemHandle::ItemHandle(const ItemHandle& h) : Handle<Item>(h.get()) {}
#endif
inline ItemHandle::ItemHandle(const chr::ChrHandle& h) : Handle<Item>(chr::DynamicCast<Item>(h.get())) {}

// The item called `name` (0x71003f8180).
ItemHandle GetHandle(const char* name, ItemHandle owner);
// The item called `name`, or null (0x71003f8340; GetHandle inlines it).
Item* Find(const char* name);
// Writes the time left before `item` vanishes ("sss:cc", or "---:--" once it is up) to `out` and
// returns whether the item is vanishing (defined in item.cpp, inlined into Manager::drawDebugName).
bool GetVanishTime(const Item* item, std::string& out);

}  // namespace item
}  // namespace fld
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::item::Item, wld::item::ItemBase>();
