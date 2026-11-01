#include "scene/scenes/e_staff_credit.h"

namespace scene {
namespace scenes {

namespace {

// The script thread exec() runs the credits on (0x7102601300).
ScriptThread s_Thread;

// The debug menu: label, scene to go to.
const char* s_Menu[] = {
    "起動メニューに戻る", "A_Boot",
    "*タイトル", "B_Title",
};

SceneEntry s_Entry = {"E_StaffCredit", E_StaffCredit::Create, s_Menu, 2, 4};

SceneRegistrar s_Registrar(&s_Entry);

}  // namespace

}  // namespace scenes
}  // namespace scene
