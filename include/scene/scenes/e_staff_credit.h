#pragma once

// scene::scenes::E_StaffCredit (RTTI name): the staff credits.

#include "nn/oe/oe_IdleApi.h"
#include "scene/scene.h"
#include "wld/res/manager.h"

namespace scene {
namespace scenes {

class E_StaffCredit : public Scene {
public:
    // Frees the common resources and stops the console from dimming the screen while the
    // credits roll.
    explicit E_StaffCredit(Manager* manager) : Scene(manager) {
        wld::res::g_ResManager->unloadCommon();
        nn::oe::SetUserInactivityDetectionTimeExtended(true);
    }
    // Deletes the message windows and gives back the scene's resources (0x71008c5204).
    ~E_StaffCredit() override;
    // Loads end_00 and runs the credits from its script, then goes to the title (0x71008c55d8).
    bool exec() override;

    // Creates the scene under the scene manager (0x71008c5f44).
    static Scene* Create(Manager* manager, const char* name);

    u64 pad_68;
    ScriptThread m_Thread;
};

}  // namespace scenes
}  // namespace scene
