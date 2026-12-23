#pragma once

// The field (RTTI wld::fld::Manager): a 0x238-byte object that wld::Manager creates
// (0x71002f179c). Only the members the natives use are mapped.

#include <stddef.h>
#include <memory>
#include <string>
#include <unordered_map>
#include <vector>

#include "types.h"
#include "wld/fld/state_exit_field.h"
#include "wld/res/res.h"

namespace fs {
class ElfFile;
}  // namespace fs

namespace sys {
namespace time {
class Timer;
}  // namespace time
}  // namespace sys

namespace wld {
namespace cam {
class RoadData;
}  // namespace cam

namespace fld {

// The field's sub-managers (RTTI names; their classes are not written yet unless included).
namespace player { class Manager; }
namespace data { struct GobjItemParam; }
namespace npc { class Manager; }
namespace party { class Manager; }
namespace mobj { class Manager; }
namespace item { class Manager; }
namespace gmap { class Manager; struct MapData; }
namespace maplink { class Manager; }
namespace cases { class Manager; }
namespace col { class Manager; }
namespace sentai { namespace puni { class Manager; } }
class SystemEvent;
class StateManager;

class Manager {
public:
    // Inline in wld::Manager::initialize (0x238 bytes, with the StateManager of 14 states);
    // not written yet.
    Manager();
    virtual ~Manager();

    // The field's set-up after its constructor (0x71003e2b4c), its frame (0x71003e30a8) and the
    // part of the frame after it (0x71003e3bb8), all called by wld::Manager; not decompiled
    // yet, the names are placeholders.
    void setup();
    void update();
    void updateLate();

    // Whether a battle is running or about to start (0x71003f1ca4; the test of the script's
    // btl::IsBattleNow and of the effect emitters' choice of timer).
    bool isBattle() const;
    // Releases what the field holds before wld::Manager deletes it (0x71003e27e4).
    void finalize();
    // The field viewer's map set-up, with no map loaded: the camera, collision and event case
    // resets, the map's resource and effect categories and the sound's field preparation; then
    // the map counts as loaded (0x71003efc84).
    void setupViewerMap();
    // Enters the map `mapId` by the link `linkId` (null: the map's default) when a game starts
    // (0x71003e3d3c).
    void enterMap(const char* mapId, const char* linkId);
    // Leaves the map and the field's script group when a game ends (0x71003e6b78, not
    // decompiled yet).
    void exitMap();
    // The data module `name` the loaded map holds (0x7100a2a884, in src/script/yuu_03.cpp).
    fs::ElfFile* getElf(const char* name);
    // Keeps the files of the map `name` in the field's cache (0x71003ef308, not decompiled yet).
    void cacheLoad(const char* name);

    // The map change (provisional names, NAME_PROVENANCE.md). The map's
    // script, camera, collision, cases, map character and gfx (0x71003ecc08); whether the map
    // and the queued loads are done (0x71003ed384); its characters, objects and items from the
    // dispos tables (0x71003ed570); the next map's data from the map link (0x71003ef1d0); the
    // cache's load of a map's data modules (0x71003ef408); the switch groups, NPC groups and
    // death-group log of the map left (0x71003efe84, 0x71003f0e14, 0x71003f1354); the last
    // stage and course (0x71003f19c0); the placed effects (0x71003f1d04).
    void setupMap();
    bool isMapReady();
    void disposMap();
    void loadNextMap();
    void cacheLoadMapData(const char* name);
    void clearSwitchGroups();
    void clearNpcGroups();
    void pushDeathGroupLog();
    void recordMapChange();
    void disposEffects(fs::ElfFile* elf);
    // The field's loaders (declared here for the map-change code above).
    // The map's data modules data_Npc.elf, data_Mobj.elf, ... (0x71003e42e0), its messages
    // (0x71003e68f0; m_MapData's slots) and the battle setups of its course, with the test map's
    // own data (0x71003e64a0; `map` is not read).
    void loadMapData(const char* map);
    void loadMapMessage();
    void loadBattleSetup(const char* map, const char* course);
    // Changes the field's state (0x71003e3cd4).
    void changeState(StateId id);
    // The letterbox and house fades of the frame (0x71003e33b0).
    void updateFade();
    // Leaves the map: its scripts, effects, cases and the field's procs (0x71003e7120); drops
    // the map's model modules, and with `all` the area's too (0x71003e7e0c); drops the map's
    // data modules (0x71003e7e98).
    void releaseMap();
    void releaseMapModels(bool all);
    void releaseMapData();
    // Loads the field's scripts (fld_map_default, party_util, npc_default, the partners', the
    // map's and its NPCs'; 0x71003e80d8) and the models of the field's characters (0x71003e9d80).
    void loadScripts();
    void loadModels();

    // Set by setup, cleared by finalize.
    bool m_Initialized;  // 0x8
    // A request to leave the field (provisional name): D_GamePlay ends the game on it as on the
    // game over and the returns below.
    bool m_ExitRequest;  // 0x9
    // Set while a map is entered (enterMap sets it, exitMap tests and clears it).
    bool m_InMap;  // 0xa
    // Set by the game over states once their script has ended.
    bool m_GameOverEnd;  // 0xb
    // Set while a scene other than the game (the title, the staff credits) runs a map of its own
    // (provisional name).
    bool m_SceneMap;  // 0xc
    u8 pad_d[0x10 - 0xd];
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
    std::unique_ptr<SystemEvent> m_SystemEvent;  // 0x68
    union {
        // The field camera's road.
        cam::RoadData* m_CameraRoad;  // 0x70
        // FIXME: snd::Gobj::Touch reads a timer's frame step (sys::time::Timer::m_Rate, +0x10)
        // through the same member; which of the two it is has not been settled.
        sys::time::Timer* m_Timer;
    };
    // A map is loaded: disposMap and setupViewerMap set it once the map is set up (and runs only while
    // it is clear), loadScripts and loadModels do nothing while it is set, and releaseMap runs
    // only while it is set and clears it.
    bool m_MapLoaded;  // 0x78
    // A battle is running (isBattle).
    bool m_InBattle;  // 0x79
    // Requests read by the field's update.
    bool m_ReturnTitle;
    bool m_ReturnStaffCredit;
    u8 pad_7c[0x7f - 0x7c];
    // The script config group "field" is open (exitMap closes it).
    bool m_ScriptGroupOpen;  // 0x7f
    // Zeroed and set to -200 by the constructor (main merges the zero with the flags above).
    u8 pad_80[0x88 - 0x80];
    f32 m_Unk88;
    u8 pad_8c[0x90 - 0x8c];
    // The data table's entry of the loaded map (fs::Manager::autoPreLoad).
    const gmap::MapData* m_MapData;  // 0x90
    // The map's data modules (loadMapData; releaseMapData deletes them): contents:/data/map/<map>/
    // data_Npc.elf, the data_Mobj.elf modules, data_Aobj, data_Gobj, data_GobjRes, data_Effect,
    // data_Item and data_Bshape.
    std::unique_ptr<res::ResElf> m_NpcElf;                 // 0x98
    std::vector<std::unique_ptr<res::ResElf>> m_MobjElfs;  // 0xa0
    std::unique_ptr<res::ResElf> m_AobjElf;                // 0xb8
    std::unique_ptr<res::ResElf> m_GobjElf;                // 0xc0
    std::unique_ptr<res::ResElf> m_GobjResElf;             // 0xc8
    std::unique_ptr<res::ResElf> m_EffectElf;              // 0xd0
    std::unique_ptr<res::ResElf> m_ItemElf;                // 0xd8
    std::unique_ptr<res::ResElf> m_BshapeElf;              // 0xe0
    // The data modules that hold the link table of the loaded map and the links every map has
    // (the table's map "cmn").
    std::unique_ptr<res::ResElf> m_MapElf;     // 0xe8
    std::unique_ptr<res::ResElf> m_CommonElf;  // 0xf0
    // The module of the data table "wld::fld::data::s_data" (its "wld::fld::data::kNum" files;
    // cacheLoadMapData).
    std::unique_ptr<res::ResElf> m_FieldDataElf;  // 0xf8
    // The other modules the map's data names ("contents:%s"), by name.
    std::unordered_map<std::string, std::unique_ptr<res::ResElf>> m_ExtraElfs;  // 0x100
    // The map's model modules (releaseMapModels), and the test map's own character data
    // (loadBattleSetup: data_model_mobj_test.elf, data_character_mobj_test.elf).
    std::unique_ptr<res::ResElf> m_MapModelElfs[2];  // 0x128
    std::unique_ptr<res::ResElf> m_TestModelElf;     // 0x138
    std::unique_ptr<res::ResElf> m_TestMobjElf;      // 0x140
    // The field's common script modules (loadScripts): fld_map_default.bin and npc_default.bin.
    res::ResHandle m_MapDefaultScript;  // 0x148
    res::ResHandle m_NpcDefaultScript;  // 0x168
    // The script module the characters' common functions are looked up in last (loadScripts:
    // party_util.bin).
    res::ResHandle m_ScriptRes;  // 0x188
    // Pairs of strings only the destructor is seen to touch (no reader found; name invented).
    std::vector<std::pair<std::string, std::string>> m_StringPairs;  // 0x1a8
    // The map is shown without its events: the map link's enter does not start the map's
    // init state, and the field's update skips most of its work.
    bool m_ViewerMode;  // 0x1c0
    u8 pad_1c1[0x1c4 - 0x1c1];
    f32 m_Unk1c4;  // 1 from the constructor; no reader found

    // The characters' debug text is drawn only near Mario (chr::Manager::isDebugDrawRange) and
    // only for shown models (isDebugDrawTarget).
    bool m_DebugDrawNearOnly;     // 0x1c8
    bool m_DebugDrawVisibleOnly;  // 0x1c9
    // The script's skip of the previous scene (skip::SetPrevSkip, ClearPrevSkip, IsPrevSkip).
    bool m_PrevSkip;
    bool m_RequestGameOver;
    // A battle is being started (isBattle).
    bool m_BattleStarting;  // 0x1cc
    // Zeroed by the constructor up to 0x1ee; 0x1ee-0x1ef is left as it is (main's memset ends at
    // 0x1ee), so those two bytes are alignment padding before m_GameOverFrame.
    // While set the menu does not open (ui::hud::winMain) and its model is not updated. Only cleared (disposMap).
    bool m_NoMenu;  // 0x1cd
    u8 pad_1ce[0x1ee - 0x1ce];
    u8 pad_1ee[0x1f0 - 0x1ee];
    u64 m_GameOverFrame;
    u8 pad_1f8[0x200 - 0x1f8];
    // The letterbox bars of cut scenes (CinemaIn, CinemaOut; Quick skips the animation).
    bool m_CinemaIn;
    bool m_CinemaOut;
    bool m_CinemaQuick;
    bool m_CinemaIsOut;
    bool m_CinemaSaved;  // 0x204
    // The house fade (HouseIn, HouseOut).
    bool m_HouseIn;
    bool m_HouseOut;
    bool m_HouseQuick;
    bool m_HouseIsOut;
    bool m_HouseSaved;    // 0x209
    bool m_HouseChanged;  // 0x20a
    // gmap::Exit, ExitEvent: the next map change does not start a cut scene by itself.
    bool m_DisableNoAutoCinema;  // 0x20b
    // gmap::DisablePushDeathGroupLog: the next map change keeps no log of the death groups.
    bool m_DisablePushDeathGroupLog;  // 0x20c
    u8 pad_20d[0x210 - 0x20d];
    // The table "wld::btl::data::btlsetup_tbl" of the test map (loadBattleSetup); nothing reads it.
    void* m_BtlSetupTable;  // 0x210
    // The gobj item settings of the map (its own, else "default"; disposMap), or null.
    data::GobjItemParam* m_GobjItemParam;  // 0x218
    // fs::DisableCpuBoost: the field leaves the CPU boost off.
    bool m_DisableCpuBoost;  // 0x220
    u8 pad_221[0x224 - 0x221];
    // -1000, 1000, -1000, 1000 and 40 from the constructor; no reader found.
    f32 m_Unk224[4];
    f32 m_Unk234;
};

static_assert(offsetof(Manager, m_GobjItemParam) == 0x218 && offsetof(Manager, m_DisableCpuBoost) == 0x220,
              "fld::Manager layout");

// The field (0x7102525098; 0x7102546900 holds it too).
extern Manager* g_Manager;

// Ends the battle the field was in: the player's invincibility, the sounds and the events that
// follow a battle (0x7100550730).
void EndBattle();

namespace npc {
struct NpcData;
}  // namespace npc

// Loads the model files of an NPC kind and its texture variant (0x71003ecae8; provisional name).
void LoadNpcModel(const npc::NpcData* npc);
// Clears the NPC switches of the map `name` ("NPC_<name>") and empties it (0x71003f1480;
// provisional name).
inline void ClearNpcGroup(std::string& name);
// Loads the battle dispositions of the course `course` (0x71004e2480, not decompiled yet;
// provisional name).
void LoadBattleDispos(const char* course);

}  // namespace fld
}  // namespace wld
