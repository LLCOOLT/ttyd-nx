#include "scene/scenes/f_game_over.h"

#include "gfx/manager.h"
#include "gfx/scene_obj.h"
#include "msg/manager.h"
#include "snd/bgm.h"
#include "snd/custom_bgm.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "wld/res/manager.h"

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
