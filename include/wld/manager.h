#pragma once

// wld::Manager, the world: the field, the battle and the graphics objects of a game (RTTI names the
// class through the start-up's std::bind of its member functions; 0x398 bytes, 0x710251c820 holds
// it too). Only the members the decompiled code reads are mapped.

#include "collision/fast_alloc.h"
#include "types.h"
#include "wld/res/res.h"

namespace collision {
namespace hit {
class ShapeObjManager;
}
}

namespace wld {

class GfxObj;
namespace base {
class Node;
}
namespace fld {
class Manager;
}
namespace res {
class Manager;
}

class Manager {
public:
    // Shuts the world down if it is running (0x71002f1560).
    virtual ~Manager();

    // Starts a game: initializes the render objects, creates the field and loads the common
    // resources (0x71002f24f0, not decompiled yet).
    void startGame();

    GfxObj* m_GfxObj;                                  // 0x08: the world's render objects
    res::Manager* m_ResManager;                          // 0x10
    fld::Manager* m_FldManager;                          // 0x18: finalized by the destructor
    u8 pad_20[0x30 - 0x20];
    // The field it creates (0x71002f179c; wld::fld::g_Manager holds it too). The road-curve
    // natives read it here; whether it is always the same object as m_FldManager is unproven.
    fld::Manager* m_Field;                               // 0x30
    collision::hit::ShapeObjManager* m_ShapeObjManager;  // 0x38
    u8 pad_40[0xe8 - 0x40];
    // The data modules the world loads at start-up (0x71002f1ac4), each by a resource handle.
    res::ResHandle m_ItemData;  // 0xe8: contents:/data/character/data_character_item.elf
    u8 pad_108[0x1a8 - 0x108];
    res::ResHandle m_FldData;   // 0x1a8: the module exporting "wld::fld::data::s_data" (the item lots)
    u8 pad_1c8[0x1e8 - 0x1c8];
    res::ResHandle m_UiData;    // 0x1e8: contents:/data/data_ui.elf
    u8 pad_208[0x228 - 0x208];
    res::ResHandle m_PlayerData;  // 0x228: the module exporting "wld::fld::player::s_playerData"
    res::ResHandle m_ChrData;   // 0x248: the module exporting "wld::chr::s_jumpData"
    u8 pad_268[0x2e8 - 0x268];
    res::ResHandle m_FieldData;  // 0x2e8: the module exporting "wld::fld::data::s_data"
    u8 pad_308[0x348 - 0x308];
    res::ResHandle m_HouseDoorData;  // 0x348: the house door table (housedoor::HouseDoorData)
    util::FastAllocLite<base::Node, 0> m_NodeAlloc;  // 0x368
    bool m_Initialized;                              // 0x390: the managers above exist
    // A game is under way: its field exists (D_GamePlay's destructor ends it).
    bool m_InGame;                                   // 0x391
    u8 pad_392[0x398 - 0x392];
};
static_assert(sizeof(Manager) == 0x398, "wld::Manager layout");

// The world's render objects (0x71025250c0) and the field (0x7102546900), as the initialisation
// (0x71002f179c) makes them.
// FAKE: hidden until wld::Manager's initialisation (0x71002f179c) defines it; data/lto_symbols.txt
// gives it a stand-in, so the destructor reaches it directly as in main.
extern __attribute__((visibility("hidden"))) GfxObj* g_GfxObj;
namespace fld {
// FAKE: hidden until wld::Manager's initialisation (0x71002f179c) defines it; data/lto_symbols.txt
// gives it a stand-in, so the destructor reaches it directly as in main.
extern __attribute__((visibility("hidden"))) Manager* g_Instance;
}

}  // namespace wld

// The world, created at start-up (0x7102525038; the start-up names its process "g_Wld->main").
extern wld::Manager* g_Wld;
