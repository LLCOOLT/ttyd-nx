#include "scene/scenes/a_boot.h"

#include <functional>
#include <string>

#include "as/context.h"
#include "as/manager.h"
#include "as/script.h"
#include "pouch/pouch.h"
#include "save/data/config.h"
#include "save/data/pouch.h"
#include "save/manager.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "sys/time/manager.h"
#include "wld/fld/manager.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace scene {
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
    if (world->m_Field != nullptr) {
        delete world->m_Field;
        world->m_Field = nullptr;
    }
    world->m_GfxObj->finalize();
    sys::time::Timer& timer = sys::time::g_TimeManager->m_Timers[1];
    if (timer.m_IsPaused) {
        timer.m_IsPaused = false;
    }
    world->m_InGame = false;
}

A_Boot::A_Boot(Manager* manager) : Scene(manager), m_NoSaveData(false), pad_69(false) {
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
    const char* path = nullptr;
    save::g_Manager->m_Storage->post(std::bind(&save::data::Config::load, save::g_Manager->m_Config, path),
                                     false);
    as::g_Manager->destroyScripts();
}

Scene* A_Boot::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<A_Boot>(name, 0x32, manager);
}

}  // namespace scenes
}  // namespace scene
