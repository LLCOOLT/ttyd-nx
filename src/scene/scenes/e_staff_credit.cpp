#include "scene/scenes/e_staff_credit.h"

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "fade/fade.h"
#include "fs/manager.h"
#include "gfx/manager.h"
#include "msg/manager.h"
#include "snd/slot.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/manager.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "scene/manager.h"

namespace scene {
namespace scenes {

namespace {

// The ending's script, which exec() runs the credits from (0x7102601300).
as::ScriptHandle s_ScriptHandle;

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトル", "B_Title",
};

SceneEntry s_Entry = {"E_StaffCredit", E_StaffCredit::Create, s_Menu, 2, 4};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

Scene* E_StaffCredit::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<E_StaffCredit>(name, 0x32, manager);
}

E_StaffCredit::~E_StaffCredit() {
    msg::g_Manager->deleteMessages();
    msg::g_Manager->releaseMapSlot();
    wld::res::g_ResManager->unloadCategory(RES_CATEGORY_SCENE, false);
    wld::res::g_ResManager->popCategory();
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
    nn::oe::SetUserInactivityDetectionTimeExtended(false);
}

namespace {

// The steps of exec().
enum {
    STEP_START = 0,
    STEP_LOAD = 1,       // loads the credits' messages and the ending's script
    STEP_WAIT_LOAD = 2,  // enters end_00 once the resources are in
    STEP_WAIT_RES = 3,   // sets the map up once everything it loads is in
    STEP_RUN = 4,        // places the map and runs "void start()"
    STEP_START_RUNS = 5,
    STEP_MAIN_RUNS = 6,  // "void end_00::enter_staff_credit()" runs
    STEP_EXIT_RUNS = 9,  // "void exit()" runs, then the field ends
    STEP_WAIT_END = 10,  // waits for the field to be gone, then goes to the title
};

// Whether the script context of `thread` still runs.
bool IsRunning(const ScriptThread& thread) {
    as::Context* context = as::ContextHandle::Find(thread.index, thread.serial);
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

// Runs `decl` of the ending's script in the context `name`.
void RunScript(ScriptThread& thread, const char* name, const char* decl) {
    as::ContextHandle context = as::g_Manager->createNamedContext(name, s_ScriptHandle, decl, 0, 0x8000, 2);
    thread.serial = context.m_Serial;
    thread.index = context.m_Index;
    thread.object = context.get();
}

}  // namespace

// 0x71008c55d8
bool E_StaffCredit::exec() {
    switch (m_Step) {
    case STEP_START:
        m_Step = STEP_LOAD;
        return true;
    case STEP_LOAD: {
        g_Wld->startStaffCredit();
        wld::res::PushCategory(RES_CATEGORY_SCENE);
        // TODO: 0x71004e25f0 (not named) with "StaffCredit".
        msg::g_Manager->loadMapSlot("staffcredit");
        fade::g_Manager->clear(0);
        fade::g_Manager->runOrNext(1, "black_out", 0, math::Vec3());
        static const char* const SCRIPT = "contents:/script/wld/fld/map/end/end_00.bin";
        if (fs::g_Manager->exists(SCRIPT)) {
            s_ScriptHandle = as::g_Manager->loadPrecompiledScript(SCRIPT, false, false);
            as::g_Manager->buildScript(s_ScriptHandle, true);
        }
        m_Step = STEP_WAIT_LOAD;
        return true;
    }
    case STEP_WAIT_LOAD: {
        if (!wld::res::g_ResManager->isLoaded()) {
            return true;
        }
        // TODO: waits for the three ready flags of the message data (0x7100f0c848, +8, +0x28:
        // +0x260, +0x2a0, +0x2e0).
        wld::fld::Manager* field = wld::fld::g_Manager;
        field->m_SceneMap = true;
        field->enterMap("end_00", nullptr);
        field->loadScripts();
        field->loadModels();
        // TODO: starts the field's state machine (+0x10: its state at +0x20 is replaced by the
        // first of its list unless it is state 1 already; then slot 2 of the new state and the
        // flag at +0x28).
        gfx::g_Manager->m_TextureLibrary->loadDispos(4, "contents:/graphics/textures/dispos/end_00.bntx");
        gfx::g_Manager->m_TextureLibrary->loadDispos(5, "contents:/graphics/textures/dispos/end_00.detail.bntx");
        // TODO: finds a free slot of the effect resources (0x7100f0c0e8, +0x70: s32 pairs from
        // +0x48 up to +0x100) and, unless the "end" resource is in already, loads it there
        // (eft::ResourceManager::load "end").
        m_Step = STEP_WAIT_RES;
        return true;
    }
    case STEP_WAIT_RES:
        // TODO: waits until every loader of the two lists at +0x58 and +0x68 of the resource
        // manager reports done (slot 6), every texture of the library at +0x38 (0x30 bytes each,
        // the flag at +0x2c) is in, and the effect resources' pending list (+0x18) is empty.
        wld::fld::g_Manager->setupMap();
        m_Step = STEP_RUN;
        return true;
    case STEP_RUN: {
        if (wld::fld::g_Manager->isMapReady()) {
            return true;
        }
        wld::fld::g_Manager->disposMap();
        as::g_Manager->m_FullGarbageCollect = true;
        wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
        // TODO: slots 22 and 18 of the player (0xb0 with 0, 0, 0; then 0x90): places Mario at
        // the origin.
        (void)mario;
        snd::slot::SetVolume("SE_Group", 1.0f, 100.0f);
        RunScript(m_Thread, "staff_credit", "void start()");
        // TODO: clears +0x610 of each of the field camera's road nodes (g_Wld +0x30: +0x238,
        // up to the count at +0x2d4).
        m_Step = STEP_START_RUNS;
    }
        // fallthrough
    case STEP_START_RUNS:
        if (IsRunning(m_Thread)) {
            return true;
        }
        RunScript(m_Thread, "staff_credit_main", "void end_00::enter_staff_credit()");
        m_Step = STEP_MAIN_RUNS;
        // fallthrough
    case STEP_MAIN_RUNS:
        if (IsRunning(m_Thread)) {
            return true;
        }
        RunScript(m_Thread, "staff_credit_exit", "void exit()");
        m_Step = STEP_EXIT_RUNS;
        return true;
    case STEP_EXIT_RUNS:
        if (IsRunning(m_Thread)) {
            return true;
        }
        as::g_Manager->stopScripts(false);
        wld::fld::g_Manager->releaseMap();
        wld::fld::g_Manager->exitMap();
        wld::fld::g_Manager->m_SceneMap = false;
        wld::res::g_ResManager->loadCommon();
        m_Step = STEP_WAIT_END;
        return true;
    case STEP_WAIT_END:
        if (gfx::g_Manager->m_DelayQueue.m_List.empty() && wld::res::g_ResManager->isLoaded()) {
            fade::g_Manager->clear(0);
            m_Manager->m_NextLabel = "*タイトル";
            m_Manager->m_ChangeRequest = true;
            return false;
        }
        return true;
    default:
        return true;
    }
}

}  // namespace scenes
}  // namespace scene
