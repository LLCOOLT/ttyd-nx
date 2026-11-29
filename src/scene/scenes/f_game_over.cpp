#include "scene/scenes/f_game_over.h"

#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "msg/manager.h"
#include "pouch/pouch.h"
#include "save/manager.h"
#include "save/data/pouch.h"
#include "snd/bgm.h"
#include "snd/custom_bgm.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "wld/res/manager.h"
#include "scene/manager.h"

namespace scene {
namespace scenes {

Scene* F_GameOver::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<F_GameOver>(name, 0x32, manager);
}

F_GameOver::~F_GameOver() {
    wld::res::g_ResManager->unloadCategory(RES_CATEGORY_SCENE, false);
    wld::res::g_ResManager->popCategory();
    // The fade's scene keeps the memory of the scene's render objects no longer.
    gfx::SceneObj* fadeScene = gfx::g_Manager->m_Renderer->find<gfx::SceneObj>("fade_scene");
    if (fadeScene != nullptr) {
        fadeScene->m_MemoryPoolSet = nullptr;
    }
    msg::g_Manager->deleteMessages();
    msg::g_Manager->releaseMapSlot();
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
    snd::g_GogoS->m_BGM->Clear(500.0f);
}

// 0x710045ab00
bool F_GameOver::exec() {
    switch (m_Step) {
    case 0:
        // TODO: loads the save and game over scripts ("contents:/script/wld/fld/evt/evt_save.bin",
        // "evt_gameover.bin"), starts the music "sys_02" and finds the "fade_scene" render
        // object (0x710045ab48-0x710045ad9c).
        m_Step = 1;
        return true;
    // TODO: steps 1-12 (0x710045ada0-0x710045b4b0): wait for the scripts, run
    // "void save::gameover_saving()" as "gameover_save", fade the "SE_Group" and "SE_Voice"
    // slots, run "void gameover::start()" as "gameover_event", the "Gameover_Select" choice, and
    // "void gameover::from_save()" for a continue.
    case 0xd: {
        // Back to the field: the map and link saved, or the prologue's start when there is no
        // save to continue from.
        if (!gfx::g_Manager->m_DelayQueue.m_List.empty()) {  // the delayed graphics work has to finish
            return true;
        }
        Params* params = m_Manager->m_Params.get();
        if (!m_Flag || m_SubStep == 10) {
            params->set("mapId", pouch::g_PouchData->mapName.c_str());
            params->set("linkId", pouch::g_PouchData->beroName.c_str());
        } else {
            s32 slot = pouch::g_PouchData->saveSlot;
            pouch::g_PouchData->initGame("DEMO", false);
            if ((slot & ~1) != 4) {
                save::g_Manager->m_Pouch->m_Slot = slot;
                save::g_Manager->m_Pouch->m_WriteSlot = slot;
            }
            params->set("mapId", "aaa_00");
            params->set("linkId", "prologue_from_the_start");
        }
        m_Manager->m_NextLabel = "D_GamePlay";
        m_Manager->m_ChangeRequest = true;
        return false;
    }
    // TODO: steps 14-17 (0x710045b5b4-0x710045ba6c): "void gameover::to_title()" and
    // "void gameover::to_boot()" as "gameover_event", then the change to B_Title or A_Boot.
    default:
        break;
    }
    return true;
}

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトル", "B_Title",
    "*マップチェンジ", "D_GamePlay",
};

SceneEntry s_Entry = {"F_GameOver", F_GameOver::Create, s_Menu, 3, 5};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

}  // namespace scenes
}  // namespace scene
