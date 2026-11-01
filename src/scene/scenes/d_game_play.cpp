#include "scene/scenes/d_game_play.h"

namespace scene {
namespace scenes {

namespace {

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトル", "B_Title",
    "*スタッフクレジット", "E_StaffCredit",
    "*ゲームオーバー", "F_GameOver",
    "再入場（デバッグ時の使用禁止）", "<restart>",
};

SceneEntry s_Entry = {"D_GamePlay", D_GamePlay::Create, s_Menu, 5, 5};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

}  // namespace scenes
}  // namespace scene
