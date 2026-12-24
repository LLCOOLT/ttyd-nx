#pragma once

// gfx::cam::Viewproj: a view and a projection, the base of the renderer's cameras (gfx::Camera) and of the
// field camera's states (wld::cam::MainCamera, wld::cam::Manager). The names of its parts, Projection, View
// and Shake, and of their members are invented. The parts write the Viewproj's matrices through pointers to
// them.

#include "math/matrix.h"
#include "nn/g3d/g3d_ViewVolume.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace gfx {
namespace cam {

/**
 * What a scene hands the renderer for each of its passes (0xf0 bytes, copied whole): the camera's g3d view
 * volume, which the projection sets.
 */
struct RenderView : public nn::g3d::ViewVolume {};
static_assert(sizeof(RenderView) == 0xf0, "RenderView layout");

/**
 * The projection (0xd0 bytes). Each setType* call writes the projection matrix, the view-projection product
 * (view * projection) and the render view's volume.
 */
class Projection {
public:
    Projection(const math::Mtx43* viewMtx, const math::Mtx43* invViewMtx, math::Mtx44* projMtx,
               math::Mtx44* viewProjMtx, RenderView* renderView);

    /** Applies the zoom to the volume: works out m_ZoomResult and moves the four sides. */
    void calcZoom(f32* left, f32* right, f32* bottom, f32* top);
    /** Makes it an orthographic projection. `ignored` is never read (the scripts pass true). */
    void setTypeToOrtho(bool ignored);
    /**
     * Makes it a perspective projection from m_FovyRad and m_Aspect. `ignored` is never read (the scripts
     * pass false).
     */
    void setTypeToPerspective(bool ignored);
    /** Zooms into part of the screen. */
    void setZoom(f32 centerX, f32 centerY, f32 scale, f32 alpha, bool clipping) {
        m_ZoomCenterX = centerX;
        m_ZoomCenterY = centerY;
        m_ZoomScale = scale;
        m_ZoomAlpha = alpha;
        m_ZoomClipping = clipping;
    }
    void setFovyScale(f32 scale) { m_FovyScale = scale; }
    /** Sets a perspective projection. */
    void setPerspective(f32 fovyDeg, f32 aspect, f32 near, f32 far) {
        m_Near = near;
        m_Far = far;
        m_Aspect = aspect;
        m_FovyDeg = fovyDeg;
        m_FovyRad = nn::util::DegreeToRadian(fovyDeg);
        setTypeToPerspective(false);
    }
    /** Sets an orthographic projection. */
    void setOrtho(f32 left, f32 right, f32 bottom, f32 top, f32 near, f32 far) {
        m_OrthoLeft = left;
        m_OrthoRight = right;
        m_OrthoBottom = bottom;
        m_OrthoTop = top;
        m_Near = near;
        m_Far = far;
        setTypeToOrtho(false);
    }
    /** Takes the zoom off. */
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
    // Scales m_FovyRad in the perspective matrix.
    f32 m_FovyScale;
    bool m_IsPerspective;
    u8 pad_29[0x30 - 0x29];
    // The Viewproj's matrices and render view.
    const math::Mtx43* m_ViewMtx;
    const math::Mtx43* m_InvViewMtx;
    math::Mtx44* m_ProjMtx;
    math::Mtx44* m_ViewProjMtx;
    RenderView* m_RenderView;
    // A zoom into part of the screen.
    f32 m_ZoomCenterX;
    f32 m_ZoomCenterY;
    f32 m_ZoomScale;
    f32 m_ZoomAlpha;
    bool m_ZoomClipping;
    u8 pad_69[0x70 - 0x69];
    // The zoom worked out from the members above: centre x and y, and the scale.
    math::Vec3 m_ZoomResult;
    f32 m_OffsetX;
    f32 m_OffsetY;
    f32 m_OffsetScale;
    u8 pad_8c[0x90 - 0x8c];
    // The projection matrix without the zoom.
    math::Mtx44 m_BaseProjMtx;
};
static_assert(sizeof(Projection) == 0xd0, "Projection layout");

/**
 * The view (0xf0 bytes): set by any of its parametrisations, after which one of the calc* members works out
 * the others and the matrices. Their callers pass a second argument that they never read.
 */
class View {
public:
    View(math::Mtx43* viewMtx, math::Mtx43* invViewMtx, const math::Mtx44* projMtx,
         math::Mtx44* viewProjMtx, RenderView* renderView, Projection* projection);

    /** Works the view out from the eye, the look-at point and the up vector. */
    void calcLookAt(bool ignored = false);
    /** Works the view out from the eye, the look-at point and the twist. */
    void calcAim(bool ignored = false);
    /** Works the view out from the eye and the rotation. */
    void calcRotCam(bool ignored = false);
    /** Works the view out from the look-at point, the target rotation and the target distance. */
    void calcTarget(bool ignored = false);
    /** Sets eye and the rotation in radians, then calcRotCam. */
    void setRotCamRad(const math::Vec3& eye, const math::Vec3& rotRad);
    /** Takes the target rotation in degrees (m_TargetRotDeg), then calcTarget. */
    void calcTargetDeg(bool ignored = false);
    /**
     * The eye, up and at moved by the Ext offsets; false (and nothing written) when the offsets are all zero
     * and the distance scale is 1.
     */
    bool getExtLookAt(math::Vec3* eye, math::Vec3* up, math::Vec3* at) const;
    /**
     * The eye in the world (through the inverse of the look-at matrix with the shake) and the direction it
     * looks in.
     */
    void getEyeAndDir(math::Vec3* eye, math::Vec3* dir) const;
    /** The direction the view looks in. */
    nn::util::Vector3fType getDir() const;
    /** Writes the matrices and the render view from the look-at that the calc* members set up. */
    inline void updateMatrices();
    /** Sets the offset of the eye that is applied on top of the view. */
    void setExtPosOffset(const nn::util::Vector3f& offset) { m_ExtPosOffset._v = offset._v; }
    /** Sets the turn about the look-at point that is applied on top of the view, in degrees. */
    void setExtTargetRotDegOffset(const nn::util::Vector3f& offset) { m_ExtTargetRotDegOffset._v = offset._v; }
    /** Sets the factor of the distance to the look-at point that is applied on top of the view. */
    void setExtTargetDistanceScale(f32 scale) { m_ExtTargetDistanceScale = scale; }
    /** Sets at, the target rotation in degrees and the target distance, then calcTarget. */
    void setTargetDeg(const nn::util::Vector3f& at, const nn::util::Vector3f& targetRotDeg, f32 targetDistance) {
        m_At = at;
        m_TargetRotDeg = targetRotDeg;
        m_TargetDistance = targetDistance;
        calcTargetDeg();
    }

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
    u8 pad_b4[0xb8 - 0xb4];
    // The Viewproj's matrices and render view, written by the calc* members.
    math::Mtx43* m_ViewMtx;
    math::Mtx43* m_InvViewMtx;
    const math::Mtx44* m_ProjMtx;
    math::Mtx44* m_ViewProjMtx;
    // Added to the view matrix's translation when set (the Shake's offset).
    const math::Vec3* m_ShakeOffset;
    RenderView* m_RenderView;
    Projection* m_Projection;
};
static_assert(sizeof(View) == 0xf0, "View layout");

/** The screen shakes (0x90 bytes): four channels. */
class Shake {
public:
    /** The kind of a shake. */
    enum Type {
        TYPE_DEFAULT = 0,
        TYPE_FADE = 1,  // fades out over its last frames; nothing found sets it
        TYPE_WIND = 2,
    };
    enum Mode {
        MODE_DEFAULT = 0,
        MODE_BLUR = 1,
    };

    Shake();

    /** Steps the channels by `step` frames and works out m_Offset. */
    void calc(f32 step);

    /** One shake of the view: its kind, its length and its size. */
    struct Channel {
        s32 m_Type;
        // Frames left; -1 when the channel is stopped.
        f32 m_Count;
        f32 m_Frames;
        f32 m_Width;
        f32 m_Height;
        f32 m_Phase;
    };

    bool m_Paused;
    Channel m_Channels[4];
    f32 m_Time;
    u8 pad_68[0x70 - 0x68];
    // The current offset, added to the view (View::m_ShakeOffset).
    math::Vec3 m_Offset;
    s32 m_Mode;
    bool m_Blurring;
    u8 pad_85[0x90 - 0x85];
};
static_assert(sizeof(Shake) == 0x90, "Shake layout");

/** A view and a projection with their matrices: the base of gfx::Camera and of the field camera's states. */
class Viewproj {
public:
    Viewproj();
    virtual ~Viewproj();

    /**
     * The screen position of `world` (-1 to 1 across the screen), with and without the effect offsets; false
     * when it is behind the camera.
     */
    bool calcScreenPos(math::Vec3* screen, const math::Vec3& world);
    bool calcScreenPosNoEft(math::Vec3* screen, const math::Vec3& world);
    /**
     * The screen position the message windows place themselves by (only msg calls it): a point behind the
     * near plane is first moved onto it along the line to the view's target.
     */
    bool calcScreenPosForMessage(math::Vec3* screen, const math::Vec3& world);
    /** The world position of screen point `screen` (x and y, -1 to 1) at depth `depth` (0 to 1). */
    bool calcWorldPos(math::Vec3* world, const math::Vec3& screen, f32 depth);
    /**
     * Blends the views and projections of `from` and `to` by `rate` (`zoomRate` for the zoom when
     * `separateZoom`) into this one.
     */
    void lerp(const Viewproj* from, const Viewproj* to, f32 rate, f32 zoomRate, bool separateZoom);
    /** Copies the view and projection of `source` into this one. */
    void copyTo(Viewproj* source);

    u8 pad_8[0x10 - 0x8];
    // The view matrix and the projection matrix (calcScreenPos transforms by both).
    math::Mtx43 m_ViewMtx;
    math::Mtx43 m_InvViewMtx;
    math::Mtx44 m_ProjMtx;
    math::Mtx44 m_ViewProjMtx;
    RenderView m_RenderView;  // 0x110
    Projection* m_Projection;
    View* m_View;
    Shake* m_Shake;
};
static_assert(sizeof(Viewproj) == 0x220, "Viewproj layout");
static_assert(offsetof(Viewproj, m_RenderView) == 0x110, "Viewproj layout");

}  // namespace cam
}  // namespace gfx
