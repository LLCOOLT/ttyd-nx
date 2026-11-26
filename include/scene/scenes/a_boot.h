#pragma once

// scene::scenes::A_Boot (RTTI name): the first scene; it waits for start-up to finish and
// moves on to A_Logo.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class A_Boot : public Scene {
public:
    // Ends a game still running, resets the pouch and reads the settings (inlined into Create).
    explicit A_Boot(Manager* manager);
    // Not decompiled yet (0x710031378c).
    bool exec() override;

    // Creates the scene under the scene manager (0x7100313a88).
    static Scene* Create(Manager* manager, const char* name);

    // No save data existed at start-up (exec step 3).
    bool m_NoSaveData;
    bool pad_69;
};

}  // namespace scenes
}  // namespace scene
