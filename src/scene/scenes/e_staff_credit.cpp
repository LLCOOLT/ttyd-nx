// scene::scenes::E_StaffCredit: the staff credits, run by the script of the map end_00.

#include "scene/scenes/e_staff_credit.h"

#include <algorithm>
#include <cstring>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "eft/data.h"
#include "eft/manager.h"
#include "eft/resource.h"
#include "fade/fade.h"
#include "fs/manager.h"
#include "gfx/manager.h"
#include "msg/manager.h"
#include "save/manager.h"
#include "snd/slot.h"
#include "wld/cam/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/state.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "scene/manager.h"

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

// The ending's script, which exec() runs the credits from.
as::ScriptHandle s_ScriptHandle;

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る",
    "A_Boot",
    "*タイトル",
    "B_Title",
};

SceneEntry s_Entry = {"E_StaffCredit", E_StaffCredit::Create, s_Menu, 2, 4};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

/** Creates the scene under the scene manager. */
Scene* E_StaffCredit::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<E_StaffCredit>(name, 0x32, manager);
}

/** Removes the credits' messages and files and puts the volumes of the sounds back. */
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

/** The steps of exec(). */
enum {
    STEP_START = 0,
    STEP_LOAD = 1,       // loads the credits' messages and the ending's script
    STEP_WAIT_LOAD = 2,  // enters end_00 once the resources are in
    STEP_WAIT_RES = 3,   // sets the map up once everything it loads is in
    STEP_RUN = 4,        // places the map and runs "void start()"
    STEP_START_RUNS = 5, // until that is done, then runs the credits
    STEP_MAIN_RUNS = 6,  // "void end_00::enter_staff_credit()" runs
    STEP_EXIT_RUNS = 9,  // "void exit()" runs, then the field ends
    STEP_WAIT_END = 10,  // waits for the field to be gone, then goes to the title
};

/** Whether the script context of `thread` still runs. */
bool IsRunning(const ScriptThread& thread) {
    // FAKE: the thread is read as an as::ContextHandle, which has its layout.
    as::Context* context = reinterpret_cast<const as::ContextHandle&>(thread).get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** Runs `decl` of the ending's script in the context `name`. */
void RunScript(ScriptThread& thread, const char* name, const char* decl) {
    as::ContextHandle context = as::g_Manager->createNamedContext(name, s_ScriptHandle, decl,
                                                                  0, wld::fld::RUN_CTRL_SYSTEM, as::CONTEXT_MAIN_THREAD);
    thread.serial = context.m_Serial;
    thread.index = context.m_Index;
    thread.object = context.get();
}

}  // namespace

/** Loads end_00 and runs the credits from its script, then goes to the title. */
bool E_StaffCredit::exec() {
    switch (m_Step) {
    case STEP_START:
        m_Step = STEP_LOAD;
        return true;
    case STEP_LOAD: {
        g_Wld->startStaffCredit();
        wld::res::PushCategory(RES_CATEGORY_SCENE);
        wld::btl::data::LoadResources("StaffCredit");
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
        if (!save::g_Manager->m_Storage->m_Tasks->isIdle()) {
            return true;
        }
        wld::fld::g_Manager->m_SceneMap = true;
        wld::fld::g_Manager->enterMap("end_00", nullptr);
        wld::fld::g_Manager->loadScripts();
        wld::fld::g_Manager->loadModels();
        wld::fld::g_Manager->m_StateManager->change(wld::fld::STATE_IDLE);
        gfx::g_Manager->m_TextureLibrary->loadDispos(4, "contents:/graphics/textures/dispos/end_00.bntx");
        gfx::g_Manager->m_TextureLibrary->loadDispos(5, "contents:/graphics/textures/dispos/end_00.detail.bntx");
        eft::ResourceManager* eftRes = eft::g_Manager->m_Resources;
        for (s32 i = 0; i < eft::ResourceManager::RESIDENT_MAX; i++) {
            if (eftRes->m_ResidentIndices[i] < 0) {
                eft::DataTable* data = eftRes->m_Manager->m_DataTable;
                s32 index = -1;
                const char* const* categories = static_cast<const char* const*>(data->m_Categories);
                for (u32 j = 0; static_cast<s32>(j) < static_cast<s32>(data->m_CategoryCount); j++) {
                    if (std::strcmp(categories[j], "end") == 0) {
                        index = j;
                        break;
                    }
                }
                if (index >= 0) {
                    eft::Resource* resource = eftRes->find(index);
                    if (resource == nullptr || resource->m_IsReleasable) {
                        eftRes->m_ResidentIndices[i] = index;
                        eftRes->load("end");
                    }
                }
                break;
            }
        }
        m_Step = STEP_WAIT_RES;
        return true;
    }
    case STEP_WAIT_RES: {
        for (const wld::res::Res& res : wld::res::g_ResManager->m_Lists[wld::res::RES_CATEGORY_MAP_SCRIPT]) {
            if (!res.isLoaded()) {
                return true;
            }
        }
        for (const wld::res::Res& res : wld::res::g_ResManager->m_Lists[wld::res::RES_CATEGORY_MAP]) {
            if (!res.isLoaded()) {
                return true;
            }
        }
        {
            const std::vector<gfx::TextureLibrary::Entry>& list = gfx::g_Manager->m_TextureLibrary->m_DisposEntries;
            if (!std::all_of(list.begin(), list.end(),
                             [](const gfx::TextureLibrary::Entry& e) { return e.m_IsLoaded; })) {
                return true;
            }
        }
        if (!eft::g_Manager->m_Resources->m_Pending.empty()) {
            return true;
        }
        wld::fld::g_Manager->setupMap();
        m_Step = STEP_RUN;
        return true;
    }
    case STEP_RUN: {
        if (wld::fld::g_Manager->isMapLoading()) {
            return true;
        }
        wld::fld::g_Manager->disposMap();
        as::g_Manager->m_FullGarbageCollect = true;
        wld::fld::g_Manager->m_PlayerManager->find("mario")->setPos(0.0f, 0.0f, 0.0f);
        wld::fld::g_Manager->m_PlayerManager->find("mario")->hide();
        snd::slot::SetVolume("SE_Group", 1.0f, 100.0f);
        RunScript(m_Thread, "staff_credit", "void start()");
        for (s32 i = 0; i <= g_Wld->m_CamManager->m_Level; i++) {
            g_Wld->m_CamManager->m_States[i]->m_Listener.m_Disable = false;
        }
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
        // Kept (possibly original): __builtin_expect: a hint that the resources are mostly in by now.
        if (gfx::g_Manager->m_DelayQueue.m_List.empty() && __builtin_expect(wld::res::g_ResManager->isLoaded(), 1)) {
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
