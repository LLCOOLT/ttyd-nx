#pragma once

// scene::scenes::B_Title (RTTI name): the title screen.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class B_Title : public Scene {
public:
    // Resets the pouch, keeping one value (pouch offset 0x49a8). Not decompiled yet (inlined
    // into Create).
    explicit B_Title(Manager* manager);
    // Not decompiled yet (0x71003fc870).
    ~B_Title() override;
    // Not decompiled yet (0x71003fcc34).
    bool exec() override;

    // Creates the scene under the scene manager (0x71003fd3fc). Not decompiled yet.
    static Scene* Create(Manager* manager, const char* name);

    u64 pad_68;
    ScriptThread m_Thread;
};

}  // namespace scenes
}  // namespace scene
