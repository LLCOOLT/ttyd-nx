#include "scene/scenes/b_title.h"

#include "as/context.h"
#include "msg/manager.h"
#include "pouch/pouch.h"
#include "scene/manager.h"
#include "wld/manager.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "wld/res/manager.h"
#include "wld/res/res_script.h"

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
    TITLE_STEP_DEMO = 11,        // the title timed out: the demo
};

// Whether the script context of `thread` still runs.
static bool IsRunning(const ScriptThread& thread) {
    as::Context* context = as::ContextHandle::Find(thread.index, thread.serial);
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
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
        // TODO: 0x71004e25f0("Title") and 0x7100289788 on 0x7100f0c3b0 with "dmo".
        m_Step = TITLE_STEP_WAIT_LOAD;
        return true;
    }
    case TITLE_STEP_WAIT_LOAD:
        if (!wld::res::g_ResManager->isLoaded()) {
            return true;
        }
        // TODO: waits for the three ready flags of the message data (0x7100f0c848, +0x28:
        // +0x260, +0x2a0, +0x2e0); then sets the field manager's flag at +0xc, loads "sys_03"
        // in it (0x71003e3d3c, 0x71003e80d8, 0x71003e9d80), starts its state machine and turns
        // off the "LdrCorrectionFilter" of the renderer's list (+0x6e0 of the filter).
        m_Step = TITLE_STEP_WAIT_RES;
        return true;
    case TITLE_STEP_WAIT_RES:
        // TODO: waits until every resource of the two lists at +0x58 and +0x68 of the
        // resource manager reports loaded (slot 6), then starts the field (0x71003ecc08).
        m_Step = TITLE_STEP_RUN;
        return true;
    case TITLE_STEP_RUN:
        // TODO: waits while 0x71003ed384 is busy, then 0x71003ed570; places "mario" at the
        // origin (slots 22 and 18), sets the "SE_Group" volume to 1 over 100, and starts the
        // "title_bgm_ctrl" thread ("void title::bgm_control()") unless it runs.
        // TODO: m_Thread = the "title" thread running "void title::start()".
        // TODO: loads the dmo_00 messages (0x7100304a78) and clears +0x610 of each of the
        // field camera's road nodes.
        m_Step = TITLE_STEP_TITLE;
        // fallthrough
    case TITLE_STEP_TITLE:
        if (IsRunning(m_Thread)) {
            return true;
        }
        if (pouch::g_PouchData->titleSeq == 1) {
            m_Step = TITLE_STEP_DEMO;
            return true;
        }
        // TODO: m_Thread = the "title" thread running "void title::to_load()".
        m_Step = TITLE_STEP_TO_LOAD;
        return true;
    case TITLE_STEP_TO_LOAD:
        if (IsRunning(m_Thread)) {
            return true;
        }
        m_Step = TITLE_STEP_END_FIELD;
        // fallthrough
    case TITLE_STEP_END_FIELD:
        // TODO: ends the field (0x71003e7120, 0x71003e6b78) and clears its flag at +0xc.
        m_Step = TITLE_STEP_WAIT_END;
        return true;
    case TITLE_STEP_WAIT_END:
        // TODO: waits for gfx's pending object at +0x7430, then chooses the next scene.
        if (pouch::g_PouchData->titleSeq != 1) {
            m_Manager->m_NextLabel = "C_Load";
            m_Manager->m_LabelSet = true;
            return false;
        }
        // fallthrough
    case TITLE_STEP_DEMO:
    default:
        // The title timed out: the demo through the "demo_title" link of dmo_00.
        m_Manager->m_Params->set("mapId", "dmo_00");
        m_Manager->m_Params->set("linkId", "demo_title");
        m_Manager->m_NextLabel = "D_GamePlay";
        m_Manager->m_LabelSet = true;
        return false;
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
