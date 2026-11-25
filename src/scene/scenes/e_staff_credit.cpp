#include "scene/scenes/e_staff_credit.h"

#include "msg/manager.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"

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

Scene* E_StaffCredit::Create(Manager* manager, const char* name) {
    return sys::proc::g_Manager->CreateChild<E_StaffCredit>(name, 0x32, manager);
}

E_StaffCredit::~E_StaffCredit() {
    msg::g_Manager->deleteMessages();
    msg::g_Manager->releaseMapSlot();
    wld::res::g_ResManager->unloadCategory(RES_CATEGORY_SCENE, false);
    wld::res::g_ResManager->popCategory();
    snd::slot::SetVolumeAll(1.0f, 0.0f);
    snd::slot::SetLPFAll(0.0f, 0.0f);
    snd::slot::SetSendAuxAAll(0.0f, 0.0f);
    nn::oe::SetUserInactivityDetectionTimeExtended(false);
}

}  // namespace scenes
}  // namespace scene
