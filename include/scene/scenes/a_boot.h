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
    ~A_Boot() override;
    // Waits for the scripts, the start-up data and the sound to load, then asks for A_Logo
    // (0x710031378c).
    bool exec() override;

    // Creates the scene under the scene manager (0x7100313a88).
    static Scene* Create(Manager* manager, const char* name);

    // The texture library had no entries when step 3 ran (the name predates the mapping of
    // exec; the flag makes step 2 load the start-up effect resources).
    bool m_NoSaveData;
    bool pad_69;
};

}  // namespace scenes
}  // namespace scene
