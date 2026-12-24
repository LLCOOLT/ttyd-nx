#pragma once

// scene::scenes::F_GameOver (RTTI name): the game over scene.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class F_GameOver : public Scene {
public:
    explicit F_GameOver(Manager* manager) : Scene(manager), m_NextStep(0), m_Object(nullptr) {}
    /** Gives back the scene's resources and stops the music. */
    ~F_GameOver() override;
    /** The game over's steps: its scripts, the choice, and the change of scene. */
    bool exec() override;

    /** Creates the scene under the scene manager. */
    static Scene* Create(Manager* manager, const char* name);

    /** The steps of exec (Scene::m_Step). */
    enum Step : s32 {
        STEP_LOAD = 0,             // loads the scripts and enters the empty map sys_02
        STEP_WAIT_LOAD = 1,        // until they are in, then looks for the save file
        STEP_SAVE = 2,             // runs "void save::gameover_saving()" when there is a file
        STEP_WAIT_SAVE = 3,        // until it is done, then runs "void gameover::start()"
        STEP_WAIT_EVENT = 4,       // until it is done or skipped
        STEP_OPEN_SELECTOR = 5,    // opens the choices, if there is a save to go back to
        STEP_SELECT = 6,           // until the player has chosen
        STEP_REVERT = 7,           // puts the pouch back to the save chosen
        STEP_PREPARE_NEXT = 8,
        STEP_WAIT_GRAPHICS = 9,    // until the delayed graphics work is done, then goes to m_NextStep
        STEP_FROM_TEMP = 10,       // back to the temporary save: runs "void gameover::from_save()"
        STEP_FROM_FILE = 11,       // back to the file's save: the same script
        STEP_WAIT_FROM_SAVE = 12,  // until it is done, then ends the field
        STEP_TO_FIELD = 13,        // goes to D_GamePlay
        STEP_TITLE = 14,           // runs "void gameover::to_title()"
        STEP_WAIT_TITLE = 15,      // until it is done, then ends the field
        STEP_TO_TITLE = 16,        // goes to B_Title
        STEP_BOOT = 17,            // runs "void gameover::to_boot()" and ends the field; nothing sets this step
        STEP_TO_BOOT = 18,         // goes to A_Boot
    };

    // What follows STEP_WAIT_GRAPHICS: STEP_FROM_TEMP, STEP_FROM_FILE or STEP_TITLE.
    s32 m_NextStep;
    // The script that runs.
    ScriptThread m_Thread;
    // There is no save file.
    bool m_IsMissing;
    // The choices (a ui::hud::Selector), while they are open.
    void* m_Object;
};

}  // namespace scenes
}  // namespace scene
