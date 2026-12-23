#pragma once

// The field's item manager (RTTI wld::fld::item::Manager, a wld::chr::Manager).

#include <stddef.h>
#include <string>

#include "as/string.h"
#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/chr/manager.h"
#include "wld/fld/handles.h"

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam
namespace fld {
namespace item {

class Action;
class Item;
struct SetupParam;
// A map's placement of an item (the record Item::m_Dispos points at; the class name is not
// known). Only what isDisposGot reads is mapped.
// It is the record data::DisposItem maps for fld::Manager::loadModels (0x98 bytes).
struct DisposData {
    const char* map;   // 0x00: the map the item is placed on
    const char* name;  // 0x08
    const char* item;  // 0x10: the item's id
    f32 pos[3];        // 0x18
    f32 rotX;          // 0x24
    f32 dir;           // 0x28
    f32 rotZ;          // 0x2c
    bool firstInvisible;  // 0x30
    u8 pad_31[0x38 - 0x31];
    const char* getFlag;  // 0x38: the save flag of the item, or null
    const char* houseId;  // 0x40: the house the item is in (Chr::m_HouseId), or null
    u8 pad_48[0x50 - 0x48];
    f32 stencilLength;    // 0x50
    f32 stencilDarkness;  // 0x54
    bool noShadow;        // 0x58
    u8 pad_59[0x60 - 0x59];
    // The flag that keeps the item from being made (SetupParam::getFlag; fld::Manager::disposMap).
    const char* entryFlag;  // 0x60
    u8 pad_68[0x8c - 0x68];
    f32 distanceHideLength;  // 0x8c
    u8 pad_90[0x98 - 0x90];
};
static_assert(sizeof(DisposData) == 0x98 && offsetof(DisposData, entryFlag) == 0x60, "item DisposData layout");

// Uses the item `id` on Mario at once, with `item` as the script's owner: the recovery items
// run "player_recovery_item", the coins and the star pieces add to their counts (0x7100559360).
void UseItem(ItemHandle item, const std::string& id);

class Manager : public chr::Manager {
public:
    explicit Manager(cam::RoadData* road);
    ~Manager() override;  // 0x7100557830
    // An item whose use runs a script function instead of the default (item::SetUseEvent).
    struct UseEvent {
        as::string itemId;
        as::string funcName;
    };

    // Sets the use event of item `id` with no function (0x71005590a4; not decompiled yet).
    void setUseEvent(const as::string& id);
    // Makes an item from `param` and sets it up (0x7100558e7c).
    ItemHandle entry(const SetupParam* param);
    // The handler of items of type `type` (item::ItemType_*; 0x7100558f9c, the name is invented).
    Action* getAction(s32 type);
    // Unlinks the item `chr` and gives its slot back (slot 4; 0x7100558de8).
    void remove(chr::Chr* chr) override;
    // The debug text over the items (slot 5; 0x7100557ac8).
    void drawDebugName() override;
    // Clears both use events (0x71005585ec).
    void clearUseEvents();
    // Whether the map's placed item `dispos` was got: its own flag (GSWF_ or the course's LSWF_)
    // when it names one, else the flag of the map and the item's name (0x7100558b3c).
    bool isDisposGot(const DisposData* dispos);

    // The pool the items are made in (RTTI util::FastAllocLite<wld::fld::item::Item, 0>).
    util::FastAllocLite<Item, 0> m_ItemAlloc;  // 0x28

    s32 m_DropItemMax;           // 0x50 (item::SetItemMax)
    s32 m_DisposItemMax;         // 0x54
    bool m_VanishCount;          // 0x58 (item::SetVanishCountFlag)
    // Cleared by the constructor (main: strh 0x58, strb 0x5a, str w 0x5c); no reader found yet.
    bool m_Unk59;                // 0x59
    bool m_Unk5a;                // 0x5a
    u8 pad_5b;
    u32 m_Unk5c;                 // 0x5c
    bool m_DropDisabled;         // 0x60 (item::DisableDropItem)
    bool m_CommonEventDisabled;  // 0x61 (item::DisableCommonEvent)
    u8 pad_62[0x68 - 0x62];
    UseEvent m_UseEvents[2];     // 0x68
};
static_assert(sizeof(Manager) == 0xc8, "Manager layout");
static_assert(offsetof(Manager, m_ItemAlloc) == 0x28, "Manager layout");
static_assert(offsetof(Manager, m_UseEvents) == 0x68, "Manager layout");

// The item manager, while a field is loaded (0x7102579ac8).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) Manager* g_Manager;

}  // namespace item
}  // namespace fld
}  // namespace wld
