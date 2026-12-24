#pragma once

// An item on the field (RTTI wld::fld::item::Item, derived from wld::item::ItemBase, a
// character).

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

/**
 * The zero vector the item set-ups start their position from (one static that several files share).
 */
// Kept (possibly original): hidden visibility, here and below: the game reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) inline const math::Vec3& SetupZeroPos() {
    static const math::Vec3 s_Zero = nn::util::Vector3f::ConstantZero;
    return s_Zero;
}

// SetupParam::fromType (the script constants item::FromType_*): where an item comes from.
const s32 FROM_TYPE_DEFAULT = 0;  // jumps out
const s32 FROM_TYPE_STAY = 1;     // lies in its place
const s32 FROM_TYPE_ENEMY = 3;    // an enemy or the audience threw it

// SetupParam::vanishType (item::VanishType_*): whether an item vanishes after a time.
const s32 VANISH_TYPE_NONE = 0;
const s32 VANISH_TYPE_TIME = 1;

// SetupParam::entryType (item::EntryType_*). Nothing reads it.
const s32 ENTRY_TYPE_NORMAL = 0;
const s32 ENTRY_TYPE_DROP = 1;

// Item::m_GetEventType: what happens as Mario touches the item (Action::startGet).
const s32 GET_EVENT_NONE = 0;   // got at once
const s32 GET_EVENT_RUN = 1;    // got with the Reaction state and its get event
const s32 GET_EVENT_SHOP = 2;   // nothing: it lies in a shop

/** What the item manager's entry sets an item up from (Item::setup). */
struct SetupParam {
    u8 pad_0[0x8 - 0x0] = {};
    void* mobj = nullptr;           // 0x8: the map object the item comes from, or null
    const char* name = nullptr;     // 0x10: the name scripts find the item by (item::Entry)
    const char* itemId = nullptr;   // 0x18: the item's name (IC_COIN when it has no data)
    math::Vec3 pos = SetupZeroPos();  // 0x20
    f32 dir = 0.0f;                 // 0x30
    f32 moveSpeed = 0.0f;           // 0x34
    f32 speed = 1.0f;               // 0x38: the scale of the gravity of its jumps; 1 from the script entries
    u8 pad_3c[0x40 - 0x3c];
    const char* getFlag = nullptr;  // 0x40: the flag that, once set, keeps the item from being made
    s32 noEntry = 0;                // 0x48
    s32 fromType = FROM_TYPE_DEFAULT;     // 0x4c
    s32 vanishType = VANISH_TYPE_NONE;    // 0x50
    s32 entryType = ENTRY_TYPE_NORMAL;    // 0x54
    u8 pad_58[0x59 - 0x58] = {};
    bool noTypeSetup = false;       // 0x59
    u8 pad_5a = 0;
    bool noRelateEffect = false;    // 0x5b: sets ITEM_FLG_NO_RELATE_EFFECT
    u8 pad_5c[0x60 - 0x5c];
    void* dispos = nullptr;         // 0x60
    f32 reserved_68 = 0.0f;         // 0x68: setup copies it to the item; nothing reads it there
    bool outSideControl = false;    // 0x6c
    bool gallery = false;           // 0x6d: set by item::EntryGallery
    u8 pad_6e[0x70 - 0x6e];
    s32 entryCount = 1;             // 0x70: 1 from the script entries
};
static_assert(offsetof(SetupParam, fromType) == 0x4c, "SetupParam layout");
static_assert(offsetof(SetupParam, entryCount) == 0x70, "SetupParam layout");
/**
 * What the item manager keeps for each item type (RTTI wld::fld::item::Action, abstract; the
 * derived ones are wld::fld::item::action::IconAction, KeyItemAction and PouchAction). Its own slots are defined in wld/fld/item/action.cpp.
 */
class Action {
public:
    virtual ~Action() {}
    /** Sets the item's collision sizes, weight and hit object up from its model data. */
    virtual void setupModel(Item* item);
    /** Marks the item's status for the field items. */
    virtual void setupStatus(Item* item);
    /** The item was set up, and is updated; both empty. */
    virtual void onSetup(Item* item);
    virtual void onUpdate(Item* item);
    /** Whether the item can be taken now (a pouch item needs room in its list). */
    virtual bool isGettable(const ItemData* data, s32* unused) = 0;
    /** Gives the item to Mario: whether it was got. */
    virtual bool canGet(const ItemData* data, Item* item) = 0;
    /** Called as the item is taken, before canGet; it does nothing and returns false in every type. */
    virtual bool onGet(Item* item);
    /** Whether Mario already holds the item (the base: false). */
    virtual bool isHeld(const ItemData* data);
    /** The get sound of the item (the base: none). */
    virtual void playGetSE(const ItemData* data, bool got, s32, s32);
    /** False, in every type. Guess: whether the type runs a get event of its own. */
    virtual bool hasGetEvent(const ItemData* data);
    /** Changes the item to the state it enters the field in. */
    virtual void onEntry(Item* item) = 0;
    /** Changes the item to the state it is got in once Mario touches it. */
    virtual void startGet(Item* item) = 0;
    /** The get event is over and the item was not got. */
    virtual void onGetFailed(Item* item) = 0;
};
// The name the item code uses for it.
typedef Action ItemType;

/** The ids the ItemStateManager constructor stores each state at. */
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
/** A field item's state machine (RTTI wld::fld::item::ItemStateManager). */
class ItemStateManager : public base::StateManager<Item, ItemStateId> {
public:
    explicit ItemStateManager(Item* item);
    ~ItemStateManager() override;

    Item* m_Item;  // 0x40
};
static_assert(sizeof(ItemStateManager) == 0x48, "ItemStateManager layout");
static_assert(offsetof(ItemStateManager, m_Item) == 0x40, "ItemStateManager layout");

// Bits of Item::m_ItemFlags, with the script's names (item::ITEM_FLG_*, src/script/item.cpp).
const u32 ITEM_FLG_WALL_CHECK = 1 << 0;
const u32 ITEM_FLG_FIX_DROP_POS = 1 << 1;
const u32 ITEM_FLG_FALL_RANDOM = 1 << 2;
const u32 ITEM_FLG_ADD_POUCH = 1 << 3;             // getItem: the item's type decides whether it can be got
const u32 ITEM_FLG_DISP_UI = 1 << 4;               // getItem plays the get sound
const u32 ITEM_FLG_EFFECT = 1 << 5;                // getItem shows the get effect
const u32 ITEM_FLG_NO_GET = 1 << 6;                // on display only (Display, Undisplay)
const u32 ITEM_FLG_SET_HIRAHIRA = 1 << 7;
const u32 ITEM_FLG_NO_GET_COUNTER_ZERO = 1 << 8;   // no wait for the no-get frames
const u32 ITEM_FLG_GET_SEQUENCE = 1 << 9;          // set once the item is got
const u32 ITEM_FLG_SEAL_NO_BACK = 1 << 10;
const u32 ITEM_FLG_NO_SYSTEM_FLAG = 1 << 11;       // the get leaves the item-get system flag alone
const u32 ITEM_FLG_EFF_HIDE = 1 << 12;
const u32 ITEM_FLG_NO_RELATE_EFFECT = 1 << 13;
const u32 ITEM_FLG_DYNAMIC = 1 << 14;              // set as the item comes to lie on the ground (Wait::enter)
const u32 ITEM_FLG_EFFECT_POST_UPDATE = 1 << 15;
const u32 ITEM_FLG_NO_AUTO_COLLECT = 1 << 17;
const u32 ITEM_FLG_FORCE_TOUCH_GET = 1 << 18;      // Mario takes it by touch in any of his states

/** An item in the field. */
class Item : public wld::item::ItemBase {
public:
    // The vanishing of a dropped item: a frame count to the start of the blinking, the blinking
    // and the change to the Zombie state once it is over.
    struct Vanish;

    /** A frame counter and the frame it runs to. */
    struct Timer {
        s32 elapsed;
        s32 limit;
    };
    /** The frame the item starts to blink at and the interval of its blinks. */
    struct BlinkSpan {
        s32 start;
        s32 interval;
    };

    /** Its node has wld::item::ItemBase's between it and Chr's. */
    static const chr::ChrType* GetStaticType() { return chr::StaticChrType<Item, wld::item::ItemBase>(); }

    explicit Item(Manager* manager);
    ~Item() override;
    void update() override;
    void updateBefore() override;
    void updateMove() override;
    void updateHit() override;
    void* getChrType() override;  // The type node (GetStaticType)
    void onUpdateBegin() override;     // empty
    const char* getId() override;      // The data's id
    void show() override;
    void hide() override;

    /** Sets the item up from what the manager entered. */
    void setup(const SetupParam* param);
    /** Changes the item's state (the Wait state calls it). */
    void changeState(ItemStateId id);
    /**
     * Runs the get event `name` of the map's script and goes to the GetAction state. With `async`, the item get
     * holds the field meanwhile (SYSTEM_FLAG_ITEMGET), unless the item has ITEM_FLG_NO_SYSTEM_FLAG.
     */
    void runGetEvent(const char* name, bool async);
    /**
     * Gets the item: its type's get, the flag, the effect and sound, and its get event and function; whether
     * it was got.
     */
    bool getItem(bool useEffect, bool useSe);
    /** The EscapeBound state's move: the jump and the step along the direction. */
    void moveEscapeBound();
    /** Sets the jump "coin_one" ("coin_one_moon" on the moon map) of a bound or a fall, and slows the item. */
    void setBoundJump();
    /** Sets the jump "super_star_entry" and turns the item from Mario. */
    void setEscapeJump();
    /** Meant to turn the item's direction away from Mario; it does so along x only. */
    void setDirAwayFromPlayer();

    /** Gets the item for a script: its type's get and the flag, without the effect, the sound and the events. */
    bool getItemManual();
    /** Plays the effect and sound of getting the item. */
    void playGetEffect(bool useEffect, bool useSe);
    /** Runs the get function of the map object the item came from. */
    void runGetFuncForMobj();
    /**
     * Moves the item one frame along its direction at its speed (the update of the Bound, Fall and WaterFall
     * states).
     */
    void moveForward();
    /**
     * Sets the jump of a coin coming out (jump data "coin_entry", or "coin_entry_moon" on the moon map "moo";
     * Entry::enter).
     */
    void setEntryJump();

    std::unique_ptr<ItemStateManager> m_StateManager;  // 0xf20
    const ItemData* m_Data;            // 0xf28
    void* m_Dispos;         // 0xf30: the map's placement of the item, null for a dropped one
    void* m_Mobj;           // 0xf38: the map object the item came from (runGetFuncForMobj)
    /**
     * A structure of their own, because the constructor clears them in another way than single members.
     */
    struct {
        u32 m_ItemFlags;        // 0xf40 (item::SetItemFlgs, ITEM_FLG_*)
        bool m_EntryStarted;    // 0xf44: set by Entry::enter
        bool reserved_f45;      // 0xf45
        // The item took the ITEMGET system flag out of the ignored ones; it puts it back once its
        // get event is over.
        bool m_ItemGetFlagTaken;  // 0xf46
        // Set by Entry::enter: the Entry state does not move the item while it is set.
        bool m_EntryStopped;  // 0xf47
        s32 reserved_f48;       // 0xf48
        // The frames the EntryWait state waits before the item enters.
        s32 m_EntryWaitFrames;  // 0xf4c
        f32 reserved_f50;       // 0xf50: SetupParam::reserved_68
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
    // The item's type (ITEM_TYPE_*, from its data's kind) and the manager's handler of the type.
    s32 m_Type;                 // 0xf80
    ItemType* m_TypeHandler;    // 0xf88
    s32 m_FromType;            // 0xf90: FROM_TYPE_*
    s32 m_VanishType;       // 0xf94 (VANISH_TYPE_*; item::DisableVanish)
    /** The time until the item blinks and vanishes. */
    struct Vanish {
        /** Runs a frame of the vanishing of `item`. */
        void update(Item* item);

        bool active = false;       // 0x00
        Timer timer = {};       // 0x04: frames to the start of the blinking
        BlinkSpan blink = {};   // 0x0c: how long it blinks, and the period of a blink
        Timer blinkTimer = {};  // 0x14: the frame in the period, and the frame it shows at
        s32 hideFrame = 0;     // 0x1c: the frame in the period it hides at
    } m_Vanish;
    s32 m_GetEventType;     // 0xfb8 (GET_EVENT_*)
    bool m_GetItem;         // 0xfbc (item::IsGetItem)
    bool reserved_fbd;      // 0xfbd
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
static_assert(offsetof(Item, m_VanishType) == 0xf94, "Item layout");
static_assert(offsetof(Item, m_GetFunc) == 0xff8, "Item layout");
static_assert(offsetof(Item, m_CheckWaitFall) == 0x1089, "Item layout");
static_assert(sizeof(Item::Vanish) == 0x20, "Item::Vanish layout");
static_assert(offsetof(Item::Vanish, hideFrame) == 0x1c, "Item::Vanish layout");

}  // namespace item
}  // namespace fld

namespace chr {
template <>
fld::item::Item* DynamicCast<fld::item::Item>(Chr* chr);
}  // namespace chr

namespace fld {
namespace item {

/** The script type item::Handle: wld/fld/handles.h. Its constructors: */
inline ItemHandle::ItemHandle(Item* item) : Handle<Item>(item) {}
inline ItemHandle::ItemHandle(Item* item, typename util::Handle<Item>::DeferredTag tag)
    : Handle<Item>(item, tag) {}
#ifdef TTYD_ITEM_HANDLE_COPY_DEFERRED
// FAKE: a file that defines this copies a handle through setLink as a function of its own, as the badge shop's name
// display does. Not the default: the script native GetItemHandle copies the other way.
inline ItemHandle::ItemHandle(const ItemHandle& h)
    : Handle<Item>(h.get(), typename util::Handle<Item>::DeferredTag()) {}
#else
inline ItemHandle::ItemHandle(const ItemHandle& h) : Handle<Item>(h.get()) {}
#endif
inline ItemHandle::ItemHandle(const chr::ChrHandle& h) : Handle<Item>(chr::DynamicCast<Item>(h.get())) {}

/** The item called `name`. */
ItemHandle GetHandle(const char* name, ItemHandle owner);
/** The item called `name`, or null. */
Item* Find(const char* name);
/**
 * Writes the time left before `item` vanishes ("sss:cc", or "---:--" once it is up) to `out` and returns
 * whether the item is vanishing.
 */
bool GetVanishTime(const Item* item, std::string& out);

}  // namespace item
}  // namespace fld
}  // namespace wld

// Kept (possibly original): the node is instantiated in one file only (see wld::chr::StaticChrType).
extern template const wld::chr::ChrType* wld::chr::StaticChrType<wld::fld::item::Item, wld::item::ItemBase>();
