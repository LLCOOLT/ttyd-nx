// scene::scenes::A_Boot: the scene the game starts with, and returns to from the debug menus. It ends a game that still
// runs, waits for the start-up data and goes on to the logos.

#include "scene/scenes/a_boot.h"

#include <functional>
#include <string>

#include "as/context.h"
#include "as/manager.h"
#include "as/script.h"
#include "eft/manager.h"
#include "eft/resource.h"
#include "fade/fade.h"
#include "gfx/manager.h"
#include "math/random.h"
#include "nn/oe/oe_PerformanceApi.h"
#include "pouch/pouch.h"
#include "save/data/config.h"
#include "save/data/pouch.h"
#include "save/manager.h"
#include "scene/manager.h"
#include "scene/startup_data.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "sys/time/manager.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/cam/manager.h"
#include "wld/manager.h"

// Set once snd::SetupThread has loaded the sound data (src/snd/proxy_mem_snd.cpp).
extern bool g_IsStartupDone;

namespace scene {

// Kept (possibly original): hidden, so that the boot scene reaches the start-up data directly.
extern __attribute__((visibility("hidden"))) StartupData g_StartupDataInstance;

// The boot scene has seen that start-up has finished; the name is invented.
extern bool g_IsBootStarted;

namespace scenes {

namespace {

// A string this file constructs but never uses.
std::string s_Unused;

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "Logo",
    "A_Logo",
    "Title",
    "B_Title",
};

SceneEntry s_Entry = {"A_Boot", A_Boot::Create, s_Menu, 2, 4};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

/** Ends the game the world still runs: what D_GamePlay's destructor does when it leaves a game. */
static inline void EndGame(wld::Manager* world) {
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

/** Whether the library has textures and all of them are loaded. */
static bool IsAllLoaded(gfx::TextureLibrary* library) {
    if (library->m_Entries.empty()) {
        return false;
    }
    for (gfx::TextureLibrary::Entry& entry : library->m_Entries) {
        if (!entry.m_IsLoaded) {
            return false;
        }
    }
    return true;
}

/** Ends a running game and puts the save data and the scripts back to the start. */
A_Boot::A_Boot(Manager* manager) : Scene(manager, NoStep()) {
    m_Step = STEP_WAIT_SCRIPTS;
    m_IsLibraryEmpty = false;
    pad_69 = false;
    if (wld::fld::g_Manager->m_InMap) {
        wld::fld::g_Manager->exitMap();
    }
    wld::Manager* world = g_Wld;
    if (world->m_InGame) {
        EndGame(world);
    }
    save::g_Manager->m_Pouch->initSlot();
    pouch::g_PouchData->initGame(nullptr, false);
    pouch::g_PouchData->titleSeq = 0;
    save::g_Manager->m_Config->requestLoad(nullptr);
    as::g_Manager->destroyScripts();
}

/** Has nothing to free. */
A_Boot::~A_Boot() {}

/** Waits for the scripts, the start-up data and the sound to load, then asks for A_Logo. */
bool A_Boot::exec() {
    std::uniform_int_distribution<s32> dist(0, 100);
    dist(math::g_RandomEngine);
    switch (m_Step) {
    case STEP_WAIT_SCRIPTS: {
        if (!g_IsStartupDone) {
            break;
        }
        if (!g_IsBootStarted) {
            g_IsBootStarted = true;
        }
        as::Manager* manager = as::g_Manager;
        manager->m_ScriptMutex.Lock();
        for (as::Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
            if (!(script->m_BuildState > 0)) {
                manager->m_ScriptMutex.Unlock();
                return true;
            }
        }
        manager->m_ScriptMutex.Unlock();
        if (as::g_Manager->m_ThreadBuild) {
            if (as::g_Manager->m_Building) {
                break;
            }
            as::g_Manager->m_ThreadBuild = false;
        }
        m_Step++;
        break;
    }
    case STEP_WAIT_FADE: {
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {
            break;
        }
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        if (fade != nullptr && !fade->isEnd()) {
            break;
        }
        g_StartupDataInstance.load();
        m_Step++;
        break;
    }
    case STEP_WAIT_DATA: {
        if (!StartupData::IsLoaded()) {
            break;
        }
        if (m_IsLibraryEmpty) {
            eft::g_Manager->m_Resources->loadStartup();
        }
        gfx::Manager* manager = gfx::g_Manager;
        // FAKE: a relaxed atomic read, so that m_Renderer is loaded again for startup() below.
        gfx::Renderer* renderer = __atomic_load_n(&manager->m_Renderer, __ATOMIC_RELAXED);
        manager->m_DrawMask = gfx::Manager::DRAW_MASK_ALL;
        manager->m_UpdateFlags |= gfx::UPDATE_ALL;
        if (renderer != nullptr) {
            renderer->m_EnablesLights = true;
            renderer->m_EnablesPostEffects = true;
            renderer->m_LocalShadowMode = gfx::Renderer::LOCAL_SHADOW_MODE_VSM;
        }
        manager->m_Renderer->startup();
        nn::oe::SetCpuBoostMode(nn::oe::CpuBoostMode_Normal);
        gfx::g_Manager->startup();
        m_Step++;
        break;
    }
    case STEP_NEXT: {
        gfx::TextureLibrary* library = gfx::g_Manager->m_TextureLibrary;
        s32 isEmpty = library->m_Entries.empty();
        if (isEmpty) {
            library->loadStartup();
        }
        m_IsLibraryEmpty = isEmpty;
        snd::g_GogoS->m_GroupCtrl->LoadCommon();
        Manager* manager = m_Manager;
        manager->m_HasNextEntry = true;
        manager->m_NextEntry = manager->findEntry("A_Logo", 0);
        return false;
    }
    case STEP_UNUSED_FADE: {
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        if (fade != nullptr) {
            fade->isEnd();
        }
        break;
    }
    case STEP_UNUSED_WAIT: {
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        if (fade != nullptr && !fade->isEnd()) {
            break;
        }
        if (!snd::g_GogoS->m_GroupCtrl->IsLoaded()) {
            break;
        }
        if (!IsAllLoaded(gfx::g_Manager->m_TextureLibrary)) {
            break;
        }
        return false;
    }
    default:
        break;
    }
    return true;
}

/** Creates the scene under the scene manager. */
Scene* A_Boot::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<A_Boot>(name, 0x32, manager);
}

}  // namespace scenes
}  // namespace scene
