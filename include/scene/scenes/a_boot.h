#pragma once

// scene::scenes::A_Boot (RTTI name): the first scene; it waits for start-up to finish and
// moves on to A_Logo.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class A_Boot : public Scene {
public:
    /** Ends a game still running, resets the pouch and reads the settings. */
    explicit A_Boot(Manager* manager);
    ~A_Boot() override;
    /** Waits for the scripts, the start-up data and the sound to load, then asks for A_Logo. */
    bool exec() override;

    /** Creates the scene under the scene manager. */
    static Scene* Create(Manager* manager, const char* name);

    /** The steps of exec (Scene::m_Step). */
    enum Step : s32 {
        STEP_WAIT_SCRIPTS = 0,  // until start-up is done and every script is built
        STEP_WAIT_FADE = 1,     // until the screen's fade has ended, then loads the start-up data
        STEP_WAIT_DATA = 2,     // until that is in, then starts the renderer
        STEP_NEXT = 3,          // loads the common textures and sounds and goes to A_Logo
        // Nothing sets these two: STEP_NEXT leaves the scene.
        STEP_UNUSED_FADE = 4,
        STEP_UNUSED_WAIT = 5,
    };

    // The texture library was still empty in STEP_NEXT. STEP_WAIT_DATA would then load the start-up effect
    // resources, but it always runs before this is set.
    bool m_IsLibraryEmpty;
    bool pad_69;
};

}  // namespace scenes
}  // namespace scene
