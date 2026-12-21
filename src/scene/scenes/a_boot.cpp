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
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "sys/time/manager.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/cam/manager.h"
#include "wld/manager.h"

// Set once snd::SetupThread has loaded the sound data (0x7102545654, src/snd/proxy_mem_snd.cpp).
extern bool g_IsStartupDone;

namespace scene {

// The start-up data (0x71025250e0, src/gfx/ocean_clip_component.cpp; scene/startup_data.h):
// 0x71003afce8 starts its load and 0x71003b0640 tells whether the load has finished.
class StartupData {
public:
    void load();
    static bool IsLoaded();
};
// FAKE: hidden (docs/FAKES.md): main reaches the start-up data directly from the boot scene.
extern __attribute__((visibility("hidden"))) StartupData g_StartupDataInstance;

// The boot scene has seen that start-up has finished (0x7102545658). Defined in a unit not
// decompiled yet; the name is provisional.
extern bool g_IsBootStarted;

namespace scenes {

namespace {

// A string the unit constructs but never uses (0x710251caa8).
std::string s_Unused;

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "Logo", "A_Logo",
    "Title", "B_Title",
};

SceneEntry s_Entry = {"A_Boot", A_Boot::Create, s_Menu, 2, 4};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

// Ends the game the world still runs: what D_GamePlay's destructor does when it leaves a game.
static inline void EndGame(wld::Manager* world) {
    snd::se::StopAll(snd::Fade(0.0f));
    pouch::g_PouchData->cameraShake[0] = 2;
    if (world->m_CamManager != nullptr) {
        delete world->m_CamManager;
        world->m_CamManager = nullptr;
    }
    world->m_GfxObj->finalize();
    sys::time::Timer& timer = sys::time::g_TimeManager->m_Timers[1];
    if (timer.m_IsPaused) {
        timer.m_IsPaused = false;
    }
    world->m_InGame = false;
}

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

A_Boot::A_Boot(Manager* manager) : Scene(manager, NoStep()) {
    m_Step = 0;
    m_NoSaveData = false;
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

A_Boot::~A_Boot() {}

// 0x710031378c
bool A_Boot::exec() {
    std::uniform_int_distribution<s32> dist(0, 100);
    dist(math::g_RandomEngine);
    switch (m_Step) {
    case 0: {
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
    case 1: {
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
    case 2: {
        if (!StartupData::IsLoaded()) {
            break;
        }
        if (m_NoSaveData) {
            eft::g_Manager->m_Resources->loadStartup();
        }
        gfx::Manager* manager = gfx::g_Manager;
        // FAKE: a relaxed atomic read, so that GVN does not forward it into the reload before
        // startup() (main keeps the null check and reloads m_Renderer); see docs/FAKES.md.
        gfx::Renderer* renderer = __atomic_load_n(&manager->m_Renderer, __ATOMIC_RELAXED);
        manager->m_StartupMask = 0xf;
        manager->m_UpdateFlags |= 0x7fff;
        if (renderer != nullptr) {
            renderer->m_StartupSwitches[0] = true;
            renderer->m_StartupSwitches[1] = true;
            renderer->m_StartupMode = 2;
        }
        manager->m_Renderer->startup();
        nn::oe::SetCpuBoostMode(nn::oe::CpuBoostMode_Normal);
        gfx::g_Manager->startup();
        m_Step++;
        break;
    }
    case 3: {
        gfx::TextureLibrary* library = gfx::g_Manager->m_TextureLibrary;
        s32 isEmpty = library->m_Entries.empty();
        if (isEmpty) {
            library->loadStartup();
        }
        m_NoSaveData = isEmpty;
        snd::g_GogoS->m_GroupCtrl->LoadCommon();
        Manager* manager = m_Manager;
        manager->m_HasNextEntry = true;
        manager->m_NextEntry = manager->findEntry("A_Logo", 0);
        return false;
    }
    case 4: {
        fade::Fade* fade = fade::g_Manager->getFade(fade::CH_Field);
        if (fade != nullptr) {
            fade->isEnd();
        }
        break;
    }
    case 5: {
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

// 0x7100313a88
Scene* A_Boot::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<A_Boot>(name, 0x32, manager);
}

}  // namespace scenes
}  // namespace scene
