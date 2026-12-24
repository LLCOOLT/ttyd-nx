// scene::scenes::B_Title: the title screen, a field map (sys_03) with a script that draws the title. It goes on to the
// file select, or to the demo when nobody presses a button.

#include "scene/scenes/b_title.h"

#include "as/context.h"
#include "as/manager.h"
#include "fs/manager.h"
#include "gfx/ldr_correction_filter.h"
#include "gfx/manager.h"
#include "msg/manager.h"
#include "pouch/pouch.h"
#include "save/manager.h"
#include "scene/manager.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "wld/cam/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"

namespace wld {
namespace btl {
namespace data {
void LoadResources(const char* group);
}  // namespace data
}  // namespace btl
}  // namespace wld

namespace scene {
namespace scenes {

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る",
    "A_Boot",
    "*ロードへ",
    "C_Load",
    "*マップチェンジへ",
    "D_GamePlay",
};

SceneEntry s_Entry = {"B_Title", B_Title::Create, s_Menu, 3, 4};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

/** Creates the scene under the scene manager. */
Scene* B_Title::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<B_Title>(name, 0x32, manager);
}

/** The steps of exec (Scene::m_Step). */
enum TitleStep : s32 {
    TITLE_STEP_START = 0,
    TITLE_STEP_LOAD = 1,         // starts the game and loads the title event script
    TITLE_STEP_WAIT_LOAD = 2,    // waits for it and the messages, then sets up sys_03
    TITLE_STEP_WAIT_RES = 3,     // waits for the resource lists, then starts the field
    TITLE_STEP_RUN = 4,          // places Mario and runs "void title::start()"
    TITLE_STEP_TITLE = 5,        // the title script runs
    TITLE_STEP_TO_LOAD = 6,      // "void title::to_load()" runs
    TITLE_STEP_END_FIELD = 9,    // ends the field
    TITLE_STEP_WAIT_END = 10,    // waits for it, then picks the next scene
    TITLE_STEP_DEMO = 11,        // the title timed out: ends the field for the demo
    TITLE_STEP_DEMO_WAIT = 12,   // waits for delayed graphics, then starts D_GamePlay
};

/** Whether the script context of `thread` still runs. */
static bool IsRunning(const ScriptThread& thread) {
    // FAKE: the thread is read as an as::ContextHandle, which has its layout.
    as::Context* context = reinterpret_cast<const as::ContextHandle&>(thread).get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** Whether the context called `name` runs. */
// FAKE: an invented function, only for the place of its handle on the stack.
static inline bool IsContextRunning(const char* name) {
    as::ContextHandle context = as::g_Manager->findContext(name);
    return context.get() != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** Steps the title: loads the title event, runs its script, then the load or the demo. */
bool B_Title::exec() {
    switch (m_Step) {
    case TITLE_STEP_START:
        m_Step = TITLE_STEP_LOAD;
        return true;
    case TITLE_STEP_LOAD: {
        g_Wld->startGame();
        // The title event's script, which stays with the common resources.
        wld::res::PushCategory(wld::res::RES_CATEGORY_COMMON);
        wld::res::g_ResManager->load<wld::res::ResScript>("contents:/script/wld/fld/evt/evt_title.bin",
                                                          false, true);
        wld::res::g_ResManager->popCategory();
        wld::res::PushCategory(RES_CATEGORY_SCENE);
        wld::btl::data::LoadResources("Title");
        msg::g_Manager->loadMapSlot("dmo");
        m_Step = TITLE_STEP_WAIT_LOAD;
        return true;
    }
    case TITLE_STEP_WAIT_LOAD: {
        if (!wld::res::g_ResManager->isLoaded() || !save::g_Manager->m_Storage->m_Tasks->isIdle()) {
            return true;
        }
        wld::fld::g_Manager->m_SceneMap = true;
        wld::fld::g_Manager->enterMap("sys_03", nullptr);
        wld::fld::g_Manager->loadScripts();
        wld::fld::g_Manager->loadModels();
        wld::fld::g_Manager->m_StateManager->change(wld::fld::STATE_IDLE);
        if (gfx::LdrCorrectionFilter* filter =
                gfx::g_Manager->m_Renderer->find<gfx::LdrCorrectionFilter>("LdrCorrectionFilter")) {
            filter->m_Level = 0;
        }
        m_Step = TITLE_STEP_WAIT_RES;
        return true;
    }
    case TITLE_STEP_WAIT_RES:
        for (wld::res::Res& res : wld::res::g_ResManager->m_Lists[wld::res::RES_CATEGORY_MAP_SCRIPT]) {
            if (!res.isLoaded()) {
                return true;
            }
        }
        for (wld::res::Res& res : wld::res::g_ResManager->m_Lists[RES_CATEGORY_SCENE]) {
            if (!res.isLoaded()) {
                return true;
            }
        }
        wld::fld::g_Manager->setupMap();
        m_Step = TITLE_STEP_RUN;
        return true;
    case TITLE_STEP_RUN: {
        if (wld::fld::g_Manager->isMapLoading()) {
            return true;
        }
        wld::fld::g_Manager->disposMap();
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        mario->setPos(0.0f, 0.0f, 0.0f);
        wld::fld::g_Manager->m_PlayerManager->find("mario")->hide();
        snd::slot::SetVolume("SE_Group", 1.0f, 100.0f);
        if (!IsContextRunning("title_bgm_ctrl")) {
            as::g_Manager->createNamedContext("title_bgm_ctrl", as::ScriptHandle(), "void title::bgm_control()", 0,
                                              wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
        }
        {
            as::ContextHandle context =
                as::g_Manager->createNamedContext("title", as::ScriptHandle(), "void title::start()",
                                                  0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
            m_Thread.serial = context.m_Serial;
            m_Thread.index = context.m_Index;
            m_Thread.object = context.get();
        }
        fs::g_Manager->preLoad("dmo_00", true, false, false);
        for (s32 i = 0; i <= g_Wld->m_CamManager->m_Level; i++) {
            g_Wld->m_CamManager->m_States[i]->m_Listener.m_Disable = false;
        }
        m_Step = TITLE_STEP_TITLE;
        // fallthrough
    }
    case TITLE_STEP_TITLE:
        if (IsRunning(m_Thread)) {
            return true;
        }
        {
            TitleStep next = TITLE_STEP_DEMO;
            if (pouch::g_PouchData->titleSeq != 1) {
                as::ContextHandle context = as::g_Manager->createNamedContext(
                    "title", as::ScriptHandle(), "void title::to_load()", 0, wld::fld::RUN_CTRL_SYSTEM,
                    as::CONTEXT_MAIN_THREAD);
                m_Thread.serial = context.m_Serial;
                m_Thread.index = context.m_Index;
                m_Thread.object = context.get();
                next = TITLE_STEP_TO_LOAD;
            }
            m_Step = next;
        }
        return true;
    case TITLE_STEP_TO_LOAD:
        if (IsRunning(m_Thread)) {
            return true;
        }
        m_Step = TITLE_STEP_END_FIELD;
        // fallthrough
    case TITLE_STEP_END_FIELD:
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        wld::fld::g_Manager->m_SceneMap = false;
        m_Step = TITLE_STEP_WAIT_END;
        return true;
    case TITLE_STEP_WAIT_END:
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return true;
        }
        m_Manager->m_NextLabel = "*ロードへ";
        m_Manager->m_ChangeRequest = true;
        return false;
    case TITLE_STEP_DEMO:
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        wld::fld::g_Manager->m_SceneMap = false;
        m_Step = TITLE_STEP_DEMO_WAIT;
        return true;
    case TITLE_STEP_DEMO_WAIT:
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            return true;
        }
        as::g_Manager->stopScripts(false);
        // The title timed out: the demo through the "demo_title" link of dmo_00.
        m_Manager->m_Params->set("mapId", "dmo_00");
        m_Manager->m_Params->set("linkId", "demo_title");
        m_Manager->m_NextLabel = "*マップチェンジへ";
        m_Manager->m_ChangeRequest = true;
        return false;
    default:
        return true;
    }
}

/** Removes the title's messages and files and puts the volumes of the sounds back. */
B_Title::~B_Title() {
    msg::g_Manager->deleteMessages();
    msg::g_Manager->releaseMapSlot();
    wld::res::g_ResManager->unloadCategory(RES_CATEGORY_SCENE, false);
    wld::res::g_ResManager->popCategory();
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
}

}  // namespace scenes
}  // namespace scene
