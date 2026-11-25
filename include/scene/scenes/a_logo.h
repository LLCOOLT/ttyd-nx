#pragma once

// scene::scenes::A_Logo (RTTI name): the logo scene before the title.

#include "fs/file.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "scene/scene.h"

namespace scene {
namespace scenes {

class A_Logo : public Scene {
public:
    // Not decompiled yet (inlined into Create).
    explicit A_Logo(Manager* manager);
    // Takes the logos, the camera and the scene down (0x71003fba88).
    ~A_Logo() override;
    // Not decompiled yet (0x71003fbb80).
    bool exec() override;

    // Creates the scene under the scene manager (0x71003fc464). Not decompiled yet.
    static Scene* Create(Manager* manager, const char* name);

    // The number of logos shown.
    static const s32 LOGO_COUNT = 2;

    u8 pad_68[0x80 - 0x68];
    gfx::SceneObj* m_Scene;    // 0x80: "logo_scene"
    gfx::Camera* m_Camera;     // 0x88: "logo_camera"
    fs::File* m_LogoFiles[LOGO_COUNT];                 // 0x90
    gfx::models::DefaultObj* m_Logos[LOGO_COUNT];      // 0xa0
};

}  // namespace scenes
}  // namespace scene
