#include "scene/scenes/a_logo.h"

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

}  // namespace scenes
}  // namespace scene
