#include "scene/scenes/b_title.h"

#include "msg/manager.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "wld/res/manager.h"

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
