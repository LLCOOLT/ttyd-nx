// The field (wld::fld::Manager): its life, its frame and its map entry (0x71003e23a4-0x71003e42e0;
// the map loaders after it are in src/wld/res/manager.cpp), and the tables of data_ui.elf that sit
// before it (0x71003df360-0x71003e1ef0).

#include "wld/fld/manager.h"

#include <utility>
#include <stdio.h>
#include <string.h>

#include <string>

#include "as/string.h"
#include "collision/hit/shape_obj_manager.h"
#include "nn/settings/settings_Language.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/string_find.h"
#include "fade/fade.h"
#include "gfx/ldr_correction_filter.h"
#include "gfx/manager.h"
#include "hid/joy_vibration.h"
#include "sys/system.h"
#include "sys/time/manager.h"
#include "snd/gobj.h"
#include "snd/gogo_s.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_model.h"
#include "ui/manager.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/col/manager.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/manager.h"
#include "wld/fld/mobj/manager.h"
#include "wld/fld/nannpc.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/sentai/puni/manager.h"
#include "wld/fld/state_exit_field.h"
#include "wld/fld/system_event.h"
#include "wld/manager.h"
#include "wld/system.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/fld/party/party.h"

namespace sys {
// The game's language (0x710251c740; also declared with the system flags in script/game.h).
extern __attribute__((visibility("hidden"))) nn::settings::Language g_Language;
}  // namespace sys

namespace wld {

namespace chr {
// The characters' manager (0x710257a1b0): defined with the field's managers, so this file reaches
// it directly and every other one through the GOT.
Manager* g_Manager = nullptr;
}  // namespace chr

namespace fld {

// Inline in wld::Manager::initialize in main (0x238 bytes, then the state manager of 14 states).
// TODO: the floats in the pads (0x88: -200, 0x1c4: 1, 0x224..0x238: the limits) have no names yet.
// FAKE: always_inline (docs/FAKES.md): main has the constructor inline in wld::Manager::initialize; its
// vtable is read directly here, so it must stay in this unit and be imported there.
__attribute__((always_inline)) Manager::Manager()
    : m_Initialized(false),
      m_ExitRequest(false),
      m_InMap(false),
      m_GameOverEnd(false),
      m_SceneMap(false),
      m_StateManager(nullptr),
      m_PlayerManager(nullptr),
      m_NpcManager(nullptr),
      m_PartyManager(nullptr),
      m_MobjManager(nullptr),
      m_ItemManager(nullptr),
      m_GmapManager(nullptr),
      m_ColManager(nullptr),
      m_CasesManager(nullptr),
      m_MaplinkManager(nullptr),
      m_PuniManager(nullptr),
      m_SystemEvent(nullptr),
      m_Timer(&sys::time::g_TimeManager->m_Timers[2]),
      m_MapLoaded(false),
      m_InBattle(false),
      m_ReturnTitle(false),
      m_ReturnStaffCredit(false),
      pad_7c(),
      m_ScriptGroupOpen(false),
      pad_80(),
      m_Unk88(-200.0f),
      m_MapData(nullptr),
      m_MapModelElfs{nullptr, nullptr},
      m_MapDefaultScript(nullptr),
      m_NpcDefaultScript(nullptr),
      m_ScriptRes(nullptr),
      m_ViewerMode(false),
      m_Unk1c4(1.0f),
      m_DebugDrawNearOnly(false),
      m_DebugDrawVisibleOnly(false),
      m_PrevSkip(false),
      m_RequestGameOver(false),
      m_BattleStarting(false),
      pad_1cd(),
      m_GameOverFrame(0),
      pad_1f8(),
      m_CinemaIn(false),
      m_CinemaOut(false),
      m_CinemaQuick(false),
      m_CinemaIsOut(false),
      m_CinemaSaved(false),
      m_HouseIn(false),
      m_HouseOut(false),
      m_HouseQuick(false),
      m_HouseIsOut(false),
      m_HouseSaved(false),
      m_HouseChanged(false),
      m_DisableNoAutoCinema(false),
      m_DisablePushDeathGroupLog(false),
      m_Unk210(0),
      m_GobjItemParam(nullptr),
      m_DisableCpuBoost(false),
      m_Unk224{-1000.0f, 1000.0f, -1000.0f, 1000.0f},
      m_Unk234(40.0f) {
    m_StateManager = new StateManager(this, 14);
}

// 0x71003e23a4
Manager::~Manager() {
    finalize();
    delete m_StateManager;
    // The members' destructors follow (the modules, the string pairs and the system events).
}

// 0x71003e27e4
void Manager::finalize() {
    if (!m_Initialized) {
        return;
    }
    m_CommonElf.reset();
    btl::Finalize();
    delete player::g_Manager;
    player::g_Manager = nullptr;
    m_PlayerManager = nullptr;
    delete party::g_Manager;
    party::g_Manager = nullptr;
    m_PartyManager = nullptr;
    delete npc::g_Manager;
    npc::g_Manager = nullptr;
    m_NpcManager = nullptr;
    // The map objects' manager is the one chr::g_Manager names.
    delete chr::g_Manager;
    chr::g_Manager = nullptr;
    m_MobjManager = nullptr;
    delete item::g_Manager;
    item::g_Manager = nullptr;
    m_ItemManager = nullptr;
    delete gmap::g_Manager;
    gmap::g_Manager = nullptr;
    m_GmapManager = nullptr;
    m_ColManager->finalize();
    delete col::g_Manager;
    col::g_Manager = nullptr;
    m_ColManager = nullptr;
    // Every case still made goes back to the cases' pool.
    cases::Manager* casesManager = m_CasesManager;
    for (u32 i = 0; i < cases::Manager::OBJ_NUM; i++) {
        if (cases::Obj* obj = casesManager->m_Objs[i]) {
            obj->~Obj();
            casesManager->m_ObjAlloc.Free(obj);
            casesManager->m_Objs[i] = nullptr;
        }
    }
    delete cases::g_Manager;
    cases::g_Manager = nullptr;
    m_CasesManager = nullptr;
    // The map links' script is released while the links still own it.
    maplink::Manager* maplinkManager = m_MaplinkManager;
    if (maplinkManager->m_OwnsScript) {
        if (maplinkManager->m_Script.get() != nullptr) {
            as::g_Manager->releaseScript(maplinkManager->m_Script);
        }
        maplinkManager->m_OwnsScript = false;
    }
    delete maplink::g_Instance;
    maplink::g_Instance = nullptr;
    m_MaplinkManager = nullptr;
    delete sentai::puni::g_Manager;
    sentai::puni::g_Manager = nullptr;
    m_PuniManager = nullptr;
    m_SystemEvent.reset();
    m_Initialized = false;
}

// A manager of the field made with the camera road `road` (read before the allocation).
template <class T>
static inline T* NewWithRoad(cam::RoadData* road) {
    return new T(road);
}

// 0x71003e2b4c
void Manager::setup() {
    if (m_Initialized) {
        return;
    }
    m_PlayerManager = player::Manager::create(m_CameraRoad);
    m_PartyManager = party::g_Manager = NewWithRoad<party::Manager>(m_CameraRoad);
    m_NpcManager = npc::g_Manager = NewWithRoad<npc::Manager>(m_CameraRoad);
    mobj::Manager* mobjManager = NewWithRoad<mobj::Manager>(m_CameraRoad);
    chr::g_Manager = mobjManager;
    m_MobjManager = mobjManager;
    m_ItemManager = item::g_Manager = NewWithRoad<item::Manager>(m_CameraRoad);
    m_GmapManager = NewWithRoad<gmap::Manager>(m_CameraRoad);
    gmap::g_Manager = m_GmapManager;
    // Chained `=` (member = global = new): main's `adrp` of the global comes before the member store.
    m_ColManager = col::g_Manager = new col::Manager();
    m_ColManager->initialize();
    m_CasesManager = new cases::Manager();
    cases::g_Manager = m_CasesManager;
    m_CasesManager->initialize(cases::Manager::OBJ_NUM);
    m_MaplinkManager = maplink::g_Instance = new maplink::Manager();
    m_MaplinkManager->initialize();
    m_PuniManager = new sentai::puni::Manager();
    sentai::puni::g_Manager = m_PuniManager;
    m_SystemEvent.reset(new SystemEvent());
    btl::Initialize();
    ui::hud::winReInit(&ui::hud::g_WinWork);
    pouch::CountDown& countDown = pouch::g_PouchData->countDown;
    countDown.flags = 0;
    countDown.elapsed = 0;
    countDown.startTime = 0;
    countDown.msec = 0;
    countDown.msec2 = 0;
    countDown.maxAngle = 0.0f;
    countDown.minAngle = 0.0f;
    countDown.lastTick = 0;
    countDown.state = 0;
    countDown.result = 0;
    ui::hud::StatusReset();
    m_GameOverEnd = false;
    m_GobjItemParam = nullptr;
    m_Initialized = true;
    m_ExitRequest = false;
}

// 0x71003e30a8
void Manager::update() {
    if (!m_Initialized) {
        return;
    }
    if (m_ViewerMode) {
        updateFade();
        return;
    }
    if (!m_InMap) {
        return;
    }
    bool inBattle = m_InBattle;
    btl::Update();
    base::extMain();
    auto updateCollision = [&]() {
        if (m_ColManager->m_Initialized) {
            const std::vector<chr::Chr*>& objects =
                reinterpret_cast<const std::vector<chr::Chr*>&>(g_Wld->m_ShapeObjManager->m_Objects);
            g_CollisionScene->update(objects);
            g_Wld->m_ShapeObjManager->cleanup();
        }
    };
    auto updateHud = [&]() {
        ui::hud::winMain();
        ui::hud::StatusWindowMain();
        if ((ui::hud::g_WinWork.flags & ui::hud::WIN_OPEN_DISABLED) ||
            (wld::GetSeq() == 2 && !g_Manager->pad_1cd[0] && !g_Manager->m_BattleStarting &&
             !g_Manager->m_RequestGameOver)) {
            ui::hud::winModelUpdate();
        }
        wld::CountDownMain();
    };
    auto updateCases = [&]() {
        cases::Manager* casesManager = m_CasesManager;
        if (player::Player* mario = g_Manager->m_PlayerManager->find("mario")) {
            for (s32 i = 0; i < cases::Manager::OBJ_NUM; i++) {
                if (cases::Obj* obj = casesManager->m_Active[i]) {
                    if (obj->checkChr(mario)) {
                        casesManager->m_Active[i]->run();
                    }
                }
            }
        }
    };
    if (!inBattle) {
        updateHud();
        m_PlayerManager->update();
        m_NpcManager->update();
        m_PartyManager->update();
        m_MobjManager->update();
        m_ItemManager->update();
        m_GmapManager->update();
        updateCollision();
        cases::Manager* casesManager = m_CasesManager;
        if (!casesManager->m_IsSystemBusy) {
            if (player::Player* mario = g_Manager->m_PlayerManager->find("mario")) {
                casesManager->checkPlayer(mario);
            }
        }
        updateCases();
        m_MaplinkManager->update();
    } else {
        updateCollision();
        updateHud();
        updateCollision();
        updateCases();
    }
    updateFade();
}

static inline void RunCinemaFade(const char* name, s32 msec) {
    fade::Manager* fade = fade::g_Manager;
    if (fade->m_HasNextRun && fade->m_NextRunChannel == fade::CH_Cinema) {
        fade->run(fade::CH_Cinema, fade->m_NextRunName.c_str(), fade->m_NextRunMsec, math::Vec3());
        fade->m_HasNextRun = false;
    } else {
        fade->run(fade::CH_Cinema, name, msec, math::Vec3());
    }
}

// 0x71003e33b0
void Manager::updateFade() {
    auto* states = m_StateManager;
    states->m_Changed = false;
    if (states->m_Current != nullptr) {
        states->m_Current->update();
    }
    if (!m_InBattle && !pouch::g_PouchData->gameoverNoCheck) {
        if (!m_CinemaIsOut && m_CinemaSaved) {
            RunCinemaFade("cinema_out_2d", 250);
            snd::SilentCinemaIn(500.0f);
            m_CinemaIsOut = std::exchange(m_CinemaSaved, false);
        }
    } else if (m_CinemaIsOut) {
        RunCinemaFade("cinema_in_2d", 250);
        if (!snd::g_GogoS->m_DisableSilentCinemaOut) {
            snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentCinema;
            silent.SetTargets(1.0f);
            silent.Start(500.0f);
        }
        m_CinemaSaved = std::exchange(m_CinemaIsOut, false);
    }
    if (m_CinemaOut) {
        if (!m_CinemaIsOut) {
            f32 fade;
            if (m_CinemaQuick) {
                fade::g_Manager->runOrNext(fade::CH_Cinema, "cinema_out_2d", 1, math::Vec3());
                fade = 0.0f;
            } else {
                RunCinemaFade("cinema_out_2d", 500);
                fade = snd::data::GetDefineData("SND_FADE_CINEMA")->value.f;
            }
            snd::SilentCinemaIn(fade);
            m_CinemaIsOut = true;
        }
        m_CinemaOut = false;
        m_CinemaQuick = false;
    }
    if (m_CinemaIn) {
        if (m_CinemaIsOut) {
            f32 fade;
            if (m_CinemaQuick) {
                fade::g_Manager->runOrNext(fade::CH_Cinema, "cinema_in_2d", 1, math::Vec3());
                fade = 0.0f;
            } else {
                RunCinemaFade("cinema_in_2d", 500);
                fade = snd::data::GetDefineData("SND_FADE_CINEMA")->value.f;
            }
            if (!snd::g_GogoS->m_DisableSilentCinemaOut) {
                snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentCinema;
                silent.SetTargets(1.0f);
                silent.Start(fade);
            }
            m_CinemaIsOut = false;
        }
        m_CinemaIn = false;
        m_CinemaQuick = false;
    }
    if (!isBattle()) {
        if (!m_HouseIsOut && m_HouseSaved) {
            snd::SilentHouseIn(snd::data::GetDefineData("SND_FADE_IN_OUT")->value.f);
            m_HouseIsOut = std::exchange(m_HouseSaved, false);
            m_HouseChanged = false;
        }
    } else if (m_HouseIsOut) {
        snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentHouse;
        silent.SetTargets(1.0f);
        silent.Start(500.0f);
        m_HouseSaved = std::exchange(m_HouseIsOut, false);
        m_HouseChanged = false;
    }
    if (m_HouseOut) {
        if (!m_HouseIsOut) {
            f32 fade = m_HouseQuick ? 0.0f : snd::data::GetDefineData("SND_FADE_IN_OUT")->value.f;
            snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentHouse;
            silent.m_BGM.m_Target = snd::data::GetDefineData("SND_VOLUME_HOUSE_BGM")->value.f;
            silent.m_Amb.m_Target = snd::data::GetDefineData("SND_VOLUME_HOUSE_AMB")->value.f;
            silent.m_SE.m_Target = snd::data::GetDefineData("SND_VOLUME_HOUSE_SE")->value.f;
            silent.Start(fade);
            m_HouseIsOut = true;
            m_HouseChanged = false;
        }
        m_HouseOut = false;
        m_HouseQuick = false;
    }
    if (m_HouseIn) {
        if (m_HouseIsOut) {
            f32 fade = m_HouseQuick ? 0.0f : snd::data::GetDefineData("SND_FADE_IN_OUT")->value.f;
            snd::GogoS::Silent& silent = snd::g_GogoS->m_SilentHouse;
            silent.SetTargets(1.0f);
            silent.Start(fade);
            m_HouseIsOut = false;
            m_HouseChanged = true;
        }
        m_HouseIn = false;
        m_HouseQuick = false;
    }
}

// 0x71003e3bb8
void Manager::updateLate() {
    if (!m_Initialized || !m_InMap || m_InBattle) {
        return;
    }
    m_PlayerManager->updateBefore();
    m_NpcManager->updateBefore();
    m_PartyManager->updateBefore();
    m_MobjManager->updateBefore();
    m_ItemManager->updateBefore();
    m_GmapManager->updateBefore();
    // The listener and the map objects' touch sounds follow Mario and the partner that follows him.
    player::Player* mario = m_PlayerManager->find("mario");
    if (mario != nullptr) {
        f32 angle = snd::GetListenerAngle();
        math::Vec3 pos = mario->m_Position;
        snd::SetSurroundCenter(pos.get_x(), pos.get_y(), pos.get_z(), angle);
        snd::g_GogoS->m_Gobj->Touch(snd::g_GogoS->m_Gobj->m_Mario, pos);
    }
    party::Party* following = m_PartyManager->m_Following;
    if (following != nullptr) {
        math::Vec3 partyPos = following->m_Position;
        snd::g_GogoS->m_Gobj->Touch(snd::g_GogoS->m_Gobj->m_Party, partyPos);
    }
}

// 0x71003e3cd4
void Manager::changeState(StateId id) { m_StateManager->change(id); }

// A silence of the sound ends at once: every volume back to normal (inline in enterMap).
static inline void EndSilent(snd::GogoS::Silent& silent) {
    silent.SetTargets(1.0f);
    silent.Start(0.0f);
}

// 0x71003e3d3c
void Manager::enterMap(const char* mapId, const char* linkId) {
    if (m_InMap) {
        return;
    }
    m_InMap = true;
    // Every system flag set now has no effect.
    if ((sys::g_SystemFlags & ~sys::g_SystemFlagsIgnored) != 0) {
        sys::g_SystemFlagsIgnored |= sys::g_SystemFlags;
    }
    // The map's category, popped by releaseMap.
    res::PushCategory(5);

    // The map's entry of the field's map table, and the pouch's names of it.
    const gmap::MapData* table = static_cast<const gmap::MapData*>(
        g_Wld->m_MapIdData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_data"));
    const gmap::MapData* map = table;
    if (map != nullptr) {
        while (map->m_Name != nullptr) {
            if (strcmp(map->m_Name, mapId) == 0) {
                break;
            }
            map++;
        }
        if (map->m_Name == nullptr) {
            map = nullptr;
        }
    }
    m_MapData = map;
    pouch::g_PouchData->mapName.assign(m_MapData->m_Name);
    pouch::g_PouchData->stageName.assign(m_MapData->m_StageId != nullptr ? m_MapData->m_StageId : "");
    pouch::g_PouchData->courseName.assign(m_MapData->m_CourseId != nullptr ? m_MapData->m_CourseId : "");

    // The room's data modules, the battles of its course and the link Mario arrives by.
    loadMapData(m_MapData->m_MapId);
    loadBattleSetup(m_MapData->m_MapId, m_MapData->m_CourseId);
    m_MaplinkManager->setEnterLink(m_MapData->m_MapId, linkId);
    if (!m_SceneMap) {
        // The grass programs, the room's messages, the partners' hints, then the field enters
        // the map (STATE_ENTER_FIELD loads the models and scripts and calls setupMap).
        gfx::g_Manager->m_GobjManager->enterMap();
        loadMapMessage();
        party::LoadHintData();
        m_StateManager->change(STATE_ENTER_FIELD);
    }
    ui::g_Manager->loadFiles();
    ui::hud::Initialize();
    m_PrevSkip = false;
    m_RequestGameOver = false;
    m_BattleStarting = false;
    m_CinemaIn = false;
    m_CinemaOut = false;
    m_CinemaQuick = false;
    m_CinemaIsOut = false;
    m_HouseIn = false;
    m_HouseOut = false;
    m_HouseQuick = false;
    m_HouseIsOut = false;

    // The sound comes back at full volume.
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
    if (m_SceneMap) {
        snd::slot::SetVolume("SE_Group", 0.0f, 0.0f);
    }
    snd::g_GogoS->ResumeMenuOut(0.0f);
    // The talk, cinema (unless its end is disabled) and house silences end at once.
    snd::GogoS* sound = snd::g_GogoS;
    EndSilent(sound->m_SilentTalkField);
    EndSilent(sound->m_SilentTalkBattle);
    if (!sound->m_DisableSilentCinemaOut) {
        EndSilent(sound->m_SilentCinema);
    }
    EndSilent(sound->m_SilentHouse);

    // The music change badge: with one equipped the music plays through the PM2 sequence.
    snd::GogoS* gogo = snd::g_GogoS;
    if (pouch::g_PouchData->equipCheckBadge("ITEM_BADGE_MUSIC_CHANGE") > 0) {
        if (!gogo->m_BadgeBGMPM2) {
            gogo->RefreshBGMChannels();
            if (!gogo->m_BadgeBGMPM2) {
                snd::g_Manager->m_BadgeBGMMode = 1;
                gogo->ChangeBadgeBGM();
                if (snd::fx::FxMSEQ* seq = snd::GogoS::GetFxMSEQ(gogo->m_FxMSEQ)) {
                    seq->SetData("FXMSEQ_PM2");
                }
                gogo->m_BadgeBGMPM2 = true;
            }
        }
    } else if (gogo->m_BadgeBGMPM2) {
        gogo->RefreshBGMChannels();
        if (gogo->m_BadgeBGMPM2) {
            snd::g_Manager->m_BadgeBGMMode = 0;
            gogo->ChangeBadgeBGM();
            if (snd::fx::FxMSEQ* seq = snd::GogoS::GetFxMSEQ(gogo->m_FxMSEQ)) {
                seq->SetData("FXMSEQ");
            }
            gogo->m_BadgeBGMPM2 = false;
        }
    }

    // The settings: the brightness goes to the LDR correction filter (-4 to 4), the vibration
    // level to the controller's vibration.
    if (gfx::LdrCorrectionFilter* filter =
            gfx::g_Manager->m_Renderer->find<gfx::LdrCorrectionFilter>("LdrCorrectionFilter")) {
        s32 level = pouch::g_PouchData->config.configBright;
        filter->m_Level = level > -4 ? (level < 4 ? level : 4) : -4;
    }
    hid::g_Manager->m_JoyVibration->setStrength(pouch::g_PouchData->config.configVibe);

    m_InBattle = false;
    m_NpcManager->m_BattleEntries.clear();
    g_BattleEntryPending = false;
}

}  // namespace fld
}  // namespace wld

namespace wld {
namespace fld {

bool Manager::isBattle() const {
    if (m_InBattle) {
        return true;
    }
    if (static_cast<s32>(m_NpcManager->m_BattleEntries.size()) > 0) {
        return true;
    }
    if (m_BattleStarting) {
        return true;
    }
    return pouch::g_PouchData->gameoverNoCheck;
}

}  // namespace fld
}  // namespace wld

// ---- the tables of data_ui.elf and the item and enemy data (0x71003df360-0x71003e1ef0) --------

namespace wld {
namespace fld {
namespace data {

namespace {

// The table `name` of data_ui.elf, or null while the module is not loaded.
template <class T>
inline const T* GetUiTable(const char* name) {
    res::ResElf* elf = g_Wld->m_UiData.getAs<res::ResElf>();
    if (elf->m_File == nullptr) {
        return nullptr;
    }
    return static_cast<const T*>(elf->getSymbol(name));
}

// The same with the two failures merged into one null edge, so that a test of the result after it
// stays a select over a three-way merge, as in the original's loops.
template <class T>
inline const T* GetUiTableMerged(const char* name) {
    res::ResElf* elf = g_Wld->m_UiData.getAs<res::ResElf>();
    const T* table;
    if (elf->m_File == nullptr || (table = static_cast<const T*>(elf->getSymbol(name))) == nullptr) {
        table = nullptr;
    }
    return table;
}

// The entry `index` of the table `name` of data_ui.elf, or null while the module is not loaded or
// the table is missing. The two tests are one condition, which keeps the result a three-way merge
// (no select of the address) as in the original.
template <class T>
inline const T* GetUiEntry(const char* name, s32 index) {
    res::ResElf* elf = g_Wld->m_UiData.getAs<res::ResElf>();
    const T* table;
    if (elf->m_File != nullptr && (table = static_cast<const T*>(elf->getSymbol(name))) != nullptr) {
        return &table[index];
    }
    return nullptr;
}

// The item table of data_character_item.elf.
inline const item::ItemData* GetItemTable() {
    return static_cast<const item::ItemData*>(
        g_Wld->m_ItemData.getAs<res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
}

// The number of entries of a table that ends with an entry whose `key` is null; the callers have
// checked that the first entry is not the end.
template <class T>
inline s64 CountEntries(const T* table, const char* const T::*key) {
    s64 count = 0;
    do {
        count++;
    } while (table[count].*key != nullptr);
    return count;
}

// The first item of the shop `shop` (the table has it) and the number of its items.
inline const UIShopData* FindShop(const UIShopData* table, const char* shop, s32* count) {
    const UIShopData* first = table;
    while (first->shop == nullptr || strcmp(first->shop, shop) != 0) {
        first++;
    }
    s32 n = 0;
    for (const char* name = first->shop;
         name == nullptr || (strcmp(name, "END") != 0 && strcmp(name, first->shop) == 0);
         name = first[n].shop) {
        n++;
    }
    *count = n;
    return first;
}

// The name the gallery and the collections give chapter `chapter`: the prologue's town, the
// eight stages and, with `special`, the specials (9); null for another number.
inline const char* GetChapterName(s32 chapter, bool special) {
    switch (chapter) {
    case 0:
        return "ゴロツキタウン";
    case 1:
        return "ステージ1";
    case 2:
        return "ステージ2";
    case 3:
        return "ステージ3";
    case 4:
        return "ステージ4";
    case 5:
        return "ステージ5";
    case 6:
        return "ステージ6";
    case 7:
        return "ステージ7";
    case 8:
        return "ステージ8";
    case 9:
        return special ? "スペシャル" : nullptr;
    default:
        return nullptr;
    }
}

// The map group of area index `area` (GetAreaIndex's order), or null.
inline const char* GetAreaName(s32 area) {
    switch (area) {
    case 0: return "gor";
    case 1: return "tik";
    case 2: return "hei";
    case 3: return "nok";
    case 4: return "stn1";
    case 5: return "stn2";
    case 6: return "gon";
    case 7: return "win";
    case 8: return "mri";
    case 9: return "hou";
    case 10: return "uro";
    case 11: return "tou";
    case 12: return "usu";
    case 13: return "gra";
    case 14: return "jin";
    case 15: return "muj";
    case 16: return "dou";
    case 17: return "rsh";
    case 18: return "eki";
    case 19: return "pik";
    case 20: return "sin";
    case 21: return "bom1";
    case 22: return "bom";
    case 23: return "moo";
    case 24: return "aji";
    case 25: return "las";
    default: return nullptr;
    }
}

// The column of UIIconData::files for the game's language.
inline s32 GetIconLanguage() {
    switch (sys::g_Language) {
    case nn::settings::Language_Japanese: return 0;
    case nn::settings::Language_AmericanEnglish: return 1;
    case nn::settings::Language_French: return 4;
    case nn::settings::Language_German: return 7;
    case nn::settings::Language_Italian: return 8;
    case nn::settings::Language_Spanish: return 6;
    case nn::settings::Language_Chinese: return 11;
    case nn::settings::Language_Korean: return 10;
    case nn::settings::Language_Dutch: return 9;
    case nn::settings::Language_Portuguese: return 1;
    case nn::settings::Language_Russian: return 1;
    case nn::settings::Language_Taiwanese: return 12;
    case nn::settings::Language_BritishEnglish: return 2;
    case nn::settings::Language_CanadianFrench: return 3;
    case nn::settings::Language_LatinAmericanSpanish: return 5;
    case nn::settings::Language_SimplifiedChinese: return 11;
    case nn::settings::Language_TraditionalChinese: return 12;
    default: return 1;
    }
}

// Counts the collection entries of table `tableName` in map group `area`; with `got`, only the
// found ones.
__attribute__((always_inline)) inline std::string GetAreaNameString(s32 area) {
    switch (area) {
    case 0: return "gor";
    case 1: return "tik";
    case 2: return "hei";
    case 3: return "nok";
    case 4: return "stn1";
    case 5: return "stn2";
    case 6: return "gon";
    case 7: return "win";
    case 8: return "mri";
    case 9: return "hou";
    case 10: return "uro";
    case 11: return "tou";
    case 12: return "usu";
    case 13: return "gra";
    case 14: return "jin";
    case 15: return "muj";
    case 16: return "dou";
    case 17: return "rsh";
    case 18: return "eki";
    case 19: return "pik";
    case 20: return "sin";
    case 21: return "bom1";
    case 22: return "bom";
    case 23: return "moo";
    case 24: return "aji";
    case 25: return "las";
    default: return "";
    }
}

__attribute__((always_inline)) inline std::string GetChapterNameString(s32 chapter, bool special) {
    switch (chapter) {
    case 0: return "ゴロツキタウン";
    case 1: return "ステージ1";
    case 2: return "ステージ2";
    case 3: return "ステージ3";
    case 4: return "ステージ4";
    case 5: return "ステージ5";
    case 6: return "ステージ6";
    case 7: return "ステージ7";
    case 8: return "ステージ8";
    case 9: return special ? "スペシャル" : "";
    default: return "";
    }
}

// FAKE: always_inline (docs/FAKES.md); main inlines CountCollect and IsCollectAllGot into the
// Starpiece and Shine wrappers.
__attribute__((always_inline)) inline s32 CountCollect(const char* tableName, s32 area, bool got) {
    std::string name = GetAreaNameString(area);
    if (name.empty()) {
        return 0;
    }
    const UICollectData* entry = GetUiTable<UICollectData>(tableName);
    s32 count = 0;
    if (entry != nullptr && entry->flag != nullptr) {
        do {
            if (name == entry->area && (!got || pouch::g_Switch->getGswf(entry->flag))) {
                count++;
            }
            entry++;
        } while (entry->flag != nullptr);
    }
    return count;
}

// Whether every collection entry of table `tableName` in chapter `chapter` is found.
__attribute__((always_inline)) inline bool IsCollectAllGot(const char* tableName, s32 chapter) {
    std::string name = GetChapterNameString(chapter, true);
    if (name.empty()) {
        return false;
    }
    const UICollectData* entry = GetUiTable<UICollectData>(tableName);
    if (entry != nullptr && entry->flag != nullptr) {
        do {
            if (name == entry->chapter && !pouch::g_Switch->getGswf(entry->flag)) {
                return false;
            }
            entry++;
        } while (entry->flag != nullptr);
    }
    return true;
}

// Clears the flag of every collection entry of table `tableName`.
inline void ClearCollectFlags(const char* tableName) {
    const UICollectData* table = GetUiTable<UICollectData>(tableName);
    if (table == nullptr || table->flag == nullptr) {
        return;
    }
    s64 count = CountEntries(table, &UICollectData::flag);
    for (s64 i = 0; i < count; i++) {
        const UICollectData* entries = GetUiTableMerged<UICollectData>(tableName);
        const UICollectData* entry = entries != nullptr ? &entries[i] : nullptr;
        pouch::g_Switch->setGswf(entry->flag, false);
    }
}

}  // namespace

// 0x71003df360
namespace {
inline const UIShopData* FindShopU64(const UIShopData* table, const char* shop, u64* count) {
    const UIShopData* first = table;
    while (first->shop == nullptr || strcmp(first->shop, shop) != 0) {
        first++;
    }
    u64 n = 0;
    for (const char* name = first->shop;
         name == nullptr || (strcmp(name, "END") != 0 && strcmp(name, first->shop) == 0);
         name = first[n].shop) {
        n++;
    }
    *count = n;
    return first;
}
}  // namespace

s32 GetShopPrice(const char* shop, s32 itemIndex) {
    const item::ItemData* items = GetItemTable();
    const item::ItemData* item = items != nullptr ? &items[itemIndex] : nullptr;
    const char* id = item->id;
    const UIShopData* table;
    res::ResElf* elf = g_Wld->m_UiData.getAs<res::ResElf>();
    if (elf->m_File != nullptr) {
        table = static_cast<const UIShopData*>(elf->getSymbol("wld::fld::data::s_UIShopData"));
        if (table == nullptr) {
            return 0;
        }
        u64 count;
        const UIShopData* first = FindShopU64(table, shop, &count);
        if (static_cast<u32>(count) != 0) {
            u64 rem = count;
            u64 i = 0;
            do {
                if (strcmp(id, first[i].item) == 0) {
                    return first[static_cast<u32>(i)].price;
                }
                i++;
                rem = __builtin_annotation(rem - 1, "fake");
            } while (rem != 0);
        }
    }
    return 0;
}

// 0x71003df4b0
s32 GetShopItemCount(const char* shop) {
    const UIShopData* table = GetUiTable<UIShopData>("wld::fld::data::s_UIShopData");
    if (table == nullptr) {
        return 0;
    }
    s32 count;
    FindShop(table, shop, &count);
    return count;
}

// 0x71003df590
const char* GetIconFile(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    const UIIconData* icon = GetUiTable<UIIconData>("wld::fld::data::s_UIIconData");
    if (icon == nullptr) {
        return nullptr;
    }
    for (; icon->name != nullptr; icon++) {
        if (strcmp(icon->name, name) == 0) {
            s32 language = GetIconLanguage();
            return icon->files[icon->files[language] != nullptr ? language : 0];
        }
    }
    return nullptr;
}

// 0x71003df650
s32 GetAreaIndex(const std::string& area) {
    if ("gor" == area) return 0;
    if ("tik" == area) return 1;
    if ("hei" == area) return 2;
    if ("nok" == area) return 3;
    if ("stn1" == area) return 4;
    if ("stn2" == area) return 5;
    if ("gon" == area) return 6;
    if ("win" == area) return 7;
    if ("mri" == area) return 8;
    if ("hou" == area) return 9;
    if ("uro" == area) return 10;
    if ("tou" == area) return 11;
    if ("usu" == area) return 12;
    if ("gra" == area) return 13;
    if ("jin" == area) return 14;
    if ("muj" == area) return 15;
    if ("dou" == area) return 16;
    if ("rsh" == area) return 17;
    if ("eki" == area) return 18;
    if ("pik" == area) return 19;
    if ("sin" == area) return 20;
    if ("bom1" == area) return 21;
    if ("bom" == area) return 22;
    if ("moo" == area) return 23;
    if ("aji" == area) return 24;
    if ("las" == area) return 25;
    return AREA_NUM;
}

// 0x71003dfb70
s32 GetCurrentAreaIndex() {
    std::string map(pouch::g_PouchData->mapName.c_str());
    if (map == "hei_02") {
        return GetAreaIndex("stn1");
    } else if (map == "hei_03" || map == "hei_04" || map == "hei_05" || map == "hei_06" ||
               map == "hei_07" || map == "hei_08" || map == "hei_09" || map == "hei_10" ||
               map == "hei_11" || map == "hei_12") {
        return GetAreaIndex("stn2");
    } else if (map == "win_04" || map == "win_05") {
        return GetAreaIndex("hou");
    } else if (map == "tou_01") {
        return GetAreaIndex("uro");
    } else if (map == "pik_02" || map == "pik_03") {
        return GetAreaIndex("sin");
    } else if (map == "bom_00" || map == "bom_03" || map == "bom_04") {
        return GetAreaIndex("bom1");
    } else if (map == "hom_00") {
        return GetAreaIndex("eki");
    } else if (map == "gra_06") {
        return GetAreaIndex("jin");
    } else if (map == "muj_10" || map == "muj_11" || map == "muj_12") {
        return GetAreaIndex("dou");
    } else {
        // The other maps go by their first three letters; the prologue's "jon" maps count as tik.
        std::string prefix = map.substr(0, 3);
        if (prefix == "jon") {
            return GetAreaIndex("tik");
        }
        return GetAreaIndex(prefix.c_str());
    }
}

// 0x71003e0230
const UIGalleryArtData* GetGalleryArt(s32 chapter, s32 index) {
    std::string name = GetChapterNameString(chapter, true);
    if (name.empty()) {
        return nullptr;
    }
    const UIGalleryArtData* art = GetUiTable<UIGalleryArtData>("wld::fld::data::s_UIGalleryArtData");
    if (art == nullptr) {
        return nullptr;
    }
    for (s32 n = 0; art->chapter != nullptr; art++) {
        if (name == art->chapter) {
            if (n == index) {
                return art;
            }
            n++;
        }
    }
    return nullptr;
}

// 0x71003e0450
s32 GetGalleryArtCount(s32 chapter) {
    std::string name = GetChapterNameString(chapter, true);
    if (name.empty()) {
        return 0;
    }
    const UIGalleryArtData* art = GetUiTable<UIGalleryArtData>("wld::fld::data::s_UIGalleryArtData");
    s32 count = 0;
    if (art != nullptr) {
        for (; art->chapter != nullptr; art++) {
            if (name == art->chapter) {
                count++;
            }
        }
    }
    return count;
}

// 0x71003e0650
const UIGallerySoundData* GetGallerySound(s32 chapter, bool arranged, s32 index) {
    std::string name = GetChapterNameString(chapter, true);
    if (name.empty()) {
        return nullptr;
    }
    const UIGallerySoundData* sound = GetUiTable<UIGallerySoundData>("wld::fld::data::s_UIGallerySoundData");
    if (sound == nullptr) {
        return nullptr;
    }
    for (s32 n = 0; sound->chapter != nullptr; sound++) {
        if (name == sound->chapter && (sound->arranged == arranged || sound->both)) {
            if (n == index) {
                return sound;
            }
            n++;
        }
    }
    return nullptr;
}

// 0x71003e0890
s32 GetGallerySoundCount(s32 chapter, bool arranged) {
    std::string name = GetChapterNameString(chapter, true);
    if (name.empty()) {
        return 0;
    }
    const UIGallerySoundData* sound = GetUiTable<UIGallerySoundData>("wld::fld::data::s_UIGallerySoundData");
    s32 count = 0;
    if (sound != nullptr) {
        for (; sound->chapter != nullptr; sound++) {
            if (name == sound->chapter && (sound->arranged == arranged || sound->both)) {
                count++;
            }
        }
    }
    return count;
}

// 0x71003e0ab0
void ClearStarpieceFlags() { ClearCollectFlags("wld::fld::data::s_UIStarpieceData"); }

// 0x71003e0b90
s32 GetStarpieceCount(s32 area) { return CountCollect("wld::fld::data::s_UIStarpieceData", area, false); }

// 0x71003e0e40
s32 GetStarpieceGotCount(s32 area) { return CountCollect("wld::fld::data::s_UIStarpieceData", area, true); }

// 0x71003e1110
bool IsStarpieceAllGot(s32 chapter) { return IsCollectAllGot("wld::fld::data::s_UIStarpieceData", chapter); }

// 0x71003e1340
void ClearShineFlags() { ClearCollectFlags("wld::fld::data::s_UIShineData"); }

// 0x71003e1420
s32 GetShineCount(s32 area) { return CountCollect("wld::fld::data::s_UIShineData", area, false); }

// 0x71003e16d0
s32 GetShineGotCount(s32 area) { return CountCollect("wld::fld::data::s_UIShineData", area, true); }

// 0x71003e19a0
bool IsShineAllGot(s32 chapter) { return IsCollectAllGot("wld::fld::data::s_UIShineData", chapter); }

// 0x71003e1bd0
bool IsAcMasterOpen(s32 index) {
    // Held as a void pointer and cast at the use: the null path then keeps its test of the entry.
    const void* entry = GetUiEntry<UIAcMasterData>("wld::fld::data::s_UIAcMasterData", index);
    const UIAcMasterData* data = static_cast<const UIAcMasterData*>(entry);
    if (data->event != nullptr) {
        as::string event(data->event);
        // FAKE: CompareNo never reads its object and main passes none (as in ui/hud.cpp's
        // CompareEvent): an object that is never set gives that.
        const pouch::GswEvent* gswEvent;
        s32 order = gswEvent->CompareNo(event.c_str());
        if (order != 0 && order != 1) {
            return false;
        }
    }
    if (data->flag != nullptr && !pouch::g_Switch->getGswf(data->flag)) {
        return false;
    }
    if (pouch::g_PouchData->level < data->level) {
        return false;
    }
    if (data->needMowz && !pouch::g_PouchData->party[PARTY_MOWZ].joined) {
        return false;
    }
    return true;
}

// The unit data of an enemy kind ("ENEMY_<unit>_BASIC_PARAM"), or null.
static const btl::data::UNITDATA* FindEnemyUnitData(const char* unit) {
    char unitName[64];
    sprintf(unitName, "ENEMY_%s_BASIC_PARAM", unit);
    if (btl::data::g_UnitDataTable.m_Sorted == nullptr) {
        return nullptr;
    }
    snd::fnd::StringFind<btl::data::UNITDATA>::SearchData** found =
        btl::data::g_UnitDataTable.SearchHash(unitName, snd::fnd::CalcCrc32(unitName, 0));
    if (found == nullptr) {
        return nullptr;
    }
    return (*found)->m_Data;
}

// 0x71003e1ef0
s32 GetMessageValue(const char* name, s32 kind, const char* sub) {
    switch (kind) {
    case 0: {
        // The enemy's HP, from its unit's data.
        const btl::data::EnemyData* enemy = btl::data::FindParamData(name, sub);
        if (enemy == nullptr) {
            return 0;
        }
        const btl::data::UNITDATA* unit = FindEnemyUnitData(enemy->m_Unit);
        if (unit == nullptr) {
            return 0;
        }
        return unit->m_MaxHp;
    }
    case 1: {
        const btl::data::EnemyData* enemy = btl::data::FindParamData(name, sub);
        return enemy != nullptr ? enemy->m_Attack : 0;
    }
    case 2: {
        const btl::data::EnemyData* enemy = btl::data::FindParamData(name, sub);
        return enemy != nullptr ? enemy->m_Defence : 0;
    }
    // The item whose description or tattle label is `name` (kind 6: the tattle label only). Main
    // searches the table in each case on its own.
    case 3: {
        const item::ItemData* table = GetItemTable();
        if (table == nullptr) {
            return 0;
        }
        s32 count = 0;
        for (const item::ItemData* entry = table; entry->id != nullptr; entry++) {
            count++;
        }
        for (s32 i = 0; i < count; i++) {
            const item::ItemData* items = GetItemTable();
            if (items == nullptr) {
                continue;
            }
            const item::ItemData& item = items[i];
            bool match = item.contentsLabel != nullptr && strcmp(item.contentsLabel, name) == 0;
            if (!match) {
                match = item.monosiriLabel != nullptr && strcmp(item.monosiriLabel, name) == 0;
            }
            if (!match) {
                continue;
            }
            return item.hpGain;
        }
        return 0;
    }
    case 4: {
        const item::ItemData* table = GetItemTable();
        if (table == nullptr) {
            return 0;
        }
        s32 count = 0;
        for (const item::ItemData* entry = table; entry->id != nullptr; entry++) {
            count++;
        }
        for (s32 i = 0; i < count; i++) {
            const item::ItemData* items = GetItemTable();
            if (items == nullptr) {
                continue;
            }
            const item::ItemData& item = items[i];
            bool match = item.contentsLabel != nullptr && strcmp(item.contentsLabel, name) == 0;
            if (!match) {
                match = item.monosiriLabel != nullptr && strcmp(item.monosiriLabel, name) == 0;
            }
            if (!match) {
                continue;
            }
            return item.fpGain;
        }
        return 0;
    }
    case 5: {
        const item::ItemData* table = GetItemTable();
        if (table == nullptr) {
            return 0;
        }
        s32 count = 0;
        for (const item::ItemData* entry = table; entry->id != nullptr; entry++) {
            count++;
        }
        for (s32 i = 0; i < count; i++) {
            const item::ItemData* items = GetItemTable();
            if (items == nullptr) {
                continue;
            }
            const item::ItemData& item = items[i];
            bool match = item.contentsLabel != nullptr && strcmp(item.contentsLabel, name) == 0;
            if (!match) {
                match = item.monosiriLabel != nullptr && strcmp(item.monosiriLabel, name) == 0;
            }
            if (!match) {
                continue;
            }
            if (item.weapon == nullptr || btl::data::g_WeaponTable.m_Sorted == nullptr) {
                return 0;
            }
            snd::fnd::StringFind<btl::data::WEAPON>::SearchData** found =
                btl::data::g_WeaponTable.SearchHash(item.weapon, snd::fnd::CalcCrc32(item.weapon, 0));
            if (found == nullptr || (*found)->m_Data == nullptr) {
                return 0;
            }
            return static_cast<s32>((*found)->m_Data->m_RawPower[0]);
        }
        return 0;
    }
    case 6: {
        const item::ItemData* table = GetItemTable();
        if (table == nullptr) {
            return 0;
        }
        s32 count = 0;
        for (const item::ItemData* entry = table; entry->id != nullptr; entry++) {
            count++;
        }
        for (s32 i = 0; i < count; i++) {
            const item::ItemData* items = GetItemTable();
            if (items == nullptr) {
                continue;
            }
            const item::ItemData& item = items[i];
            if (item.monosiriLabel == nullptr || strcmp(item.monosiriLabel, name) != 0) {
                continue;
            }
            if (item.weapon == nullptr) {
                return 0;
            }
            const btl::data::WEAPON* weapon = btl::data::GetWeapon(item.weapon);
            return weapon != nullptr ? weapon->m_ItemValue : 0;
        }
        return 0;
    }
    default:
        return 0;
    }
}

}  // namespace data
}  // namespace fld

namespace btl {
namespace data {

// 0x71003e1db0
const EnemyData* FindParamData(const char* id, const char* name) {
    s32 num = *static_cast<const s32*>(g_EnemyDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum"));
    if (name == nullptr || name[0] == '\0') {
        for (s32 i = 0; i < num; i++) {
            const EnemyData* table =
                static_cast<const EnemyData*>(g_EnemyDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
            if (table != nullptr && table[i].m_Id != nullptr && strcmp(table[i].m_Id, id) == 0) {
                return &table[i];
            }
        }
    } else {
        for (s32 i = 0; i < num; i++) {
            const EnemyData* table =
                static_cast<const EnemyData*>(g_EnemyDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
            if (table != nullptr && table[i].m_Unit != nullptr && strcmp(table[i].m_Unit, name) == 0) {
                return &table[i];
            }
        }
    }
    return nullptr;
}

}  // namespace data
}  // namespace btl
}  // namespace wld

namespace ui {
namespace hud {

// 0x71003e1ce0
void SetAcMasterFlag() {
    using wld::fld::data::UIAcMasterData;
    const UIAcMasterData* table = wld::fld::data::GetUiTable<UIAcMasterData>("wld::fld::data::s_UIAcMasterData");
    if (table == nullptr || table->name == nullptr) {
        return;
    }
    s64 count = wld::fld::data::CountEntries(table, &UIAcMasterData::name);
    for (s64 i = 0; i < count; i++) {
        const UIAcMasterData* entries = static_cast<const UIAcMasterData*>(
            g_Wld->m_UiData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_UIAcMasterData"));
        if (entries[i].flag != nullptr) {
            pouch::g_Switch->setGswf(entries[i].flag, true);
        }
    }
}

}  // namespace hud
}  // namespace ui
