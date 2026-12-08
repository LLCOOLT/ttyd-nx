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
    "起動メニューに戻る", "A_Boot",
    "*ロードへ", "C_Load",
    "*マップチェンジへ", "D_GamePlay",
};

SceneEntry s_Entry = {"B_Title", B_Title::Create, s_Menu, 3, 4};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

Scene* B_Title::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<B_Title>(name, 0x32, manager);
}

// The steps of exec (Scene::m_Step).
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

// Whether the script context of `thread` still runs.
static bool IsRunning(const ScriptThread& thread) {
    as::Context* context = as::ContextHandle::Find(thread.index, thread.serial);
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

static inline void RunScript(ScriptThread& thread, const char* name, const char* decl) {
    as::ContextHandle context = as::g_Manager->createNamedContext(name, as::ScriptHandle(), decl, 0, 0x8000, 2);
    thread.serial = context.m_Serial;
    thread.index = context.m_Index;
    thread.object = context.get();
}

// 0x71003fcc34
bool B_Title::exec() {
    switch (m_Step) {
    case TITLE_STEP_START:
        m_Step = TITLE_STEP_LOAD;
        return true;
    case TITLE_STEP_LOAD: {
        g_Wld->startGame();
        // The title event's script, loaded in category 8 with both script flags.
        wld::res::PushCategory(8);
        bool flag1 = false;
        bool flag2 = true;
        wld::res::ResHandle script = wld::res::g_ResManager->load<wld::res::ResScript>("contents:/script/wld/fld/evt/evt_title.bin",
                                                                      flag1, flag2);
        wld::res::g_ResManager->popCategory();
        wld::res::PushCategory(5);
        wld::btl::data::LoadResources("Title");
        msg::g_Manager->loadMapSlot("dmo");
        m_Step = TITLE_STEP_WAIT_LOAD;
        return true;
    }
    case TITLE_STEP_WAIT_LOAD: {
        if (!wld::res::g_ResManager->isLoaded() || !save::g_Manager->m_Storage->m_Tasks->isIdle()) {
            return true;
        }
        wld::fld::Manager* field = wld::fld::g_Manager;
        field->m_SceneMap = true;
        field->enterMap("sys_03", nullptr);
        field->loadScripts();
        field->loadModels();
        field->m_StateManager->change(wld::fld::STATE_ENTER_FIELD);
        if (gfx::LdrCorrectionFilter* filter =
                gfx::g_Manager->m_Renderer->find<gfx::LdrCorrectionFilter>("LdrCorrectionFilter")) {
            filter->m_Level = 0;
        }
        m_Step = TITLE_STEP_WAIT_RES;
        return true;
    }
    case TITLE_STEP_WAIT_RES:
        for (wld::res::Res& res : wld::res::g_ResManager->m_Lists[6]) {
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
        if (wld::fld::g_Manager->isMapReady()) {
            return true;
        }
        wld::fld::g_Manager->disposMap();
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        mario->setPos(0.0f, 0.0f, 0.0f);
        wld::fld::g_Manager->m_PlayerManager->find("mario")->hide();
        snd::slot::SetVolume("SE_Group", 1.0f, 100.0f);
        as::ContextHandle bgmCtrl = as::g_Manager->findContext("title_bgm_ctrl");
        if (bgmCtrl.get() == nullptr || bgmCtrl->m_State != as::Context::STATE_RUNNING) {
            as::g_Manager->createNamedContext("title_bgm_ctrl", as::ScriptHandle(), "void title::bgm_control()", 0,
                                              0x8000, 2);
        }
        RunScript(m_Thread, "title", "void title::start()");
        fs::g_Manager->preLoad("dmo_00", true, false, false);
        u8* gfxObj = reinterpret_cast<u8*>(g_Wld->m_GfxObj);
        s32 modelCount = *reinterpret_cast<const s32*>(gfxObj + 0x2d4);
        if (modelCount >= 0) {
            u8* const* models = *reinterpret_cast<u8* const* const*>(gfxObj + 0x238);
            for (s32 i = 0; i <= modelCount; i++) {
                models[i][0x610] = 0;
            }
        }
        m_Step = TITLE_STEP_TITLE;
        // fallthrough
    }
    case TITLE_STEP_TITLE:
        if (IsRunning(m_Thread)) {
            return true;
        }
        if (pouch::g_PouchData->titleSeq == 1) {
            m_Step = TITLE_STEP_DEMO;
            return true;
        }
        RunScript(m_Thread, "title", "void title::to_load()");
        m_Step = TITLE_STEP_TO_LOAD;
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
        if (pouch::g_PouchData->titleSeq != 1) {
            m_Manager->m_NextLabel = "C_Load";
            m_Manager->m_LabelSet = true;
            return false;
        }
        return true;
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
        m_Manager->m_NextLabel = "D_GamePlay";
        m_Manager->m_LabelSet = true;
        return false;
    default:
        return true;
    }
}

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
