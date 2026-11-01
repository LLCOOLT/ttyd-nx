#include "scene/scenes/a_boot.h"

#include <string>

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

}  // namespace scenes
}  // namespace scene
