#include "scene/scenes/a_logo.h"

#include "fs/manager.h"
#include "gfx/manager.h"

namespace scene {
namespace scenes {

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトルへ", "B_Title",
    "*客待ちデモへ", "D_GamePlay",
};

SceneEntry s_Entry = {"A_Logo", A_Logo::Create, s_Menu, 3, 4};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

A_Logo::~A_Logo() {
    for (s32 i = 0; i < LOGO_COUNT; i++) {
        if (m_Logos[i] != nullptr) {
            m_Logos[i]->destroy();
        }
        if (m_LogoFiles[i] != nullptr) {
            m_LogoFiles[i]->m_Manager->release(m_LogoFiles[i]);
        }
    }
    m_Camera->m_Manager->removeCamera(m_Camera);
    gfx::g_Manager->m_Renderer->remove("logo_scene");
}

}  // namespace scenes
}  // namespace scene
