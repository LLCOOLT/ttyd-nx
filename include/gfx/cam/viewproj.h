#pragma once

// gfx::cam::Viewproj (RTTI name): a view and a projection, the base of the renderer's cameras
// (gfx::Camera) and of the field camera's states (wld::cam::MainCamera, wld::cam::Manager). Its
// parts are separate objects without RTTI; their member names, and the class names Projection,
// View and Shake, are invented from what the cam script natives do with them (NAME_PROVENANCE.md).
// Only the members the natives use are spelled out.

#include "math/vector.h"
#include "types.h"

namespace gfx {
namespace cam {

// The projection (0xd0 bytes).
class Projection {
public:
    // Makes it an orthographic projection (0x710023bf84). Its callers pass an argument it never
    // reads (the natives true).
    void setTypeToOrtho(bool ignored);
    // Makes it a perspective projection from m_FovyRad and m_Aspect (0x710023c304); the argument
    // is not read either (the natives pass false).
    void setTypeToPerspective(bool ignored);
    // No zoom.
    void clearZoom() {
        m_ZoomCenterX = 0.0f;
        m_ZoomCenterY = 0.0f;
        m_ZoomScale = 1.0f;
        m_ZoomAlpha = 0.0f;
        m_ZoomClipping = false;
    }

    f32 m_Near;
    f32 m_Far;
    // The orthographic volume.
    f32 m_OrthoLeft;
    f32 m_OrthoRight;
    f32 m_OrthoBottom;
    f32 m_OrthoTop;
    f32 m_FovyDeg;
    f32 m_FovyRad;
    f32 m_Aspect;
    u8 pad_24[0x58 - 0x24];
    // A zoom into part of the screen.
    f32 m_ZoomCenterX;
    f32 m_ZoomCenterY;
    f32 m_ZoomScale;
    f32 m_ZoomAlpha;
    bool m_ZoomClipping;
    u8 pad_69[0xd0 - 0x69];
};

// The view (0xf0 bytes): set by any of its parametrisations, after which one of the calc*
// members works out the others. Their callers pass a second argument that they never read.
class View {
public:
    // From eye, at and up (0x710023da6c).
    void calcLookAt(bool ignored = false);
    // From eye, at and the twist (0x710023e80c).
    void calcAim(bool ignored = false);
    // From eye and the rotation (0x710023f490).
    void calcRotCam(bool ignored = false);
    // From at, the target rotation and the target distance (0x710023d100).
    void calcTarget(bool ignored = false);

    nn::util::Vector3f m_Eye;
    nn::util::Vector3f m_At;
    nn::util::Vector3f m_Up;
    f32 m_TwistDeg;
    f32 m_TwistRad;
    u8 pad_38[0x40 - 0x38];
    nn::util::Vector3f m_RotDeg;
    nn::util::Vector3f m_RotRad;
    nn::util::Vector3f m_TargetRotDeg;
    nn::util::Vector3f m_TargetRotRad;
    f32 m_TargetDistance;
    u8 pad_84[0x90 - 0x84];
    // Offsets applied on top of the view.
    math::Vec3 m_ExtPosOffset;
    math::Vec3 m_ExtTargetRotDegOffset;
    f32 m_ExtTargetDistanceScale;
    u8 pad_b4[0xf0 - 0xb4];
};

// The screen shakes (0x90 bytes): four channels.
class Shake {
public:
    enum Type {
        TYPE_DEFAULT = 0,
        TYPE_WIND = 2,
    };
    enum Mode {
        MODE_DEFAULT = 0,
        MODE_BLUR = 1,
    };

    struct Channel {
        s32 m_Type;
        // Frames left; -1 when the channel is stopped.
        f32 m_Count;
        f32 m_Frames;
        f32 m_Width;
        f32 m_Height;
        u8 pad_14[0x18 - 0x14];
    };

    u8 pad_0[4];
    Channel m_Channels[4];
    u8 pad_64[0x80 - 0x64];
    s32 m_Mode;
    u8 pad_84[0x90 - 0x84];
};

// What a scene hands the renderer for each of its passes (0xf0 bytes, copied whole; the
// contents are not mapped).
struct RenderView {
    u8 pad_0[0xf0];
};

class Viewproj {
public:
    virtual ~Viewproj();  // 0x7100240110

    // The screen position of `world` (-1 to 1 across the screen), with and without the effect
    // offsets; false when it is behind the camera (0x71002403bc, 0x71002404ec).
    bool calcScreenPos(math::Vec3* screen, const math::Vec3& world);
    bool calcScreenPosNoEft(math::Vec3* screen, const math::Vec3& world);
    // Copies the view and projection to `target` (0x710024026c).
    void copyTo(Viewproj* target);

    u8 pad_8[0x110 - 0x8];
    RenderView m_RenderView;  // 0x110
    Projection* m_Projection;
    View* m_View;
    Shake* m_Shake;
};

}  // namespace cam
}  // namespace gfx
