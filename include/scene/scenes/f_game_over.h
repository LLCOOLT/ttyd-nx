#pragma once

// scene::scenes::F_GameOver (RTTI name): the game over scene.

#include "scene/scene.h"

namespace scene {
namespace scenes {

class F_GameOver : public Scene {
public:
    explicit F_GameOver(Manager* manager) : Scene(manager), m_SubStep(0), m_Object(nullptr) {}
    ~F_GameOver() override;
    /** The game over's steps: its scripts, the choice, and the change of scene. */
    bool exec() override;

    /** Creates the scene under the scene manager. */
    static Scene* Create(Manager* manager, const char* name);

    // A second state, compared with 10 by exec().
    s32 m_SubStep;
    ScriptThread m_Thread;
    bool m_Flag;
    // An object exec() polls (its state at 0x6c0, 4 when done).
    void* m_Object;
};

}  // namespace scenes
}  // namespace scene
