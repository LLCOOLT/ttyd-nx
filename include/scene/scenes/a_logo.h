#pragma once

// scene::scenes::A_Logo (RTTI name): the logo scene before the title.

#include <stddef.h>

#include "fs/file.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "scene/scene.h"

namespace scene {
namespace scenes {

class A_Logo : public Scene {
public:
    // Makes the logo camera and scene (inlined into Create).
    explicit A_Logo(Manager* manager);
    // Takes the logos, the camera and the scene down (0x71003fba88).
    ~A_Logo() override;
    // Steps the logos (0x71003fbb80).
    bool exec() override;

    // Creates the scene under the scene manager (0x71003fc464).
    static Scene* Create(Manager* manager, const char* name);

    // The number of logos shown.
    static const s32 LOGO_COUNT = 2;

    // The steps of exec (Scene::m_Step): show the Nintendo logo, fade it out, load the common
    // field data, show the Intelligent Systems logo, fade it out, then the title or the demo.
    enum Step : s32 {
        STEP_NINTENDO_LOGO = 0,
        STEP_NINTENDO_LOGO_WAIT = 1,
        STEP_LOAD_COMMON = 2,
        STEP_IS_LOGO = 3,
        STEP_IS_LOGO_WAIT = 4,
        STEP_FADE_OUT = 7,
        STEP_NEXT = 8,
        STEP_SKIP = 9,
    };

    f32 m_Timer;                // 0x68: frames left to show the logo (70)
    u8 pad_6c[0x70 - 0x6c];
    s64 m_LoadStartTick;        // 0x70: when the common data began loading
    bool m_IsDemo;              // 0x78: the save's event is not "STG0_00": the demo follows
    bool m_Started;             // 0x79: the first message file is loading
    u8 pad_7a[0x80 - 0x7a];
    gfx::SceneObj* m_Scene;    // 0x80: "logo_scene"
    gfx::Camera* m_Camera;     // 0x88: "logo_camera"
    fs::File* m_LogoFiles[LOGO_COUNT];                 // 0x90
    gfx::models::DefaultObj* m_Logos[LOGO_COUNT];      // 0xa0
};
static_assert(sizeof(A_Logo) == 0xb0, "A_Logo layout");
static_assert(offsetof(A_Logo, m_Timer) == 0x68, "A_Logo layout");
static_assert(offsetof(A_Logo, m_Logos) == 0xa0, "A_Logo layout");

}  // namespace scenes
}  // namespace scene
