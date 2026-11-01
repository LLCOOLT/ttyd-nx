#include "scene/scenes/b_title.h"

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

}  // namespace scenes
}  // namespace scene
