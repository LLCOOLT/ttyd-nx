// scene::scenes::D_GamePlay: the game itself. The scene starts the field on a map and stays until the field asks to
// leave; the field manager runs everything in between, battles included.

#include "scene/scenes/d_game_play.h"

#include <string.h>

#include "as/manager.h"
#include "as/script.h"
#include "fade/fade.h"
#include "gfx/manager.h"
#include "msg/manager.h"
#include "pouch/pouch.h"
#include "snd/bgm.h"
#include "snd/custom_bgm.h"
#include "snd/snd.h"
#include "sys/time/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/state.h"
#include "wld/gfx_obj.h"
#include "wld/cam/manager.h"
#include "wld/manager.h"
#include "scene/manager.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"

namespace scene {
namespace scenes {

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る",
    "A_Boot",
    "*タイトル",
    "B_Title",
    "*スタッフクレジット",
    "E_StaffCredit",
    "*ゲームオーバー",
    "F_GameOver",
    "再入場（デバッグ時の使用禁止）",
    "<restart>",
};

SceneEntry s_Entry = {"D_GamePlay", D_GamePlay::Create, s_Menu, 5, 5};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

char g_MapId[0x100];
char g_LinkId[0x100];

/** Takes the map and the entrance to start at from the scene parameters ("aaa_00" if there are none). */
D_GamePlay::D_GamePlay(Manager* manager) : Scene(manager) {
    // FAKE: the base constructor has cleared the step already; the original stores it twice.
    m_Step = STEP_INIT;
    const char* mapId = manager->m_Params->get("mapId");
    const char* linkId = m_Manager->m_Params->get("linkId");
    if (mapId == nullptr || mapId[0] == '\0') {
        m_Manager->m_Params->set("mapId", "aaa_00");
        m_Manager->m_Params->set("linkId", "");
        mapId = m_Manager->m_Params->get("mapId");
        linkId = m_Manager->m_Params->get("linkId");
    } else if (linkId == nullptr || linkId[0] == '\0') {
        m_Manager->m_Params->set("linkId", "");
        linkId = m_Manager->m_Params->get("linkId");
    }
    strcpy(g_MapId, mapId);
    strcpy(g_LinkId, linkId);
    snd::GogoS* gogo = snd::g_GogoS;
    gogo->m_MasterVolume =
        pouch::g_PouchData->requestSide == pouch::SIDE_PEACH ? snd::data::GetDefineData("SND_VOLUME_PEACH")->value.f
                                                             : 1.0f;
}

/** Ends the game, unless the game over has done so. */
D_GamePlay::~D_GamePlay() {
    msg::g_Manager->deleteMessages();
    wld::Manager* world;
    if (!wld::fld::g_Manager->m_GameOverEnd && (world = g_Wld)->m_InGame) {
        snd::se::StopAll(snd::Fade(0.0f));
        pouch::g_PouchData->cameraShake[0] = 2;
        if (world->m_CamManager != nullptr) {
            delete world->m_CamManager;
            world->m_CamManager = nullptr;
        }
        world->m_GfxObj->finalize();
        sys::time::Timer& timer = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE];
        if (timer.m_IsPaused) {
            timer.m_IsPaused = false;
        }
        world->m_InGame = false;
    }
    wld::fld::g_Manager->m_GameOverEnd = false;
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
    snd::g_GogoS->m_BGM->Clear(500.0f);
    snd::g_GogoS->m_MasterVolume = 1.0f;
}

/** Whether every script is built (the build thread sets a script's state once it is). */
static inline bool ScriptsBuilt() {
    as::Manager* manager = as::g_Manager;
    manager->m_ScriptMutex.Lock();
    for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
        if (script->m_BuildState <= 0) {
            manager->m_ScriptMutex.Unlock();
            return false;
        }
    }
    manager->m_ScriptMutex.Unlock();
    return true;
}

/**
 * Starts the game, waits for the field to ask to leave, ends the game and moves on to the game over, the
 * title or the staff credits.
 */
bool D_GamePlay::exec() {
    switch (m_Step) {
    case STEP_INIT:
        m_Step = STEP_START;
        break;
    case STEP_START:
        g_Wld->startGame();
        wld::fld::g_Manager->enterMap(g_MapId, g_LinkId[0] != '\0' ? g_LinkId : nullptr);
        m_Step = STEP_PLAY;
        break;
    case STEP_PLAY: {
        wld::fld::Manager* field = wld::fld::g_Manager;
        if (field->m_ExitRequest || field->m_GameOverEnd) {
            m_Step = STEP_END;
            // FAKE: volatile reads, here and in the test inside: the original reads both flags twice, although the
            // second test can't succeed.
        } else if (*reinterpret_cast<const volatile bool*>(&field->m_ReturnTitle) ||
                   *reinterpret_cast<const volatile bool*>(&field->m_ReturnStaffCredit)) {
            if (!*reinterpret_cast<const volatile bool*>(&field->m_ReturnTitle) &&
                !*reinterpret_cast<const volatile bool*>(&field->m_ReturnStaffCredit)) {
                fade::g_Manager->runOrNext(fade::CH_Field, "black_out", 200, math::Vec3());
            }
            m_Step = STEP_END;
        }
        break;
    }
    case STEP_END: {
        sys::time::Timer& timer = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE];
        if (timer.m_IsPaused) {
            timer.m_IsPaused = false;
        }
        if (!wld::fld::g_Manager->m_ExitRequest && !wld::fld::g_Manager->m_GameOverEnd &&
            !wld::fld::g_Manager->m_ReturnTitle && !wld::fld::g_Manager->m_ReturnStaffCredit) {
            fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
            if (fade != nullptr && !fade->isEnd()) {
                break;
            }
        }
        as::g_Manager->m_DiscardTime = 0;
        wld::fld::Manager* field = wld::fld::g_Manager;
        if (field->isBattle()) {
            field->m_InBattle = false;
            field->m_NpcManager->m_BattleEntries.clear();
            wld::fld::g_IsInBattle = false;
            wld::fld::EndBattle();
            pouch::g_PouchData->battleEntryFlag = false;
        }
        m_Step++;
        break;
    }
    case STEP_EXIT_MAP:
        if (!ScriptsBuilt() || !gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            break;
        }
        wld::fld::g_Manager->exitMap();
        m_Step++;
        break;
    case STEP_NEXT: {
        if (!ScriptsBuilt() || !gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            break;
        }
        wld::fld::Manager* field = wld::fld::g_Manager;
        if (field->m_GameOverEnd) {
            m_Step = STEP_GAME_OVER;
        } else if (field->m_ReturnTitle) {
            m_Step = STEP_TITLE;
            field->m_ReturnTitle = false;
        } else if (field->m_ReturnStaffCredit) {
            m_Step = STEP_STAFF_CREDIT;
            field->m_ReturnStaffCredit = false;
        } else {
            m_Step = STEP_RESTART;
        }
        break;
    }
    case STEP_GAME_OVER:
        m_Manager->m_NextLabel = "*ゲームオーバー";
        m_Manager->m_ChangeRequest = true;
        return false;
    case STEP_TITLE:
        m_Manager->m_NextLabel = "*タイトル";
        m_Manager->m_ChangeRequest = true;
        return false;
    case STEP_STAFF_CREDIT:
        m_Manager->m_NextLabel = "*スタッフクレジット";
        m_Manager->m_ChangeRequest = true;
        return false;
    }
    return true;
}

/** Creates the scene under the scene manager. */
Scene* D_GamePlay::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<D_GamePlay>(name, 0x32, manager);
}

}  // namespace scenes
}  // namespace scene
