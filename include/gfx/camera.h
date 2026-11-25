#pragma once

// gfx::Camera (RTTI: gfx::cam::Viewproj at 0, gfx::DelayDelete at 0x218), the renderer's camera
// (0x370 bytes). Its controller (no RTTI, 0x48 bytes) holds the camera state that drives it: the
// field camera's wld::cam::Manager for the 3D cameras. The controller's class and member names are
// invented (NAME_PROVENANCE.md); only the members the cam script natives use are spelled out.

#include "gfx/cam/viewproj.h"
#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "types.h"

namespace gfx {

namespace cam {
class CameraState;  // RTTI name; the base of wld::cam::Manager
}  // namespace cam

class Camera;
class Manager;

// The object at Camera::m_Controller.
class CameraController {
public:
    // Moves the camera to its state, by `step` frames (0x710023af60).
    void update(f32 step);

    cam::CameraState* m_State;
    Camera* m_Camera;
    u8 pad_10[0x48 - 0x10];
};

class Camera : public cam::Viewproj, public DelayDelete {
public:
    ~Camera() override;  // 0x710024832c

    Manager* m_Manager;  // 0x220: the manager whose camera list holds it
    UniformBuffer m_Uniform;  // 0x228: the view's constants (slot 2 of the scenes' shaders)
    char m_Name[0x30];  // 0x2c8: "camera3d", "btlCamera3d", ...
    CameraController* m_Controller;
    u8 pad_300[0x370 - 0x300];
};

}  // namespace gfx
