#pragma once

#include <string>

// gfx::Camera, the renderer's camera. Its controller holds the camera state that drives it: the field
// camera's wld::cam::Manager for the 3D cameras. The controller's class and member names are invented.

#include "gfx/cam/viewproj.h"
#include "gfx/render_obj.h"
#include "gfx/uniform_buffer.h"
#include "sys/time/manager.h"
#include "types.h"

namespace gfx {

namespace cam {
class CameraState;  // the base of wld::cam::Manager
}  // namespace cam

class Camera;
class Manager;
class MemoryPoolSet;

/** Drives a camera: moves it to the state it follows, or by the player's input for the free camera. */
class CameraController {
public:
    /**
     * What the camera state hands the controller while it is driven by hand (the free camera). Only the
     * members the controller reads have names.
     */
    struct Input {
        /** What the input does, one bit each. */
        enum Flags {
            FLAG_FAST = 0x1,          // moves three times as fast
            FLAG_AIM = 0x400,         // the input moves the look-at point, not the camera
            FLAG_TURN_VIEW = 0x800,   // the look input turns the camera on the spot
            FLAG_LOOK_DOWN = 0xc00,   // both: the camera looks straight down
            FLAG_LIFT_ZOOM = 0x3000,  // the move input lifts the camera, the look input zooms
        };
        u8 pad_00[8];
        u32 m_Flags;  // 0x08
        u8 pad_0c[0xf0 - 0xc];
        nn::util::Float2 m_Move;  // 0xf0: sideways and forwards (or up, with FLAG_LIFT_ZOOM)
        nn::util::Float2 m_Look;  // 0xf8: turn, and pitch (or zoom)
    };
    static_assert(offsetof(Input, m_Flags) == 0x8 && offsetof(Input, m_Move) == 0xf0 &&
                      offsetof(Input, m_Look) == 0xf8,
                  "Input layout");

    /**
     * A vector the camera's view takes: the state sets the target, input moves the offset, and the value
     * (target + offset + extra) goes back to the view.
     */
    struct VectorBlend {
        explicit VectorBlend(const f32* speed)
            : m_Target(), m_Offset(), m_Extra(), m_Value(), m_Speed(speed), m_Blending(false) {
            m_Hold = false;
        }

        /** Takes `view` as the new target when the view moved on its own. */
        void follow(const nn::util::Vector3f& view) {
            if (view._v[0] != m_Value._v[0] || view._v[1] != m_Value._v[1] || view._v[2] != m_Value._v[2]) {
                std::memcpy(&m_Target, &view, sizeof(m_Target));
                reset();
            }
        }
        /** The value is the target, with no offset (or the offset a held value starts from). */
        void reset() {
            bool hold = m_Hold;
            float32x4_t target = m_Target._v;
            float32x4_t moved = vaddq_f32(target, vdupq_n_f32(0.0f));
            float32x4_t held = vsetq_lane_f32(0.0f, target, 3);
            float32x4_t value = hold ? held : moved;
            m_Offset._v = hold ? nn::util::neon::VectorSet(1.0f, 1.0f, 1.0f, 0.0f) : vdupq_n_f32(0.0f);
            m_Value._v = value;
        }
        /** The value from the target, offset and extra. */
        void compose() { m_Value._v = vaddq_f32(vaddq_f32(m_Target._v, m_Offset._v), m_Extra._v); }
        /** Whether the value is not at the target. */
        bool moved() const {
            float32x4_t d = vsubq_f32(m_Target._v, m_Value._v);
            d = vmulq_f32(d, d);
            return vgetq_lane_f32(d, 0) + vgetq_lane_f32(d, 1) + vgetq_lane_f32(d, 2) + vgetq_lane_f32(d, 3) != 0.0f;
        }

        nn::util::Vector3fType m_Target;  // 0x00
        nn::util::Vector3fType m_Offset;  // 0x10
        nn::util::Vector3fType m_Extra;   // 0x20: never set
        nn::util::Vector3fType m_Value;   // 0x30
        bool m_Hold;                      // 0x40: reset starts the offset from 1 (never set)
        u8 pad_41[7];
        const f32* m_Speed;               // 0x48: the controller's speed for this value
        bool m_Blending;                  // 0x50: the input moves it
        u8 pad_51[0x60 - 0x51];
    };
    static_assert(sizeof(VectorBlend) == 0x60 && offsetof(VectorBlend, m_Value) == 0x30 &&
                      offsetof(VectorBlend, m_Speed) == 0x48 && offsetof(VectorBlend, m_Blending) == 0x50,
                  "VectorBlend layout");

    /**
     * A number the camera's view or projection takes. Like VectorBlend, except the adjustment is added to the
     * target (m_Hold false) or multiplies it (m_Hold true).
     */
    struct ScalarBlend {
        explicit ScalarBlend(const f32* speed)
            : m_Target(0.0f), m_Adjust(0.0f), m_Value(0.0f), m_Hold(false), m_Speed(speed), m_Blending(false) {}
        /** Starts at `value`. */
        ScalarBlend(const f32* speed, f32 value, bool hold) : m_Speed(speed), m_Blending(false) {
            m_Target = value;
            m_Adjust = value;
            m_Value = value;
            m_Hold = hold;
        }

        /** Takes `view`, the value the camera has now, as the target if something else changed it. */
        void follow(const f32& view) {
            if (view != m_Value) {
                m_Target = view;
                reset();
            }
        }
        /** Drops the adjustment, so that the value is the target. */
        void reset() {
            f32 target = m_Target;
            f32 moved = target + 0.0f;
            bool hold = m_Hold;
            f32 adjust = hold ? 1.0f : 0.0f;
            f32 value = hold ? target : moved;
            m_Adjust = adjust;
            m_Value = value;
        }

        f32 m_Target;  // 0x00
        f32 m_Adjust;  // 0x04
        f32 m_Value;   // 0x08
        bool m_Hold;   // 0x0c
        u8 pad_0d[3];
        const f32* m_Speed;  // 0x10
        bool m_Blending;     // 0x18
        u8 pad_19[0x20 - 0x19];
    };
    static_assert(sizeof(ScalarBlend) == 0x20 && offsetof(ScalarBlend, m_Speed) == 0x10 &&
                      offsetof(ScalarBlend, m_Blending) == 0x18,
                  "ScalarBlend layout");

    /**
     * The values the controller blends (0x200 bytes): the view's look-at point, target rotation and distance,
     * its rotation, and the projection's fovy, near and far. Their speeds point at m_MoveSpeed, m_TurnSpeed
     * and m_ZoomSpeed of the controller.
     */
    struct Blend {
        Blend(const f32* moveSpeed, const f32* turnSpeed, const f32* zoomSpeed)
            : m_At(moveSpeed), m_Aim(moveSpeed), m_TargetRot(turnSpeed), m_Distance(zoomSpeed, 1.0f, true),
              m_Rot(turnSpeed), m_Fovy(moveSpeed), m_Near(moveSpeed, 0.0f, false), m_Far(moveSpeed, 0.0f, false) {}

        VectorBlend m_At;         // 0x00: View::m_At, moved by the input unless FLAG_AIM
        VectorBlend m_Aim;        // 0x60: View::m_At again, moved by the input with FLAG_AIM
        VectorBlend m_TargetRot;  // 0xc0: View::m_TargetRotDeg (m_Value's y is the view angle)
        ScalarBlend m_Distance;   // 0x120: View::m_TargetDistance, multiplied by the zoom
        VectorBlend m_Rot;        // 0x140: View::m_RotDeg
        ScalarBlend m_Fovy;       // 0x1a0: Projection::m_FovyDeg
        ScalarBlend m_Near;       // 0x1c0: Projection::m_Near
        ScalarBlend m_Far;        // 0x1e0: Projection::m_Far
    };
    static_assert(offsetof(Blend, m_Aim) == 0x60 && offsetof(Blend, m_TargetRot) == 0xc0 &&
                      offsetof(Blend, m_Distance) == 0x120 && offsetof(Blend, m_Rot) == 0x140 &&
                      offsetof(Blend, m_Fovy) == 0x1a0 && offsetof(Blend, m_Far) == 0x1e0 && sizeof(Blend) == 0x200,
                  "Blend layout");

    /** Makes the controller of `camera`. */
    explicit CameraController(Camera* camera) : m_Camera(camera) {
        m_Blend = new Blend(&m_MoveSpeed, &m_TurnSpeed, &m_ZoomSpeed);
    }
    ~CameraController() { delete m_Blend; }

    /** Moves the camera to its state, by `step` frames. */
    void update(f32 step);
    void updateFromState(f32 step, f32 frameStep);
    /** How the camera moves; the first two leave it where it is. Unknown: what tells them apart. */
    enum Mode {
        MODE_STILL = 0,
        MODE_STILL_1 = 1,
        MODE_FOLLOW = 2,       // follows the state, starting from where the camera is (the field camera)
        MODE_COPY_SOURCE = 3,  // hands its own view to m_Source
    };
    /** Sets how the camera moves (a Mode). Only MODE_FOLLOW blends towards the state. */
    void setMode(u32 mode);

    cam::CameraState* m_State = nullptr;  // 0x00
    Camera* m_Camera;                     // 0x08
    u32 m_Mode = 0;                       // 0x10: a Mode
    u8 pad_14[0x18 - 0x14];
    Input* m_Target = nullptr;            // 0x18: the free camera's input; cleared by setMode(MODE_FOLLOW)
    cam::Viewproj* m_Source = nullptr;    // 0x20: the camera of MODE_COPY_SOURCE
    f32 m_BlendFrames = 0.0f;             // 0x28: frames the free camera's two buttons have been held
    f32 m_MoveSpeed = 0.2f;               // 0x2c
    f32 m_TurnSpeed = 1.0f;               // 0x30
    f32 m_ZoomSpeed = 1.0f;               // 0x34
    bool m_IsBlending = false;            // 0x38
    u8 pad_39[0x40 - 0x39];
    Blend* m_Blend;                       // 0x40
};
static_assert(sizeof(CameraController) == 0x48, "CameraController layout");

/** A camera of the renderer, with the constant buffer the shaders read its matrices from. */
class Camera : public cam::Viewproj, public DelayDelete {
public:
    /** What a camera is created from (wld::GfxObj::initialize fills one per camera). */
    struct InitArg {
        const char* m_Name;  // 0x00: "camera3d", "camera3dOrtho", ...; "<noname>" when null
        bool m_IsOrtho;      // 0x08
        f32 m_FovyRad;       // 0x0c
        f32 m_Aspect;        // 0x10
        f32 m_Near;          // 0x14
        f32 m_Far;           // 0x18
        f32 m_Left;          // 0x1c
        f32 m_Right;         // 0x20
        f32 m_Bottom;        // 0x24
        f32 m_Top;           // 0x28
        f32 reserved_2c;         // 0x2c: kept at 0x2ec; its use is unknown
        f32 m_Scale;         // 0x30: kept at 0x2f0
        // The memory of the uniform buffer, or null for the manager's buffer memory.
        MemoryPoolSet* m_Memory;  // 0x38: the pools of the camera's constants, else the manager's memory
    };

    /** What the camera's uniform buffer holds (slot 2 of the scenes' shaders). */
    struct Uniform {
        // Stored transposed (MatrixStore of the row-major matrices).
        nn::util::FloatColumnMajor4x3 m_View;       // 0x000
        nn::util::FloatColumnMajor4x3 m_InvView;    // 0x030
        nn::util::FloatColumnMajor4x3 m_ShakeView;  // 0x060
        nn::util::FloatColumnMajor4x4 m_Proj;                // 0x090
        nn::util::FloatColumnMajor4x4 m_InvProj;             // 0x0d0: the projection's inverse
        nn::util::FloatColumnMajor4x4 m_ViewProj;            // 0x110: world to clip
        nn::util::FloatColumnMajor4x4 m_InvViewProj;         // 0x150: clip to world
        nn::util::FloatColumnMajor4x4 m_PrevViewProj;        // 0x190: last frame's (TAA)
        nn::util::Float3 m_Eye;                     // 0x1d0: the camera's world position
        u8 pad_1dc[0x1e0 - 0x1dc];
        nn::util::Float4 m_Clip;                    // 0x1e0: near, far, 0, 0
    };

    /** The camera's own clock under a sys::time timer (laid out like eft::EmitterTimer). */
    struct Clock {
        Clock(const sys::time::Timer* parent, u32 stopFlags)
            : m_StopFlags(stopFlags), m_PendingStopFlags(0), m_LastCounter(0), m_Speed(1.0f), m_Step(1.0f),
              m_ParentTimer(parent) {}

        // The sys::g_SystemFlags bits that stop the camera, and those that will once the camera is
        // not stopped.
        u32 m_StopFlags;         // 0x00: 0x60 (pause, debug pause)
        u32 m_PendingStopFlags;  // 0x04
        u32 m_LastCounter;       // 0x08: the sys::g_Counter of the last calc
        f32 m_Speed;             // 0x0c
        f32 m_Step;              // 0x10: the frames the last calc stepped
        // The timer whose rate the step follows (the time manager's base timer).
        const sys::time::Timer* m_ParentTimer;  // 0x18
    };

    Camera(Manager* manager, const InitArg& arg);
    ~Camera() override;

    /** Steps the shake and the controller once per frame and fills the uniform buffer. */
    void calc();
    /**
     * Binds the uniform buffer as constant buffer 2 of the vertex, pixel, geometry and compute stages the
     * flags pick.
     */
    void setConstantBuffer(CommandBuffer& buffer, bool vertex, bool pixel, bool geometry, bool compute) const;

    Manager* m_Manager;  // 0x220: the manager whose camera list holds it
    UniformBuffer m_Uniform;  // 0x228: the view's constants (slot 2 of the scenes' shaders)
    char m_Name[0x20];  // 0x2c8: "camera3d", "btlCamera3d", ...
    bool m_IsOrtho;     // 0x2e8: InitArg::m_IsOrtho
    f32 reserved_2ec;   // 0x2ec: InitArg::reserved_2c, never read
    f32 m_Scale;        // 0x2f0: InitArg::m_Scale
    CameraController* m_Controller;  // 0x2f8
    // The view-projection of the frame before (Uniform::m_PrevViewProj).
    math::Mtx44 m_PrevViewProj;  // 0x300
    Clock m_Clock;  // 0x340
    bool m_Jitters;          // 0x360: the projection is jittered (8 sample positions)
    s32 m_JitterIndex;       // 0x364
    f32 m_JitterScale;       // 0x368
    // Manager::calc leaves the camera to its owner (cleared by the constructor; set by
    // ReflectionObj for its cameras).
    bool m_IsCalcedByOwner;  // 0x36c
    u8 pad_36d[0x370 - 0x36d];
};
static_assert(sizeof(Camera) == 0x370, "Camera layout");
static_assert(offsetof(Camera, m_Manager) == 0x220, "Camera layout");
static_assert(offsetof(Camera, m_Clock) == 0x340, "Camera layout");
static_assert(offsetof(Camera, m_IsCalcedByOwner) == 0x36c, "Camera layout");
static_assert(sizeof(Camera::InitArg) == 0x40, "Camera::InitArg layout");
static_assert(offsetof(Camera::InitArg, m_Left) == 0x1c, "Camera::InitArg layout");
static_assert(offsetof(Camera::InitArg, m_Memory) == 0x38, "Camera::InitArg layout");
static_assert(sizeof(Camera::Uniform) == 0x1f0, "Camera::Uniform layout");
static_assert(offsetof(Camera::Uniform, m_ViewProj) == 0x110, "Camera::Uniform layout");
static_assert(offsetof(Camera::Uniform, m_Clip) == 0x1e0, "Camera::Uniform layout");
static_assert(sizeof(Camera::Clock) == 0x20, "Camera::Clock layout");
static_assert(offsetof(Camera::Clock, m_ParentTimer) == 0x18, "Camera::Clock layout");

}  // namespace gfx
