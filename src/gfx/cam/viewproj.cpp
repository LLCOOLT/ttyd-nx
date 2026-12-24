// gfx::cam::Viewproj, a view and a projection, and its parts View, Projection and Shake: the matrices of
// every camera, the camera's shake, and the way from the world to the screen and back.
#include "gfx/cam/viewproj.h"
#include "fake.h"

#include <cmath>

#include "sys/system.h"

#include "nn/util/util_MathEst.h"
#include "nn/util/util_Vector.h"

namespace gfx {
namespace cam {

/** A rotation from degrees to radians and back, component by component. */
static math::Vec3 DegreeToRadian(const nn::util::Vector3f& deg) {
    math::Vec3 v(deg);
    return math::Vec3(nn::util::DegreeToRadian(v.get_x()), nn::util::DegreeToRadian(v.get_y()),
                      nn::util::DegreeToRadian(v.get_z()));
}

/** The three angles of a vector, in degrees instead of radians. */
static math::Vec3 RadianToDegree(const nn::util::Vector3f& rad) {
    math::Vec3 v(rad);
    return math::Vec3(nn::util::RadianToDegree(v.get_x()), nn::util::RadianToDegree(v.get_y()),
                      nn::util::RadianToDegree(v.get_z()));
}

Projection::Projection(const math::Mtx43* viewMtx, const math::Mtx43* invViewMtx, math::Mtx44* projMtx,
                       math::Mtx44* viewProjMtx, RenderView* renderView)
    : m_FovyScale(1.0f),
      m_IsPerspective(true),
      m_ViewMtx(viewMtx),
      m_InvViewMtx(invViewMtx),
      m_ProjMtx(projMtx),
      m_ViewProjMtx(viewProjMtx),
      m_RenderView(renderView),
      m_ZoomCenterX(0.0f),
      m_ZoomCenterY(0.0f),
      m_ZoomScale(1.0f),
      m_ZoomAlpha(1.0f),
      m_ZoomClipping(false),
      m_ZoomResult(0.0f, 0.0f, 1.0f),
      m_OffsetX(0.0f),
      m_OffsetY(0.0f),
      m_OffsetScale(1.0f) {
    m_OrthoLeft = -1.0f;
    m_OrthoRight = 1.0f;
    m_OrthoBottom = -1.0f;
    m_OrthoTop = 1.0f;
    m_Near = -100.0f;
    m_Far = 100.0f;
    setTypeToOrtho(false);
    m_FovyDeg = 45.0f;
    m_Aspect = 16.0f / 9.0f;
    m_Near = 1.0f;
    m_Far = 1000.0f;
    m_FovyRad = nn::util::DegreeToRadian(m_FovyDeg);
    setTypeToPerspective(false);
}

/**
 * The SDK's MatrixOrthographicOffCenterRightHanded and MatrixMultiply (4x3 by 4x4), as the projection uses
 * them.
 */
static void OrthoMtx(nn::util::MatrixRowMajor4x4fType* out, f32 left, f32 right, f32 bottom, f32 top, f32 nearClip, f32 farClip) {
    f32 rcpWidth = 1.0f / (right - left);
    f32 rcpHeight = 1.0f / (top - bottom);
    f32 rcpDepth = -1.0f / (farClip - nearClip);
    float32x4_t zero = nn::util::neon::VectorZero();
    float32x4x4_t m = {{vsetq_lane_f32(rcpWidth + rcpWidth, zero, 0),
                        vsetq_lane_f32(rcpHeight + rcpHeight, zero, 1),
                        vsetq_lane_f32(rcpDepth, zero, 2),
                        nn::util::neon::VectorSet(rcpWidth * -(left + right), rcpHeight * -(bottom + top),
                                                  rcpDepth * nearClip, 1.0f)}};
    out->_m = m;
}

/**
 * view * projection: the 4x3 matrix's first three rows taken as four-component rows, then its translation.
 */
static void ViewProjMtx(nn::util::MatrixRowMajor4x4fType* out, float32x4x4_t view, float32x4x4_t projection) {
    float32x4x4_t r;
    for (s32 i = 0; i < 3; i++) {
        r.val[i] = nn::util::neon::Vector4Transform(view.val[i], projection);
    }
    r.val[3] = nn::util::neon::VectorTransform(view.val[3], projection);
    out->_m = r;
}

/**
 * Narrows the projection's window to the screen zoom, blended in by m_ZoomAlpha. With m_ZoomClipping the
 * zoomed part is kept inside the screen. m_ZoomResult keeps the zoom's centre and half size.
 */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void Projection::calcZoom(f32* left, f32* right, f32* bottom, f32* top) {
    if (m_ZoomAlpha == 0.0f || (m_ZoomCenterX == 0.0f && m_ZoomCenterY == 0.0f && m_ZoomScale == 1.0f)) {
        m_ZoomResult = math::Vec3(0.0f, 0.0f, 1.0f);
        // FAKE: FAKE_BARRIER has no effect; it keeps the two results apart.
        FAKE_BARRIER();
        return;
    }
    // From no zoom (centre 0, scale 1) to the zoom, by m_ZoomAlpha.
    f32 toX = 0.0f + m_ZoomCenterX;
    f32 toY = 0.0f + m_ZoomCenterY;
    f32 rate = 1.0f - m_ZoomAlpha;
    f32 x = rate * 0.0f + m_ZoomAlpha * toX;
    f32 y = rate * 0.0f + m_ZoomAlpha * toY;
    f32 invScale = 1.0f / m_ZoomScale;
    f32 scale = 1.0f / (rate + m_ZoomAlpha * invScale);
    math::Vec3 zoom(nn::util::neon::VectorSetLanes(x, y, scale));
    f32 half = 1.0f / scale;
    f32 zoomLeft = x - half;
    f32 zoomRight = x + half;
    f32 zoomTop = y + half;
    f32 zoomBottom = y - half;
    if (scale > 1.0f && m_ZoomClipping) {
        // Keep the zoomed part inside the screen.
        f32 shiftX = -1.0f - zoomLeft;
        if (shiftX < 0.0f) {
            shiftX = 1.0f - zoomRight;
            if (shiftX > 0.0f) {
                shiftX = 0.0f;
            }
        }
        f32 shiftY = 1.0f - zoomTop;
        if (shiftY > 0.0f) {
            shiftY = -1.0f - zoomBottom;
            if (shiftY < 0.0f) {
                shiftY = 0.0f;
            }
        }
        zoom.set_x(x + shiftX);
        zoom.set_y(y + shiftY);
        zoomLeft += shiftX;
        zoomRight += shiftX;
        zoomTop += shiftY;
        zoomBottom += shiftY;
    }
    f32 width = *right - *left;
    f32 centerX = (*right + *left) * 0.5f;
    f32 height = *top - *bottom;
    f32 centerY = (*top + *bottom) * 0.5f;
    *left = centerX + zoomLeft * width * 0.5f;
    *right = centerX + zoomRight * width * 0.5f;
    *top = centerY + zoomTop * height * 0.5f;
    *bottom = centerY + zoomBottom * height * 0.5f;
    m_ZoomResult._v = nn::util::neon::VectorSetLanes(zoom.get_x(), zoom.get_y(), half);
}

/** Makes it an orthographic projection. Its callers pass an argument it never reads (the natives true). */
void Projection::setTypeToOrtho(bool ignored) {
    m_IsPerspective = false;
    OrthoMtx(&m_BaseProjMtx, m_OrthoLeft, m_OrthoRight, m_OrthoBottom, m_OrthoTop, m_Near, m_Far);
    calcZoom(&m_OrthoLeft, &m_OrthoRight, &m_OrthoBottom, &m_OrthoTop);
    OrthoMtx(m_ProjMtx, m_OrthoLeft, m_OrthoRight, m_OrthoBottom, m_OrthoTop, m_Near, m_Far);
    ViewProjMtx(m_ViewProjMtx, m_ViewMtx->_m, m_ProjMtx->_m);
    // FAKE: a local, so that the matrix is read before m_RenderView.
    const math::Mtx43& viewToWorld = *m_InvViewMtx;
    m_RenderView->SetOrtho(m_OrthoTop, m_OrthoBottom, m_OrthoLeft, m_OrthoRight, m_Near, m_Far, viewToWorld);
}

View::View(math::Mtx43* viewMtx, math::Mtx43* invViewMtx, const math::Mtx44* projMtx, math::Mtx44* viewProjMtx,
           RenderView* renderView, Projection* projection)
    : m_Eye(math::Vec3(0.0f, 1.5f, 7.5f)),
      m_At(math::Vec3(0.0f, 1.5f, 0.0f)),
      m_Up(math::Vec3(0.0f, 1.0f, 0.0f)),
      m_TwistDeg(0.0f),
      m_TwistRad(0.0f),
      m_RotDeg(),
      m_RotRad(),
      m_TargetRotDeg(),
      m_TargetRotRad(),
      m_TargetDistance(1.0f),
      m_ExtTargetDistanceScale(1.0f),
      m_ViewMtx(viewMtx),
      m_InvViewMtx(invViewMtx),
      m_ProjMtx(projMtx),
      m_ViewProjMtx(viewProjMtx),
      m_ShakeOffset(nullptr),
      m_RenderView(renderView),
      m_Projection(projection) {
    calcLookAt(false);
}

/** Sets the eye and the camera's rotation in radians, then runs calcRotCam. */
void View::setRotCamRad(const math::Vec3& eye, const math::Vec3& rotRad) {
    m_Eye = eye;
    m_RotRad = rotRad;
    m_RotDeg = RadianToDegree(m_RotRad);
    calcRotCam(false);
}

/** Sets the rotation around the target in radians from the one in degrees, then runs calcTarget. */
void View::calcTargetDeg(bool ignored) {
    m_TargetRotRad._v = nn::util::neon::VectorSetLanes(nn::util::DegreeToRadian(m_TargetRotDeg.GetX()),
                                                       nn::util::DegreeToRadian(m_TargetRotDeg.GetY()),
                                                       nn::util::DegreeToRadian(m_TargetRotDeg.GetZ()));
    calcTarget(false);
}

/** Copies the view and projection of `source` into this one. */
void Viewproj::copyTo(Viewproj* source) {
    m_View->setExtTargetDistanceScale(source->m_View->m_ExtTargetDistanceScale);
    m_View->setExtTargetRotDegOffset(source->m_View->m_ExtTargetRotDegOffset);
    m_View->setExtPosOffset(source->m_View->m_ExtPosOffset);
    const View* view = source->m_View;
    m_View->setTargetDeg(view->m_At, view->m_TargetRotDeg, view->m_TargetDistance);

    Projection* target = m_Projection;
    const Projection* projection = source->m_Projection;
    target->setZoom(projection->m_ZoomCenterX, projection->m_ZoomCenterY, projection->m_ZoomScale,
                    projection->m_ZoomAlpha, projection->m_ZoomClipping);
    m_Projection->setFovyScale(source->m_Projection->m_FovyScale);
    projection = source->m_Projection;
    if (projection->m_IsPerspective) {
        m_Projection->setPerspective(projection->m_FovyDeg, projection->m_Aspect, projection->m_Near,
                                     projection->m_Far);
    } else {
        m_Projection->setOrtho(projection->m_OrthoLeft, projection->m_OrthoRight, projection->m_OrthoBottom,
                               projection->m_OrthoTop, projection->m_Near, projection->m_Far);
    }
}

/**
 * `world` through the view matrix and `projMtx` to the screen, divided by w; false when it is outside the
 * near and far planes or w is 0.
 */
inline bool CalcScreenPos(math::Vec3* screen, const math::Vec3& world, const math::Mtx43& viewMtx,
                          const math::Mtx44& projMtx, Projection* const& projection) {
    f32 x = world.get_x();
    f32 y = world.get_y();
    f32 z = world.get_z();
    const float32x4x4_t v = viewMtx._m;
    f32 viewZ = v.val[3][2] + (x * v.val[0][2] + y * v.val[1][2] + z * v.val[2][2]);
    f32 near = projection->m_Near;
    f32 far = projection->m_Far;
    f32 depth = -viewZ;
    if ((depth < near) | (depth >= far)) {
        return false;
    }
    const float32x4x4_t& p = projMtx._m;
    float32x4_t p3 = p.val[3];
    float32x4_t p2 = p.val[2];
    float32x4_t p0 = p.val[0];
    float32x4_t p1 = p.val[1];
    f32 viewX = v.val[3][0] + (x * v.val[0][0] + y * v.val[1][0] + z * v.val[2][0]);
    f32 vy012 = x * v.val[0][1] + y * v.val[1][1] + z * v.val[2][1];
    f32 viewY = vy012 + v.val[3][1];
    f32 w01 = viewX * p0[3] + viewY * p1[3];
    f32 w = (viewZ * p2[3] + w01) + p3[3];
    // Left as it is when w is 0.
    if (!(w == 0.0f)) {
        f32 inv = 1.0f / w;
        f32 cx = viewX * p0[0] + viewY * p1[0];
        f32 clipX = (viewZ * p2[0] + cx) + p3[0];
        f32 cy = viewX * p0[1] + viewY * p1[1];
        f32 clipY = (viewZ * p2[1] + cy) + p3[1];
        f32 cz = viewX * p0[2] + viewY * p1[2];
        f32 clipZ = (viewZ * p2[2] + cz) + p3[2];
        *screen = math::Vec3(clipX * inv, clipY * inv, clipZ * inv);
    }
    return w != 0.0f;
}

/**
 * The screen position of `world` (-1 to 1 across the screen), with and without the effect offsets; false when
 * it is behind the camera.
 */
bool Viewproj::calcScreenPos(math::Vec3* screen, const math::Vec3& world) {
    return CalcScreenPos(screen, world, m_ViewMtx, m_ProjMtx, m_Projection);
}

/** The place of `world` on the screen without the camera effects (shake). */
bool Viewproj::calcScreenPosNoEft(math::Vec3* screen, const math::Vec3& world) {
    return CalcScreenPos(screen, world, m_ViewMtx, m_Projection->m_BaseProjMtx, m_Projection);
}

Viewproj::Viewproj() {
    m_Projection = new Projection(&m_ViewMtx, &m_InvViewMtx, &m_ProjMtx, &m_ViewProjMtx, &m_RenderView);
    m_View = new View(&m_ViewMtx, &m_InvViewMtx, &m_ProjMtx, &m_ViewProjMtx, &m_RenderView, m_Projection);
    m_Shake = new Shake;
    m_View->m_ShakeOffset = &m_Shake->m_Offset;
}

Viewproj::~Viewproj() {
    delete m_Shake;
    delete m_View;
    delete m_Projection;
}

/** `v` scaled to a length of 1 (left as it is when it is zero). */
static math::Vec3 Normalized(math::Vec3 v) {
    v.Normalize();
    return v;
}

/**
 * A frustum from its sides at the near plane (the SDK's MatrixPerspectiveOffCenterRightHanded, as the
 * projection uses it).
 */
static void FrustumMtx(nn::util::MatrixRowMajor4x4fType* out, f32 left, f32 right, f32 bottom, f32 top, f32 nearClip,
                       f32 farClip) {
    f32 rcpWidth = 1.0f / (right - left);
    f32 rcpHeight = 1.0f / (top - bottom);
    f32 rcpDepth = -1.0f / (farClip - nearClip);
    float32x4_t zero = nn::util::neon::VectorZero();
    float32x4x4_t m = {{vsetq_lane_f32((nearClip + nearClip) * rcpWidth, zero, 0),
                        vsetq_lane_f32((nearClip + nearClip) * rcpHeight, zero, 1),
                        nn::util::neon::VectorSet((left + right) * rcpWidth, (bottom + top) * rcpHeight,
                                                  farClip * rcpDepth, -1.0f),
                        vsetq_lane_f32(nearClip * farClip * rcpDepth, zero, 2)}};
    out->_m = m;
}

/**
 * Makes it a perspective projection from m_FovyRad and m_Aspect; the argument is not read either (the natives
 * pass false).
 */
void Projection::setTypeToPerspective(bool ignored) {
    m_IsPerspective = true;
    f32 top = m_Near * nn::util::TanEst(m_FovyRad * m_FovyScale * 0.5f);
    f32 bottom = -top;
    f32 right = m_Aspect * top;
    f32 left = -right;
    FrustumMtx(&m_BaseProjMtx, left, right, bottom, top, m_Near, m_Far);
    calcZoom(&left, &right, &bottom, &top);
    FrustumMtx(m_ProjMtx, left, right, bottom, top, m_Near, m_Far);
    ViewProjMtx(m_ViewProjMtx, m_ViewMtx->_m, m_ProjMtx->_m);
    const math::Mtx43& viewToWorld = *m_InvViewMtx;
    m_RenderView->SetFrustum(top, bottom, left, right, m_Near, m_Far, viewToWorld);
}

/** Steps the channels by `step` frames and works out m_Offset. */
void Shake::calc(f32 step) {
    if (m_Blurring || step == 0.0f) {
        return;
    }
    f32 maxWidth = 0.0f;
    f32 height = 0.0f;
    f32 width = 0.0f;
    f32 maxHeight = 0.0f;
    // FAKE: the pragma keeps the loop from being unrolled; the pointer beside the index and the second
    // counter only change how the compiler sees the loop.
    Channel* p = m_Channels;
    s32 j = 0;
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < 4; i++, p++, j++) {
        Channel& channel = *p;
        if (!(channel.m_Count >= 0.0f)) {
            continue;
        }
        // FAKE: the sizes are read before the switch and again after it, which keeps the branches.
        f32 chW = channel.m_Width;
        f32 chH = channel.m_Height;
        f32 rate = 1.0f;
        if (channel.m_Type == TYPE_FADE) {
            // Fades out over its last frames.
            if (channel.m_Count < channel.m_Frames) {
                rate = channel.m_Count / channel.m_Frames * 0.5f;
            }
        } else if (channel.m_Type == TYPE_WIND) {
            // A wind sways on a half sine of 6 seconds.
            if ((sys::GetActiveSystemFlags() & sys::SYSTEM_FLAG_MENU) == 0) {
                f32 phase = channel.m_Phase + step * 30.0f;
                if (phase >= 180.0f) {
                    phase -= 180.0f;
                }
                channel.m_Phase = phase;
                rate = nn::util::SinEst(nn::util::DegreeToRadian(phase));
            }
            (&m_Time)[j - i] = 0.0f;
        }
        f32 w = std::fabs(chW) * rate;
        if (maxWidth < w) {
            maxWidth = w;
            // FAKE: a volatile access, so that it stays where it is.
            width = rate * *const_cast<volatile f32*>(&channel.m_Width);
        }
        f32 h = std::fabs(chH) * rate;
        if (maxHeight < h) {
            maxHeight = h;
            height = rate * *const_cast<volatile f32*>(&channel.m_Height);
        }
        // FAKE: a volatile access, so that it stays where it is.
        f32 count = *const_cast<volatile f32*>(&channel.m_Count);
        if (count > 0.0f) {
            count -= step;
            channel.m_Count = count;
            if (count <= 0.0f) {
                channel.m_Count = -1.0f;
            }
        }
    }
    f32 time;
    if (width == 0.0f && height == 0.0f) {
        m_Offset.set_x(0.0f);
        m_Offset.set_y(0.0f);
        time = 0.0f;
    } else {
        if (m_Mode == MODE_BLUR) {
            // Four frames: +, 0, -, 0, four times as wide.
            width *= 4.0f;
            height *= 4.0f;
            s32 frame = static_cast<s32>(m_Time) & 3;
            if (frame == 2) {
                width = -width;
                height = -height;
            } else if (frame != 0) {
                width = 0.0f;
                height = 0.0f;
            }
        } else if (static_cast<s32>(m_Time) & 1) {
            width = -width;
            height = -height;
        }
        m_Offset.set_x(width);
        m_Offset.set_y(height);
        time = step > 2.0f ? m_Time + 1.0f : step * 0.5f + m_Time;
    }
    m_Time = time;
    if (m_Paused) {
        m_Offset.set_x(0.0f);
        m_Offset.set_y(0.0f);
    }
}

/**
 * The eye, up and at moved by the Ext offsets; false (and nothing written) when the offsets are all zero and
 * the distance scale is 1.
 */
bool View::getExtLookAt(math::Vec3* eye, math::Vec3* up, math::Vec3* at) const {
    if (m_ExtPosOffset.get_x() == 0.0f && m_ExtPosOffset.get_y() == 0.0f && m_ExtPosOffset.get_z() == 0.0f &&
        m_ExtTargetRotDegOffset.get_x() == 0.0f && m_ExtTargetRotDegOffset.get_y() == 0.0f &&
        m_ExtTargetRotDegOffset.get_z() == 0.0f && m_ExtTargetDistanceScale == 1.0f) {
        return false;
    }
    // The target moved by the position offset, and the eye around it at the rotation and
    // distance with their offsets.
    at->_v = (m_ExtPosOffset + m_At)._v;
    math::Vec3 rot = math::Vec3(m_TargetRotDeg) + m_ExtTargetRotDegOffset;
    f32 distance = m_TargetDistance * m_ExtTargetDistanceScale;
    f32 pitch = nn::util::DegreeToRadian(rot.get_x());
    f32 sinPitch, cosPitch;
    nn::util::SinCosEst(&sinPitch, &cosPitch, pitch);
    f32 yaw = nn::util::DegreeToRadian(rot.get_y());
    f32 sinYaw, cosYaw;
    nn::util::SinCosEst(&sinYaw, &cosYaw, yaw);
    f32 horizontal = distance * cosPitch;
    eye->set_x(at->get_x() + horizontal * sinYaw);
    eye->set_y(at->get_y() + distance * sinPitch);
    eye->set_z(at->get_z() + horizontal * cosYaw);
    // The up vector: the camera's up turned by the twist around the view direction (the side
    // vector is horizontal, so it adds nothing to y).
    math::Vec3 dir = (*eye - *at) / distance;
    math::Vec3 side(dir.get_z(), 0.0f, -dir.get_x());
    dir.Normalize();
    side.Normalize();
    math::Vec3 upright = dir.Cross(side);
    f32 twist = nn::util::DegreeToRadian(-rot.get_z());
    f32 sin, cos;
    nn::util::SinCosEst(&sin, &cos, twist);
    *up = math::Vec3(upright.get_x() * cos - side.get_x() * sin, upright.get_y() * cos,
                     upright.get_z() * cos - side.get_z() * sin);
    return true;
}

/** The translation row of the inverse of `m` (nn::util::neon::MatrixInverse4x3 written out). */
static inline float32x4_t InverseTranslation(float32x4x4_t m) {
    using namespace nn::util::neon;
    using namespace nn::util::neon::detail;
    float32x4_t r1_yzxw = VectorSwizzle(m.val[1], SwizzleYZ, SwizzleXW);
    float32x4_t r1_zxyw = VectorSwizzle(m.val[1], SwizzleZX, SwizzleYW);
    float32x2_t r2_zx = VectorSwizzle2(m.val[2], SwizzleZX);
    float32x2_t r2_yw = VectorSwizzle2(m.val[2], SwizzleYW);
    float32x2_t r2_yz = VectorSwizzle2(m.val[2], SwizzleYZ);
    float32x2_t r2_xw = VectorSwizzle2(m.val[2], SwizzleXW);
    float32x4_t r2_zxyw = vcombine_f32(r2_zx, r2_yw);
    float32x4_t r2_yzxw = vcombine_f32(r2_yz, r2_xw);
    float32x4_t p0 = vmulq_f32(vmulq_f32(m.val[0], r1_yzxw), r2_zxyw);
    // FAKE: __builtin_annotation has no effect; it keeps the order of the multiplications.
    uint64x2_t m0u = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t m0u_ann = {__builtin_annotation(vgetq_lane_u64(m0u, 0), "fake"),
                          __builtin_annotation(vgetq_lane_u64(m0u, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(m0u_ann);
    uint64x2_t r2u = vreinterpretq_u64_f32(r2_yzxw);
    // FAKE: __builtin_annotation has no effect; it keeps the order of the multiplications.
    uint64x2_t r2u_ann = {__builtin_annotation(vgetq_lane_u64(r2u, 0), "fake"),
                          __builtin_annotation(vgetq_lane_u64(r2u, 1), "fake")};
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), vreinterpretq_f32_u64(r2u_ann));
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);

    float32x4x4_t t;
    MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = VectorSwizzle(t.val[1], SwizzleYZ, SwizzleXW);
    float32x4_t t2_zxyw = VectorSwizzle(t.val[2], SwizzleZX, SwizzleYW);
    rcp = vmulq_f32(rcp, rcpStep2);
    float32x4_t t2_yzxw = VectorSwizzle(t.val[2], SwizzleYZ, SwizzleXW);
    float32x4_t t1_zxyw = VectorSwizzle(t.val[1], SwizzleZX, SwizzleYW);
    float32x4_t t0_zxyw = VectorSwizzle(t.val[0], SwizzleZX, SwizzleYW);
    float32x4_t t0_yzxw = VectorSwizzle(t.val[0], SwizzleYZ, SwizzleXW);
    float32x4_t c0 = vfmsq_f32(vmulq_f32(t1_yzxw, t2_zxyw), t2_yzxw, t1_zxyw);
    float32x4_t c1 = vfmsq_f32(vmulq_f32(t2_yzxw, t0_zxyw), t0_yzxw, t2_zxyw);
    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);

    float32x4_t row0 = vmulq_f32(rcp, c0);
    float32x4_t row1 = vmulq_f32(rcp, c1);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    return vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
}

/**
 * The eye in the world (through the inverse of the look-at matrix with the shake) and the direction it looks
 * in.
 */
void View::getEyeAndDir(math::Vec3* eye, math::Vec3* dir) const {
    // Left uninitialized and copied whole (lane 3 too) when there is no extra look-at.
    nn::util::Vector3f lookEye;
    nn::util::Vector3f lookUp;
    nn::util::Vector3f lookAt;
    if (!getExtLookAt(static_cast<math::Vec3*>(&lookEye), static_cast<math::Vec3*>(&lookUp),
                      static_cast<math::Vec3*>(&lookAt))) {
        lookEye = m_Eye;
        lookUp = m_Up;
        lookAt = m_At;
    }
    // math::Mtx43::LookAtRightHanded's body: negated eye up front, all three dots taken before the lane inserts.
    math::Mtx43 view;
    {
        using namespace nn::util::neon;
        float32x4_t eye = lookEye._v;
        f32 lengthSquared;
        float32x4_t axisZ = VectorNormalize(&lengthSquared, vsubq_f32(eye, lookAt._v));
        float32x4_t negEye = vnegq_f32(eye);
        float32x4_t axisX = VectorNormalize(&lengthSquared, VectorCross(lookUp._v, axisZ));
        float32x4_t axisY = VectorCross(axisZ, axisX);
        float32x2_t dotX = VectorDot(axisX, negEye);
        float32x2_t dotY = VectorDot(axisY, negEye);
        float32x2_t dotZ = VectorDot(axisZ, negEye);
        axisX = vsetq_lane_f32(vget_lane_f32(dotX, 1), axisX, 3);
        axisY = vsetq_lane_f32(vget_lane_f32(dotY, 1), axisY, 3);
        axisZ = vsetq_lane_f32(vget_lane_f32(dotZ, 1), axisZ, 3);
        MatrixTranspose4x3(&view._m, axisX, axisY, axisZ);
    }
    if (m_ShakeOffset != nullptr) {
        view.set_axis_w(view.get_axis_w() + *m_ShakeOffset);
    }
    eye->_v = InverseTranslation(view._m);
    dir->_v = Normalized(math::Vec3(lookAt) - math::Vec3(lookEye))._v;
}

/** The direction the camera looks in. */
nn::util::Vector3fType View::getDir() const {
    nn::util::Vector3fType eyeAndDir[2];
    getEyeAndDir(static_cast<math::Vec3*>(&eyeAndDir[0]), static_cast<math::Vec3*>(&eyeAndDir[1]));
    return eyeAndDir[1];
}

/** The inverse of a 4x3 matrix, all zero for a singular one. */
static inline float32x4x4_t InvLocal(float32x4x4_t m) {
    float32x4_t r1_yzxw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t r0_r1 = vmulq_f32(m.val[0], r1_yzxw);
    float32x4_t r2_zxyw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t p0 = vmulq_f32(r0_r1, r2_zxyw);
    float32x4_t r1_zxyw = nn::util::neon::VectorSwizzle(
        m.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t r2_yzxw = nn::util::neon::VectorSwizzle(
        m.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    // FAKE: FAKE_VALUE_FP has no effect; it keeps the order of the multiplications.
    float32x4_t r0 = m.val[0];
    FAKE_VALUE_FP(r0);
    float32x4_t p1 = vmulq_f32(vmulq_f32(r1_zxyw, r0), r2_yzxw);
    float32x4_t detTerm = vsubq_f32(p0, p1);
    float32x2_t detPair = vpadd_f32(vget_low_f32(detTerm), vget_high_f32(detTerm));
    float32x2_t det2 = vadd_f32(detPair, vdup_lane_f32(detPair, 1));
    float32x4_t det4 = vdupq_lane_f32(det2, 0);

    float32x4_t rcp = vrecpeq_f32(det4);
    rcp = vmulq_f32(rcp, vrecpsq_f32(rcp, det4));
    float32x4_t rcpStep2 = vrecpsq_f32(rcp, det4);
    uint32x4_t isZero = vceqq_f32(det4, vdupq_n_f32(0.0f));
    rcp = vmulq_f32(rcp, rcpStep2);

    float32x4x4_t t;
    nn::util::neon::MatrixTranspose4x3(&t, r0, m.val[1], m.val[2]);
    float32x4_t t1_yzxw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t2_zxyw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t t1_zxyw = nn::util::neon::VectorSwizzle(
        t.val[1], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x4_t c1 = vfmsq_f32(c1_mul, t0_yzxw, t2_zxyw);
    float32x4_t row1 = vmulq_f32(rcp, c1);

    float32x4_t c2 = vfmsq_f32(vmulq_f32(t1_zxyw, t0_yzxw), t1_yzxw, t0_zxyw);
    float32x4_t row2 = vmulq_f32(rcp, c2);
    float32x4_t tr = m.val[3];
    float32x4_t row3 = vmulq_laneq_f32(vnegq_f32(row0), tr, 0);
    row3 = vfmsq_laneq_f32(row3, row1, tr, 1);
    row3 = vfmsq_laneq_f32(row3, row2, tr, 2);

    float32x4x4_t inverse;
    inverse.val[0] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row0), isZero));
    inverse.val[1] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row1), isZero));
    inverse.val[2] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row2), isZero));
    inverse.val[3] = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(row3), isZero));
    return inverse;
}

/**
 * The view matrix from the eye and `back`, the vector from the target to the eye (the SDK's
 * MatrixLookAtRightHanded as math::Mtx43::LookAtRightHanded has it).
 */
static inline void LookAlong(float32x4x4_t* out, float32x4_t eye, float32x4_t back, float32x4_t up) {
    using namespace nn::util::neon;
    f32 lengthSquared;
    float32x4_t axisZ = VectorNormalize(&lengthSquared, back);
    float32x4_t negEye = vnegq_f32(eye);
    float32x4_t axisX = VectorNormalize(&lengthSquared, VectorCross(up, axisZ));
    float32x4_t axisY = VectorCross(axisZ, axisX);
    float32x2_t dotX = VectorDot(axisX, negEye);
    float32x2_t dotY = VectorDot(axisY, negEye);
    float32x2_t dotZ = VectorDot(axisZ, negEye);
    axisX = vsetq_lane_f32(vget_lane_f32(dotX, 1), axisX, 3);
    axisY = vsetq_lane_f32(vget_lane_f32(dotY, 1), axisY, 3);
    axisZ = vsetq_lane_f32(vget_lane_f32(dotZ, 1), axisZ, 3);
    MatrixTranspose4x3(out, axisX, axisY, axisZ);
}

/** The view matrix of a camera at `eye` that looks at `target`. */
static inline void LookAt(float32x4x4_t* out, float32x4_t eye, float32x4_t target, float32x4_t up) {
    LookAlong(out, eye, vsubq_f32(eye, target), up);
}

/** Writes the matrices and the render view from the look-at that the calc* members set up. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) void View::updateMatrices() {
    if (m_ShakeOffset != nullptr) {
        m_ViewMtx->set_axis_w(m_ViewMtx->get_axis_w() + *m_ShakeOffset);
    }
    ViewProjMtx(m_ViewProjMtx, m_ViewMtx->_m, m_ProjMtx->_m);
    static_cast<nn::util::MatrixRowMajor4x3fType&>(*m_InvViewMtx) = *m_ViewMtx;
    m_InvViewMtx->_m = InvLocal(m_InvViewMtx->_m);
    const math::Mtx43& invViewMtx = *m_InvViewMtx;
    Projection* projection = m_Projection;
    if (projection->m_IsPerspective) {
        // Without the fovy scale, unlike Projection::setTypeToPerspective.
        m_RenderView->SetPerspective(projection->m_FovyRad, projection->m_Aspect, projection->m_Near,
                                     projection->m_Far, invViewMtx);
    } else {
        m_RenderView->SetOrtho(projection->m_OrthoTop, projection->m_OrthoBottom, projection->m_OrthoLeft,
                               projection->m_OrthoRight, projection->m_Near, projection->m_Far, invViewMtx);
    }
}

/** Three angles in degrees as a vector in radians. */
static inline float32x4_t DegreeToRadianLanes(f32 x, f32 y, f32 z) {
    return nn::util::neon::VectorSetLanes(nn::util::DegreeToRadian(x), nn::util::DegreeToRadian(y),
                                          nn::util::DegreeToRadian(z));
}

/** Works out the eye from the target, the rotation around it and the distance, then the rest of the view. */
void View::calcTarget(bool ignored) {
    f32 distance = m_TargetDistance;
    if (distance == 0.0f) {
        return;
    }
    // The eye at the target rotation and distance from the target.
    f32 invDistance = 1.0f / distance;
    math::Vec3 rot(m_TargetRotDeg);
    f32 pitch = nn::util::DegreeToRadian(rot.get_x());
    f32 sinPitch, cosPitch;
    nn::util::SinCosEst(&sinPitch, &cosPitch, pitch);
    f32 yaw = nn::util::DegreeToRadian(rot.get_y());
    f32 sinYaw, cosYaw;
    nn::util::SinCosEst(&sinYaw, &cosYaw, yaw);
    f32 horizontal = distance * cosPitch;
    m_Eye._v = nn::util::neon::VectorSetLanes(m_At.GetX() + horizontal * sinYaw, m_At.GetY() + distance * sinPitch,
                                              m_At.GetZ() + horizontal * cosYaw);
    math::Vec3 offset = math::Vec3(m_Eye) - math::Vec3(m_At);
    math::Vec3 back(nn::util::neon::VectorMaskW((offset * invDistance)._v));
    // The up vector: the upright turned by the twist around the direction. The side vector is
    // horizontal, so it adds nothing to y; it is as long as the upright (neither has length 1).
    math::Vec3 side(back.get_z(), 0.0f, -back.get_x());
    math::Vec3 upright = Normalized(back).Cross(side);
    // The twist is the target rotation's roll, turned the other way.
    f32 twistDeg = -rot.get_z();
    f32 twistRad = nn::util::DegreeToRadian(twistDeg);
    m_TwistDeg = twistDeg;
    m_TwistRad = twistRad;
    f32 sinTwist, cosTwist;
    nn::util::SinCosEst(&sinTwist, &cosTwist, twistRad);
    m_Up._v = nn::util::neon::VectorSetLanes(cosTwist * upright.get_x() - sinTwist * side.get_x(),
                                             cosTwist * upright.get_y(),
                                             cosTwist * upright.get_z() - sinTwist * side.get_z());
    m_RotDeg._v = nn::util::neon::VectorSetLanes(-rot.get_x(), rot.get_y(), twistDeg);
    m_RotRad._v = nn::util::neon::VectorSetLanes(nn::util::DegreeToRadian(-rot.get_x()), yaw, twistRad);
    // The view matrix from the new look-at first, then again from the extra look-at if there is one.
    LookAt(&m_ViewMtx->_m, m_Eye._v, m_At._v, m_Up._v);
    {
        nn::util::Vector3f eye;
        nn::util::Vector3f up;
        nn::util::Vector3f at;
        if (getExtLookAt(static_cast<math::Vec3*>(&eye), static_cast<math::Vec3*>(&up),
                         static_cast<math::Vec3*>(&at))) {
            LookAt(&m_ViewMtx->_m, eye._v, at._v, up._v);
        }
    }
    updateMatrices();
}

/** The SDK's AtanEst polynomial for |x| <= 1. */
static inline float Poly(float x) {
    using namespace nn::util::detail;
    float x2 = x * x;
    float y = AtanCoefficients[0];
    y = x2 * y - AtanCoefficients[1];
    y = AtanCoefficients[2] + x2 * y;
    y = x2 * y - AtanCoefficients[3];
    y = AtanCoefficients[4] + x2 * y;
    y = x2 * y - AtanCoefficients[5];
    y = AtanCoefficients[6] + x2 * y;
    y = x2 * y - AtanCoefficients[7];
    y = x2 * y + 1.0f;
    return x * y;
}

/** nn::util::Atan2Est with the polynomial written out in each octant. */
// FAKE: always_inline, so that it is inlined at every use.
__attribute__((always_inline)) static inline float Atan2L(float y, float x) {
    if (x == 0.0f && y == 0.0f) {
        return 0.0f;
    }
    if (x >= 0.0f) {
        if (y >= 0.0f) {
            if (x >= y) {
                return Poly(y / x);
            }
            {
                float offset = nn::util::detail::FloatPiDivided2;
                return offset - Poly(x / y);
            }
        }
        y = -y;
        if (x >= y) {
            return -Poly(y / x);
        }
        {
            float offset = -nn::util::detail::FloatPiDivided2;
            return offset + Poly(x / y);
        }
    }
    x = -x;
    if (y >= 0.0f) {
        if (x >= y) {
            {
                float offset = nn::util::detail::FloatPi;
                return offset - Poly(y / x);
            }
        }
        {
            float offset = nn::util::detail::FloatPiDivided2;
            return offset + Poly(x / y);
        }
    }
    y = -y;
    if (x >= y) {
        {
            float offset = -nn::util::detail::FloatPi;
            return offset + Poly(y / x);
        }
    }
    {
        float offset = -nn::util::detail::FloatPiDivided2;
        return offset - Poly(x / y);
    }
}

/**
 * Works out the rotations and the distance from the eye, the target and the up vector, then the rest of the
 * view.
 */
void View::calcLookAt(bool ignored) {
    f32 distance = (math::Vec3(m_At) - math::Vec3(m_Eye)).Length();
    m_TargetDistance = distance;
    if (distance == 0.0f) {
        return;
    }
    math::Vec3 back = (math::Vec3(m_Eye) - math::Vec3(m_At)) / distance;
    f32 pitchDeg = nn::util::RadianToDegree(nn::util::AsinEst(-back.get_y()));
    f32 yawDeg = nn::util::RadianToDegree(Atan2L(-back.get_x(), back.get_z()));
    // The twist: the angle of the up vector around the direction, from the untwisted up vector.
    math::Vec3 forward = -back;
    math::Vec3 side(forward.get_z(), 0.0f, -forward.get_x());
    math::Vec3 upright = forward.Cross(side);
    math::Vec3 up(m_Up);
    f32 cosTwist = up.get_x() * upright.get_x() + up.get_y() * upright.get_y() + up.get_z() * upright.get_z();
    f32 sinTwist = up.get_x() * side.get_x() + up.get_y() * side.get_y() + up.get_z() * side.get_z();
    f32 rollDeg = nn::util::RadianToDegree(Atan2L(-sinTwist, cosTwist));
    // The target's rotation is the camera's looked at from the other side: pitch and twist negated.
    f32 twistDeg = -rollDeg;
    float32x4_t targetRotDeg = nn::util::neon::VectorSetLanes(-pitchDeg, -yawDeg, 0.0f);
    m_TargetRotRad._v = DegreeToRadianLanes(-pitchDeg, -yawDeg, rollDeg);
    m_TwistDeg = twistDeg;
    m_TwistRad = nn::util::DegreeToRadian(twistDeg);
    m_RotDeg._v = nn::util::neon::VectorSetLanes(pitchDeg, -yawDeg, twistDeg);
    m_TargetRotDeg._v = vsetq_lane_f32(rollDeg, targetRotDeg, 2);
    m_RotRad._v = DegreeToRadianLanes(pitchDeg, -yawDeg, twistDeg);
    LookAt(&m_ViewMtx->_m, m_Eye._v, m_At._v, m_Up._v);
    updateMatrices();
}

/**
 * Works out the rotations, the distance and the up vector from the eye, the target and the twist, then the
 * rest of the view.
 */
void View::calcAim(bool ignored) {
    f32 distance = (math::Vec3(m_At) - math::Vec3(m_Eye)).Length();
    m_TargetDistance = distance;
    math::Vec3 back = (math::Vec3(m_Eye) - math::Vec3(m_At)) / distance;
    f32 pitchDeg = nn::util::RadianToDegree(nn::util::AsinEst(-back.get_y()));
    f32 yawDeg = nn::util::RadianToDegree(Atan2L(-back.get_x(), back.get_z()));
    math::Vec3 flatSide(back.get_z(), 0.0f, -back.get_x());
    f32 twistDeg = m_TwistDeg;
    f32 twistRad = nn::util::DegreeToRadian(twistDeg);
    math::Vec3 dir = Normalized(back);
    math::Vec3 side = Normalized(flatSide);
    math::Vec3 upright = dir.Cross(side);
    // The target's rotation is the camera's looked at from the other side: pitch and twist negated.
    m_TargetRotDeg._v = nn::util::neon::VectorSetLanes(-pitchDeg, -yawDeg, -twistDeg);
    m_TargetRotRad._v = DegreeToRadianLanes(-pitchDeg, -yawDeg, -twistDeg);
    // The up vector: the upright turned by the twist around the direction (the side vector is
    // horizontal, so it adds nothing to y).
    f32 sinTwist, cosTwist;
    nn::util::SinCosEst(&sinTwist, &cosTwist, twistRad);
    m_Up._v = nn::util::neon::VectorSetLanes(cosTwist * upright.get_x() - sinTwist * side.get_x(),
                                             cosTwist * upright.get_y(),
                                             cosTwist * upright.get_z() - sinTwist * side.get_z());
    m_RotDeg._v = nn::util::neon::VectorSetLanes(pitchDeg, -yawDeg, twistDeg);
    m_RotRad._v = nn::util::neon::VectorSetLanes(nn::util::DegreeToRadian(pitchDeg), nn::util::DegreeToRadian(-yawDeg),
                                                 twistRad);
    LookAt(&m_ViewMtx->_m, m_Eye._v, m_At._v, m_Up._v);
    updateMatrices();
}

/** The SDK's MatrixSetRotateXyz: the rotation by angles in radians about x, then y, then z. */
static inline float32x4x4_t RotateXyz(float32x4_t radian) {
    using namespace ::nn::util::detail;
    float32x4_t turnsFloat = vmulq_n_f32(radian, Float1Divided2Pi);
    uint32x4_t isNonNeg = vcgeq_f32(turnsFloat, vdupq_n_f32(0.0f));
    float32x4_t rounding = vbslq_f32(isNonNeg, vdupq_n_f32(0.5f), vdupq_n_f32(-0.5f));
    int32x4_t turns = vcvtq_s32_f32(vaddq_f32(turnsFloat, rounding));
    float32x4_t x = vfmsq_f32(radian, vcvtq_f32_s32(turns), vdupq_n_f32(Float2Pi));
    uint32x4_t gtPi2 = vcgtq_f32(x, vdupq_n_f32(FloatPiDivided2));
    x = vbslq_f32(gtPi2, vsubq_f32(vdupq_n_f32(FloatPi), x), x);
    uint32x4_t ltNegPi2 = vcgtq_f32(vdupq_n_f32(-FloatPiDivided2), x);
    x = vbslq_f32(ltNegPi2, vsubq_f32(vdupq_n_f32(-FloatPi), x), x);
    uint32x4_t notReflected = vbicq_u32(vmvnq_u32(ltNegPi2), gtPi2);
    float32x4_t x2 = vmulq_f32(x, x);
    float32x4_t s = vdupq_n_f32(-SinCoefficients[0]);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[1]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[2]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(SinCoefficients[3]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(-SinCoefficients[4]), s, x2);
    s = vfmaq_f32(vdupq_n_f32(1.0f), s, x2);
    s = vmulq_f32(x, s);
    float32x4_t c = vdupq_n_f32(-CosCoefficients[0]);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[1]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[2]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(CosCoefficients[3]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(-CosCoefficients[4]), c, x2);
    c = vfmaq_f32(vdupq_n_f32(1.0f), c, x2);
    c = vbslq_f32(notReflected, c, vnegq_f32(c));
    float32x4x4_t m;
    float32x2_t cy = vdup_n_f32(vgetq_lane_f32(c, 1));
    float32x2_t cy_cy = vset_lane_f32(vgetq_lane_f32(c, 1), cy, 1);
    float32x2_t c_hi = vget_high_f32(c);
    float32x2_t czsz = vget_low_f32(vzip2q_f32(c, s));
    float32x2_t s_hi = vget_high_f32(s);
    float32x2_t row0_lo = vmul_f32(czsz, cy_cy);
    float32x2_t sy = vdup_n_f32(vgetq_lane_f32(s, 1));
    float32x2_t sy_0 = vset_lane_f32(0.0f, sy, 1);
    float32x2_t cy_0 = vset_lane_f32(0.0f, cy, 1);
    float32x2_t sy_sy = vset_lane_f32(vgetq_lane_f32(s, 1), sy, 1);
    float32x2_t row0_hi = vmul_f32(sy_0, float32x2_t{-1.0f, 0.0f});
    float32x2_t q_lo = vmul_f32(sy_sy, czsz);
    float32x2_t q_hi = vmul_f32(cy_0, float32x2_t{1.0f, 0.0f});
    m.val[0] = vcombine_f32(row0_lo, row0_hi);
    float32x2_t szcz2 = vzip1_f32(s_hi, c_hi);
    float32x4_t q = vcombine_f32(q_lo, q_hi);
    float32x4_t szcz = vcombine_f32(szcz2, vdup_n_f32(0.0f));
    float32x4_t q_sx = vmulq_laneq_f32(q, s, 0);
    float32x4_t szcz_cx = vmulq_laneq_f32(szcz, c, 0);
    float32x4_t szcz_cx_n = vmulq_f32(szcz_cx, float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f});
    m.val[1] = vaddq_f32(szcz_cx_n, q_sx);
    float32x4_t szcz_sx = vmulq_laneq_f32(szcz, s, 0);
    float32x4_t szcz_sx_n = vmulq_f32(szcz_sx, float32x4_t{1.0f, -1.0f, 0.0f, 0.0f});
    float32x4_t q_cx = vmulq_laneq_f32(q, c, 0);
    m.val[2] = vaddq_f32(szcz_sx_n, q_cx);
    m.val[3] = vdupq_n_f32(0.0f);
    return m;
}

/** Works out the target from the eye, the camera's rotation and the distance, then the rest of the view. */
void View::calcRotCam(bool ignored) {
    math::Vec3 rot(m_RotDeg);
    f32 sinPitch, cosPitch;
    nn::util::SinCosEst(&sinPitch, &cosPitch, nn::util::DegreeToRadian(-rot.get_x()));
    f32 sinYaw, cosYaw;
    nn::util::SinCosEst(&sinYaw, &cosYaw, nn::util::DegreeToRadian(rot.get_y()));
    m_TwistDeg = rot.get_z();
    m_TwistRad = nn::util::DegreeToRadian(rot.get_z());
    // The target's rotation is the camera's looked at from the other side: pitch and twist negated.
    m_TargetRotDeg._v = nn::util::neon::VectorSetLanes(-rot.get_x(), rot.get_y(), -rot.get_z());
    m_TargetRotRad._v = DegreeToRadianLanes(-rot.get_x(), rot.get_y(), -rot.get_z());
    // The target at the rotation and target distance in front of the eye.
    f32 distance = m_TargetDistance;
    f32 horizontal = distance * cosPitch;
    m_At._v = nn::util::neon::VectorSetLanes(m_Eye.GetX() - horizontal * sinYaw, m_Eye.GetY() - distance * sinPitch,
                                             m_Eye.GetZ() - horizontal * cosYaw);
    float32x4_t back = vsubq_f32(m_Eye._v, m_At._v);
    // The up vector: the y axis of the rotation about z, then x, then y.
    math::Mtx43 rotX(RotateXyz(math::Vec3(nn::util::DegreeToRadian(rot.get_x()), 0.0f, 0.0f)._v));
    math::Mtx43 rotY(RotateXyz(math::Vec3(0.0f, nn::util::DegreeToRadian(rot.get_y()), 0.0f)._v));
    math::Mtx43 rotZ(RotateXyz(math::Vec3(0.0f, 0.0f, nn::util::DegreeToRadian(rot.get_z()))._v));
    math::Vec3 axisY = (rotZ * rotX * rotY).get_axis_y();
    m_Up = math::Vec3(axisY.get_x(), axisY.get_y(), axisY.get_z());
    LookAlong(&m_ViewMtx->_m, m_Eye._v, back, m_Up._v);
    updateMatrices();
}

/**
 * `world` through the view matrix and `projMtx` to the screen, divided by w; false (nothing stored) when it
 * is outside the near and far planes or w is 0.
 */
static inline bool CalcScreenPosIfVisible(math::Vec3* screen, const math::Vec3& world, const Viewproj& viewproj) {
    f32 x = world.get_x();
    f32 y = world.get_y();
    f32 z = world.get_z();
    const float32x4x4_t v = viewproj.m_ViewMtx._m;
    const float32x4x4_t p = viewproj.m_ProjMtx._m;
    f32 viewX = v.val[3][0] + (x * v.val[0][0] + y * v.val[1][0] + z * v.val[2][0]);
    f32 viewY = v.val[3][1] + (x * v.val[0][1] + y * v.val[1][1] + z * v.val[2][1]);
    f32 viewZ = v.val[3][2] + (x * v.val[0][2] + y * v.val[1][2] + z * v.val[2][2]);
    f32 depth = -viewZ;
    if ((depth < viewproj.m_Projection->m_Near) | (depth >= viewproj.m_Projection->m_Far)) {
        return false;
    }
    f32 w01 = viewX * p.val[0][3] + viewY * p.val[1][3];
    f32 w = (viewZ * p.val[2][3] + w01) + p.val[3][3];
    if (w == 0.0f) {
        return false;
    }
    f32 inv = 1.0f / w;
    f32 cx = viewX * p.val[0][0] + viewY * p.val[1][0];
    f32 clipX = (viewZ * p.val[2][0] + cx) + p.val[3][0];
    f32 cy = viewX * p.val[0][1] + viewY * p.val[1][1];
    f32 clipY = (viewZ * p.val[2][1] + cy) + p.val[3][1];
    f32 cz = viewX * p.val[0][2] + viewY * p.val[1][2];
    f32 clipZ = (viewZ * p.val[2][2] + cz) + p.val[3][2];
    *screen = math::Vec3(clipX * inv, clipY * inv, clipZ * inv);
    return true;
}

/**
 * The screen position the message windows place themselves by (only msg calls it): a point behind the near
 * plane is first moved onto it along the line to the view's target.
 */
bool Viewproj::calcScreenPosForMessage(math::Vec3* screen, const math::Vec3& world) {
    if (CalcScreenPosIfVisible(screen, world, *this)) {
        return true;
    }
    // Not visible: onto the near plane along the line to the target.
    f32 distance = -m_RenderView.GetNearPlaneDistance();
    nn::util::Vector4fType normal = m_RenderView.GetNearPlaneNormal();
    math::Vec3 dir = Normalized(math::Vec3(m_View->m_At) - world);
    f32 t = (distance - vget_lane_f32(nn::util::neon::VectorDot(normal._v, world._v), 0)) /
            vget_lane_f32(nn::util::neon::VectorDot(normal._v, dir._v), 0);
    math::Vec3 point = world + dir * t;
    return CalcScreenPosIfVisible(screen, point + dir, *this);
}

/**
 * The point in the world behind a position on the screen, `depth` being 0 to 1 between the near and the far
 * plane. Always returns true.
 */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) bool Viewproj::calcWorldPos(math::Vec3* world, const math::Vec3& screen, f32 depth) {
    // Through the inverse of view * projection, divided by w.
    math::Mtx44 viewProj;
    ViewProjMtx(&viewProj, m_ViewMtx._m, m_ProjMtx._m);
    f32 det;
    float32x4x4_t invViewProj = nn::util::neon::MatrixInverse4x4(&det, viewProj._m);
    float32x4_t clip = nn::util::neon::VectorSet(screen.get_x(), screen.get_y(), depth + depth - 1.0f, 0.0f);
    float32x4_t point = nn::util::neon::VectorTransform(clip, invViewProj);
    f32 inv = 1.0f / vgetq_lane_f32(point, 3);
    static const uint32x4_t KEEP_XYZ = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u};
    world->_v = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(vmulq_n_f32(point, inv)), KEEP_XYZ));
    return true;
}

/** Each angle of `to` moved by whole turns to within half a turn of the same angle of `from`. */
static math::Vec3 NearestAngle(const math::Vec3& from, const nn::util::Vector3f& toDeg) {
    math::Vec3 to(toDeg);
    while (to.get_x() < from.get_x() - 180.0f) {
        to.set_x(to.get_x() + 360.0f);
    }
    while (to.get_x() >= from.get_x() + 180.0f) {
        to.set_x(to.get_x() - 360.0f);
    }
    while (to.get_y() < from.get_y() - 180.0f) {
        to.set_y(to.get_y() + 360.0f);
    }
    while (to.get_y() >= from.get_y() + 180.0f) {
        to.set_y(to.get_y() - 360.0f);
    }
    while (to.get_z() < from.get_z() - 180.0f) {
        to.set_z(to.get_z() + 360.0f);
    }
    while (to.get_z() >= from.get_z() + 180.0f) {
        to.set_z(to.get_z() - 360.0f);
    }
    return to;
}

/** The vector between `from` and `to` at `rate` (0 to 1). */
static math::Vec3 Lerp(const nn::util::Vector3f& from, const nn::util::Vector3f& to, f32 rate) {
    return math::Vec3(vfmaq_f32(from._v, vdupq_n_f32(rate), vsubq_f32(to._v, from._v)));
}

/** The number between `from` and `to` at `rate` (0 to 1). */
static f32 Lerp(f32 from, f32 to, f32 rate) {
    return (1.0f - rate) * from + to * rate;
}

/**
 * Blends the views and projections of `from` and `to` by `rate` (`zoomRate` for the zoom when `separateZoom`)
 * into this one.
 */
void Viewproj::lerp(const Viewproj* from, const Viewproj* to, f32 rate, f32 zoomRate, bool separateZoom) {
    const View* fromView = from->m_View;
    const View* toView = to->m_View;
    const Projection* fromProjection = from->m_Projection;
    const Projection* toProjection = to->m_Projection;
    f32 fromDistance = fromView->m_TargetDistance;
    f32 toDistance = toView->m_TargetDistance;
    // The view: the target, its rotation (each angle the short way round), distance and offsets.
    f32 targetDistance = Lerp(fromDistance, toDistance, rate);
    math::Vec3 toAt(toView->m_At);
    math::Vec3 fromEye(fromView->m_Eye);
    math::Vec3 fromAt = fromEye + (math::Vec3(fromView->m_At) - fromEye) * toDistance / fromDistance;
    math::Vec3 targetAt = Lerp(fromAt, toAt, rate);
    math::Vec3 extPosOffset = Lerp(fromView->m_ExtPosOffset, toView->m_ExtPosOffset, rate);
    f32 rotRate = separateZoom ? zoomRate : rate;
    math::Vec3 fromRot(fromView->m_TargetRotDeg);
    math::Vec3 toRot = NearestAngle(fromRot, toView->m_TargetRotDeg);
    math::Vec3 targetRot = Lerp(fromRot, toRot, rotRate);
    math::Vec3 extRotOffset = Lerp(fromView->m_ExtTargetRotDegOffset, toView->m_ExtTargetRotDegOffset, rotRate);
    f32 extDistanceScale = Lerp(fromView->m_ExtTargetDistanceScale, toView->m_ExtTargetDistanceScale, rate);

    m_View->setExtPosOffset(extPosOffset);
    m_View->setExtTargetRotDegOffset(extRotOffset);
    m_View->setExtTargetDistanceScale(extDistanceScale);
    View* view = m_View;
    view->m_TargetDistance = toDistance;
    view->m_At = targetAt;
    view->m_TargetRotDeg = targetRot;
    view->m_TargetRotRad = DegreeToRadian(targetRot);
    view->calcTarget(false);

    view = m_View;
    view->m_TargetDistance = targetDistance;
    math::Vec3 eye(view->m_Eye);
    view->m_At = eye + (targetAt - eye) * targetDistance / toDistance;
    view->m_TargetRotDeg = targetRot;
    view->m_TargetRotRad = DegreeToRadian(targetRot);
    view->calcTarget(false);

    // The projection: the zoom, the field of view and the volume.
    math::Vec3 zoom = Lerp(fromProjection->m_ZoomResult, toProjection->m_ZoomResult, rate);
    Projection* projection = m_Projection;
    projection->m_ZoomCenterX = zoom.get_x();
    projection->m_ZoomCenterY = zoom.get_y();
    projection->m_ZoomResult._v = zoom._v;
    projection->m_ZoomScale = 1.0f / zoom.get_z();
    projection->m_ZoomAlpha = 1.0f;
    projection->m_ZoomClipping = false;
    m_Projection->setFovyScale(Lerp(fromProjection->m_FovyScale, toProjection->m_FovyScale, rate));
    if (fromProjection->m_IsPerspective) {
        m_Projection->setPerspective(Lerp(fromProjection->m_FovyDeg, toProjection->m_FovyDeg, rate),
                                     Lerp(fromProjection->m_Aspect, toProjection->m_Aspect, rate),
                                     Lerp(fromProjection->m_Near, toProjection->m_Near, rate),
                                     Lerp(fromProjection->m_Far, toProjection->m_Far, rate));
    } else {
        m_Projection->setOrtho(Lerp(fromProjection->m_OrthoLeft, toProjection->m_OrthoLeft, rate),
                               Lerp(fromProjection->m_OrthoRight, toProjection->m_OrthoRight, rate),
                               Lerp(fromProjection->m_OrthoBottom, toProjection->m_OrthoBottom, rate),
                               Lerp(fromProjection->m_OrthoTop, toProjection->m_OrthoTop, rate),
                               Lerp(fromProjection->m_Near, toProjection->m_Near, rate),
                               Lerp(fromProjection->m_Far, toProjection->m_Far, rate));
    }
}

}  // namespace cam
}  // namespace gfx
