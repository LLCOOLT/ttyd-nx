#pragma once

// The field (RTTI wld::fld::Manager): a 0x238-byte object that wld::Manager creates
// (0x71002f179c). Only the members the natives use are mapped.

#include "types.h"
#include "wld/res/res.h"

namespace fs {
class ElfFile;
}  // namespace fs

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam

namespace fld {

// The field's sub-managers (RTTI names; their classes are not written yet unless included).
namespace player { class Manager; }
namespace npc { class Manager; }
namespace party { class Manager; }
namespace mobj { class Manager; }
namespace item { class Manager; }
namespace gmap { class Manager; }
namespace maplink { class Manager; }
namespace cases { class Manager; }
namespace col { class Manager; }
namespace sentai { namespace puni { class Manager; } }
class SystemEvent;
class StateManager;

class Manager {
public:
    virtual ~Manager();

    // Whether a battle is running or about to start (0x71003f1ca4; the test of the script's
    // btl::IsBattleNow and of the effect emitters' choice of timer).
    bool isBattle() const;
    // Releases what the field holds before wld::Manager deletes it (0x71003e27e4).
    void finalize();
    // Lets go of the loaded map: the camera's road, the collision and every event case
    // (0x71003efc84).
    void unloadMap();
    // Enters the map `mapId` by the link `linkId` (null: the map's default) when a game starts
    // (0x71003e3d3c, not decompiled yet).
    void enterMap(const char* mapId, const char* linkId);
    // Leaves the map and the field's script group when a game ends (0x71003e6b78, not
    // decompiled yet).
    void exitMap();
    // The data module `name` the loaded map holds (0x7100a2a884, not decompiled yet).
    fs::ElfFile* getElf(const char* name);
    // Keeps the files of the map `name` in the field's cache (0x71003ef308, not decompiled yet).
    void cacheLoad(const char* name);

    u8 pad_8[0x9 - 0x8];
    // A request to leave the field (provisional name): D_GamePlay ends the game on it as on the
    // game over and the returns below.
    bool m_ExitRequest;  // 0x9
    // Set while a map is entered (enterMap sets it, exitMap tests and clears it).
    bool m_InMap;  // 0xa
    // Set by the game over states once their script has ended.
    bool m_GameOverEnd;  // 0xb
    u8 pad_c[0x10 - 0xc];
    // The field's own state machine.
    StateManager* m_StateManager;  // 0x10
    player::Manager* m_PlayerManager;
    npc::Manager* m_NpcManager;
    party::Manager* m_PartyManager;
    mobj::Manager* m_MobjManager;
    item::Manager* m_ItemManager;
    gmap::Manager* m_GmapManager;
    col::Manager* m_ColManager;
    cases::Manager* m_CasesManager;
    maplink::Manager* m_MaplinkManager;
    sentai::puni::Manager* m_PuniManager;
    // The script functions the field itself runs.
    SystemEvent* m_SystemEvent;  // 0x68
    u8 pad_70[0x79 - 0x70];
    // A battle is running (isBattle).
    bool m_InBattle;  // 0x79
    // Requests read by the field's update.
    bool m_ReturnTitle;
    bool m_ReturnStaffCredit;
    u8 pad_7c[0xe8 - 0x7c];
    // The data modules that hold the link table of the loaded map and the links every map has
    // (the table's map "cmn").
    res::ResElf* m_MapElf;     // 0xe8
    res::ResElf* m_CommonElf;  // 0xf0
    u8 pad_f8[0x188 - 0xf8];
    // The script module the characters' common functions are looked up in last.
    res::ResHandle m_ScriptRes;  // 0x188
    u8 pad_1a8[0x1c0 - 0x1a8];
    // The map is shown without its events: the map link's enter does not start the map's
    // init state, and the field's update skips most of its work.
    bool m_ViewerMode;  // 0x1c0
    u8 pad_1c1[0x1ca - 0x1c1];
    // The script's skip of the previous scene (skip::SetPrevSkip, ClearPrevSkip, IsPrevSkip).
    bool m_PrevSkip;
    bool m_RequestGameOver;
    // A battle is being started (isBattle).
    bool m_BattleStarting;  // 0x1cc
    u8 pad_1cd[0x1f0 - 0x1cd];
    u64 m_GameOverFrame;
    u8 pad_1f8[0x200 - 0x1f8];
    // The letterbox bars of cut scenes (CinemaIn, CinemaOut; Quick skips the animation).
    bool m_CinemaIn;
    bool m_CinemaOut;
    bool m_CinemaQuick;
    bool m_CinemaIsOut;
    u8 pad_204;
    // The house fade (HouseIn, HouseOut).
    bool m_HouseIn;
    bool m_HouseOut;
    bool m_HouseQuick;
    bool m_HouseIsOut;
    u8 pad_209[0x20b - 0x209];
    // gmap::Exit, ExitEvent: the next map change does not start a cut scene by itself.
    bool m_DisableNoAutoCinema;  // 0x20b
    // gmap::DisablePushDeathGroupLog: the next map change keeps no log of the death groups.
    bool m_DisablePushDeathGroupLog;  // 0x20c
    u8 pad_20d[0x220 - 0x20d];
    // fs::DisableCpuBoost: the field leaves the CPU boost off.
    bool m_DisableCpuBoost;  // 0x220
    u8 pad_221[0x230 - 0x221];
    // The road of the field camera (the gmap RoadCurve* natives).
    cam::RoadData* m_RoadData;  // 0x230
};

// The field (0x7102525098; 0x7102546900 holds it too).
extern Manager* g_Manager;

// Ends the battle the field was in: the player's invincibility, the sounds and the events that
// follow a battle (0x7100550730).
void EndBattle();

}  // namespace fld
}  // namespace wld
