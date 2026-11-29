#pragma once

// scene::scenes::B_Title (RTTI name): the title screen.

#include "pouch/pouch.h"
#include "scene/scene.h"

namespace scene {
namespace scenes {

class B_Title : public Scene {
public:
    // Resets the pouch for the title demo, keeping the title sequence.
    explicit B_Title(Manager* manager) : Scene(manager) {
        s32 titleSeq = pouch::g_PouchData->titleSeq;
        pouch::g_PouchData->initGame("DEMO", false);
        pouch::g_PouchData->titleSeq = titleSeq;
    }
    // Deletes the message windows and gives back the scene's resources (0x71003fc870).
    ~B_Title() override;
    // Steps the title: loads the title event, runs its script, then the load or the demo
    // (0x71003fcc34).
    bool exec() override;

    // Creates the scene under the scene manager (0x71003fd3fc).
    static Scene* Create(Manager* manager, const char* name);

    u64 pad_68;
    ScriptThread m_Thread;
};

}  // namespace scenes
}  // namespace scene
