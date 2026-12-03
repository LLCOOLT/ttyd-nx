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
namespace cam {
class Manager;
}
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
    // The members cleared and the node pool made (0x71002f12fc).
    Manager();
    // Shuts the world down if it is running (0x71002f1560).
    virtual ~Manager();

    // Makes the render objects, the resources, the field and the collision manager, then loads
    // the data modules (0x71002f179c).
    void initialize();
    // Loads the data modules of contents:/data in resource category 9 and indexes their tables
    // (0x71002f1ac4).
    void loadData();
    // The world's frame ("g_Wld->main", 0x71002f2460) and its debug frame, empty in the release
    // build ("g_Wld->debugMain", 0x71002f24ec).
    void main();
    void debugMain();
    // startGame for the staff credits: the battle's resources instead of the field's common
    // data (0x71002f2624).
    void startStaffCredit();
    // The field camera both starts make.
    void startCamera();

    // Starts a game: initializes the render objects, creates the field and loads the common
    // resources (0x71002f24f0, not decompiled yet).
    void startGame();

    GfxObj* m_GfxObj;                                  // 0x08: the world's render objects
    res::Manager* m_ResManager;                          // 0x10
    fld::Manager* m_FldManager;                          // 0x18: finalized by the destructor
    u8 pad_20[0x28 - 0x20];
    void* m_Unk28;                                       // 0x28
    // The field camera startGame makes (the road-curve natives read its road); the game's end
    // deletes it.
    cam::Manager* m_CamManager;                          // 0x30
    collision::hit::ShapeObjManager* m_ShapeObjManager;  // 0x38
    // The data modules below are loaded (loadData).
    bool m_DataLoaded;  // 0x40
    u8 pad_41[0x48 - 0x41];
    // The data modules the world loads at start-up (0x71002f1ac4), each by a resource handle.
    res::ResHandle m_MapIdData;    // 0x48: contents:/data/map/MapId.elf
    res::ResHandle m_NpcData;      // 0x68: contents:/data/character/data_character_npc.elf
    res::ResHandle m_PartyData;    // 0x88: data_character_party.elf
    res::ResHandle m_MobjData;     // 0xa8: data_character_mobj.elf
    res::ResHandle m_AobjData;     // 0xc8: data_character_aobj.elf
    res::ResHandle m_ItemData;  // 0xe8: contents:/data/character/data_character_item.elf
    res::ResHandle m_ModelNpcData;     // 0x108: contents:/data/model/data_model_npc.elf
    res::ResHandle m_ModelPlayerData;  // 0x128: data_model_player.elf
    res::ResHandle m_ModelMobjData;    // 0x148: data_model_mobj.elf
    res::ResHandle m_ModelGobjData;    // 0x168: data_model_gobj.elf
    res::ResHandle m_ModelItemData;    // 0x188: data_model_item.elf
    res::ResHandle m_FldData;   // 0x1a8: the module exporting "wld::fld::data::s_data" (the item lots)
    res::ResHandle m_ModelBattleData;  // 0x1c8: data_model_battle.elf
    res::ResHandle m_UiData;    // 0x1e8: contents:/data/data_ui.elf
    res::ResHandle m_ActionBalloonData;  // 0x208: contents:/data/param/data_param_actionballoon.elf
    res::ResHandle m_PlayerData;  // 0x228: the module exporting "wld::fld::player::s_playerData"
    res::ResHandle m_ChrData;   // 0x248: the module exporting "wld::chr::s_jumpData"
    // Made by the constructor; nothing in loadData loads them.
    res::ResHandle m_UnusedData[2];  // 0x268
    res::ResHandle m_EventFlagData;  // 0x2a8: contents:/data/event/EventFlg.elf
    res::ResHandle m_PartyHintData;  // 0x2c8: contents:/data/param/data_param_partyhint.elf
    res::ResHandle m_FieldData;  // 0x2e8: the module exporting "wld::fld::data::s_data"
    res::ResHandle m_GobjData;      // 0x308: contents:/data/param/data_param_gobj.elf
    res::ResHandle m_GobjItemData;  // 0x328: contents:/data/param/data_param_gobj_item.elf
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
