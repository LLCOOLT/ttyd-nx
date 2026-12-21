#include "gfx/cam/viewproj.h"
#include "fake.h"

#include <cmath>

#include "sys/system.h"

#include "nn/util/util_MathEst.h"
#include "nn/util/util_Vector.h"

namespace gfx {
namespace cam {

// A rotation from degrees to radians and back, component by component.
static math::Vec3 DegreeToRadian(const nn::util::Vector3f& deg) {
    math::Vec3 v(deg);
    return math::Vec3(nn::util::DegreeToRadian(v.get_x()), nn::util::DegreeToRadian(v.get_y()),
                      nn::util::DegreeToRadian(v.get_z()));
}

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

// The SDK's MatrixOrthographicOffCenterRightHanded and MatrixMultiply (4x3 by 4x4), as the
// projection uses them.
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

// view * projection: the 4x3 matrix's first three rows taken as four-component rows, then its
// translation.
static void ViewProjMtx(nn::util::MatrixRowMajor4x4fType* out, float32x4x4_t view, float32x4x4_t projection) {
    float32x4x4_t r;
    for (s32 i = 0; i < 3; i++) {
        r.val[i] = nn::util::neon::Vector4Transform(view.val[i], projection);
    }
    r.val[3] = nn::util::neon::VectorTransform(view.val[3], projection);
    out->_m = r;
}

// FAKE: noinline (docs/FAKES.md): main calls it out of line; with the zoom built lane by lane it
// becomes cheap enough for setTypeToOrtho to inline.
__attribute__((noinline)) void Projection::calcZoom(f32* left, f32* right, f32* bottom, f32* top) {
    if (m_ZoomAlpha == 0.0f || (m_ZoomCenterX == 0.0f && m_ZoomCenterY == 0.0f && m_ZoomScale == 1.0f)) {
        m_ZoomResult = math::Vec3(0.0f, 0.0f, 1.0f);
        // FAKE: FAKE_BARRIER (docs/FAKES.md): main stores the no-zoom result in its own block.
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

void Projection::setTypeToOrtho(bool ignored) {
    m_IsPerspective = false;
    OrthoMtx(&m_BaseProjMtx, m_OrthoLeft, m_OrthoRight, m_OrthoBottom, m_OrthoTop, m_Near, m_Far);
    calcZoom(&m_OrthoLeft, &m_OrthoRight, &m_OrthoBottom, &m_OrthoTop);
    OrthoMtx(m_ProjMtx, m_OrthoLeft, m_OrthoRight, m_OrthoBottom, m_OrthoTop, m_Near, m_Far);
    ViewProjMtx(m_ViewProjMtx, m_ViewMtx->_m, m_ProjMtx->_m);
    // FAKE: the local loads the matrix pointer before m_RenderView.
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

void View::setRotCamRad(const math::Vec3& eye, const math::Vec3& rotRad) {
    m_Eye = eye;
    m_RotRad = rotRad;
    m_RotDeg = RadianToDegree(m_RotRad);
    calcRotCam(false);
}

void View::calcTargetDeg() {
    m_TargetRotRad = DegreeToRadian(m_TargetRotDeg);
    calcTarget(false);
}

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

// `world` through the view matrix and `projMtx` to the screen, divided by w; false when it is
// outside the near and far planes or w is 0.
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

// 0x71002403bc
bool Viewproj::calcScreenPos(math::Vec3* screen, const math::Vec3& world) {
    return CalcScreenPos(screen, world, m_ViewMtx, m_ProjMtx, m_Projection);
}

// 0x71002404ec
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

// `v` scaled to a length of 1 (left as it is when it is zero).
static math::Vec3 Normalized(math::Vec3 v) {
    v.Normalize();
    return v;
}

// A frustum from its sides at the near plane (the SDK's MatrixPerspectiveOffCenterRightHanded,
// as the projection uses it).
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

// 0x710023c304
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

// 0x710023c614
void Shake::calc(f32 step) {
    if (m_Blurring || step == 0.0f) {
        return;
    }
    f32 maxWidth = 0.0f;
    f32 height = 0.0f;
    f32 width = 0.0f;
    f32 maxHeight = 0.0f;
    // FAKE: unroll(disable) (docs/FAKES.md): main keeps the loop over the channels rolled.
    // FAKE: iterate via Channel* p alongside s32 i so IndVarSimplify does not widen i to i64
    // (keeping LSR's cmp w8, #0x60), and use congruent IV j on m_Time so FE LICM/LoopUnswitch
    // sees MayAlias on g_SystemFlags while SCEV/IndVarSimplify folds j - i -> 0 for BE LICM.
    Channel* p = m_Channels;
    s32 j = 0;
#pragma clang loop unroll(disable)
    for (s32 i = 0; i < 4; i++, p++, j++) {
        Channel& channel = *p;
        if (!(channel.m_Count >= 0.0f)) {
            continue;
        }
        // FAKE: preload m_Width/m_Height before m_Type switch and reload m_Width/m_Height/m_Count
        // after it so SimplifyCFG keeps the maxWidth/maxHeight branches instead of if-converting.
        f32 chW = channel.m_Width;
        f32 chH = channel.m_Height;
        f32 rate = 1.0f;
        if (channel.m_Type == 1) {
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
            width = rate * *const_cast<volatile f32*>(&channel.m_Width);
        }
        f32 h = std::fabs(chH) * rate;
        if (maxHeight < h) {
            maxHeight = h;
            height = rate * *const_cast<volatile f32*>(&channel.m_Height);
        }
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

// 0x710023c944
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
    f32 twist = nn::util::DegreeToRadian(-rot.get_z());
    f32 pitch = nn::util::DegreeToRadian(rot.get_x());
    f32 yaw = nn::util::DegreeToRadian(rot.get_y());
    f32 distance = m_TargetDistance * m_ExtTargetDistanceScale;
    f32 sinPitch, cosPitch, sinYaw, cosYaw;
    nn::util::SinCosEst(&sinPitch, &cosPitch, pitch);
    nn::util::SinCosEst(&sinYaw, &cosYaw, yaw);
    f32 horizontal = distance * cosPitch;
    eye->set_x(at->get_x() + horizontal * sinYaw);
    eye->set_y(at->get_y() + distance * sinPitch);
    eye->set_z(at->get_z() + horizontal * cosYaw);
    f32 sin, cos;
    nn::util::SinCosEst(&sin, &cos, twist);
    // The up vector: the camera's up turned by the twist around the view direction (the side
    // vector is horizontal, so it adds nothing to y).
    math::Vec3 dir = (*eye - *at) / distance;
    math::Vec3 side(dir.get_z(), 0.0f, -dir.get_x());
    dir.Normalize();
    side.Normalize();
    math::Vec3 upright = dir.Cross(side);
    *up = math::Vec3(upright.get_x() * cos - side.get_x() * sin, upright.get_y() * cos,
                     upright.get_z() * cos - side.get_z() * sin);
    return true;
}

// The translation row of nn::util::neon::MatrixInverse4x3(m), written out: main builds r2's two
// swizzles from four halves and combines them only after r1's (as sync_bones.cpp/locator.cpp
// write their own copies).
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
    // FAKE: __builtin_annotation (docs/FAKES.md): rank r0 after r1_zxyw and r2_yzxw after
    // (r1_zxyw * r0) so Reassociate keeps (r1_zxyw * r0) * r2_yzxw without INLINEASM
    // scheduling effects (as MatrixInverse4x3 does).
    uint64x2_t m0u = vreinterpretq_u64_f32(m.val[0]);
    uint64x2_t m0u_ann = {__builtin_annotation(vgetq_lane_u64(m0u, 0), "fake"),
                          __builtin_annotation(vgetq_lane_u64(m0u, 1), "fake")};
    float32x4_t r0 = vreinterpretq_f32_u64(m0u_ann);
    uint64x2_t r2u = vreinterpretq_u64_f32(r2_yzxw);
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

// 0x710023cdd0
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
    // Both stored whole, lane 3 as computed.
    eye->_v = InverseTranslation(view._m);
    dir->_v = Normalized(math::Vec3(lookAt) - math::Vec3(lookEye))._v;
}

__attribute__((always_inline)) void View::updateMatrices() {
    math::Vec3 eye;
    math::Vec3 up;
    math::Vec3 at;
    if (!getExtLookAt(&eye, &up, &at)) {
        eye = m_Eye;
        up = m_Up;
        at = m_At;
    }
    nn::util::neon::MatrixLookAtRightHanded(&m_ViewMtx->_m, eye._v, at._v, up._v);
    if (m_ShakeOffset != nullptr) {
        m_ViewMtx->set_axis_w(m_ViewMtx->get_axis_w() + *m_ShakeOffset);
    }
    *m_InvViewMtx = *m_ViewMtx;
    m_InvViewMtx->Inverse();
    ViewProjMtx(m_ViewProjMtx, m_ViewMtx->_m, m_ProjMtx->_m);
    Projection* projection = m_Projection;
    if (projection->m_IsPerspective) {
        m_RenderView->SetPerspective(projection->m_FovyRad * projection->m_FovyScale, projection->m_Aspect,
                                     projection->m_Near, projection->m_Far, *m_InvViewMtx);
    } else {
        m_RenderView->SetOrtho(projection->m_OrthoTop, projection->m_OrthoBottom, projection->m_OrthoLeft,
                               projection->m_OrthoRight, projection->m_Near, projection->m_Far, *m_InvViewMtx);
    }
}

// 0x710023d100
void View::calcTarget(bool ignored) {
    f32 distance = m_TargetDistance;
    if (distance == 0.0f) {
        return;
    }
    // The eye at the target rotation and distance from the target.
    f32 pitch = nn::util::DegreeToRadian(m_TargetRotDeg.GetX());
    f32 yaw = nn::util::DegreeToRadian(m_TargetRotDeg.GetY());
    f32 horizontal = distance * nn::util::CosEst(pitch);
    m_Eye = math::Vec3(m_At.GetX() + horizontal * nn::util::SinEst(yaw), m_At.GetY() + distance * nn::util::SinEst(pitch),
                       m_At.GetZ() + horizontal * nn::util::CosEst(yaw));
    math::Vec3 dir = (math::Vec3(m_Eye) - math::Vec3(m_At)) * (1.0f / distance);
    // The twist is the target rotation's roll, turned the other way.
    m_TwistDeg = -m_TargetRotDeg.GetZ();
    m_TwistRad = nn::util::DegreeToRadian(m_TwistDeg);
    math::Vec3 side = Normalized(math::Vec3(0.0f, 1.0f, 0.0f).Cross(dir));
    math::Vec3 upright = Normalized(dir.Cross(side));
    m_Up = upright * nn::util::CosEst(m_TwistRad) + side * nn::util::SinEst(m_TwistRad);
    // The camera rotation looks back along the direction.
    m_RotDeg = math::Vec3(-m_TargetRotDeg.GetX(), m_TargetRotDeg.GetY() + 180.0f, m_TwistDeg);
    m_RotRad = DegreeToRadian(m_RotDeg);
    // TODO: the rotation's wrap of the yaw into [-180, 180) and the up vector are not checked
    // against the disassembly (0x710023d100 is 2.4 KB of NEON).
    updateMatrices();
}

// 0x710023da6c
void View::calcLookAt(bool ignored) {
    math::Vec3 eye(m_Eye);
    math::Vec3 at(m_At);
    math::Vec3 offset = eye - at;
    f32 horizontal = std::sqrt(offset.get_x() * offset.get_x() + offset.get_z() * offset.get_z());
    m_TargetDistance = std::sqrt(offset.get_x() * offset.get_x() + offset.get_y() * offset.get_y() +
                                 offset.get_z() * offset.get_z());
    // The target rotation from the eye's offset to the target.
    f32 pitch = nn::util::Atan2Est(offset.get_y(), horizontal);
    f32 yaw = nn::util::Atan2Est(offset.get_x(), offset.get_z());
    // The twist: the angle of the up vector around the direction.
    math::Vec3 dir = offset * (1.0f / m_TargetDistance);
    math::Vec3 side = Normalized(math::Vec3(0.0f, 1.0f, 0.0f).Cross(dir));
    math::Vec3 upright = Normalized(dir.Cross(side));
    math::Vec3 up(m_Up);
    f32 twist = nn::util::Atan2Est(up.Dot(side), up.Dot(upright));
    m_TwistRad = twist;
    m_TwistDeg = nn::util::RadianToDegree(twist);
    m_TargetRotRad = math::Vec3(pitch, yaw, -twist);
    m_TargetRotDeg = RadianToDegree(m_TargetRotRad);
    // The camera rotation looks back along the direction.
    m_RotDeg = math::Vec3(-m_TargetRotDeg.GetX(), m_TargetRotDeg.GetY() + 180.0f, m_TwistDeg);
    m_RotRad = DegreeToRadian(m_RotDeg);
    updateMatrices();
}

// 0x710023e80c
void View::calcAim(bool ignored) {
    math::Vec3 offset = math::Vec3(m_Eye) - math::Vec3(m_At);
    m_TargetDistance = offset.Length();
    math::Vec3 dir = -Normalized(offset);
    f32 pitchDeg = nn::util::RadianToDegree(nn::util::AsinEst(dir.get_y()));
    f32 yawDeg = nn::util::RadianToDegree(-nn::util::Atan2Est(dir.get_x(), dir.get_z()));
    m_TargetRotDeg = math::Vec3(pitchDeg, yawDeg, m_TwistDeg);
    m_TargetRotRad = DegreeToRadian(m_TargetRotDeg);
    m_RotDeg = math::Vec3(-pitchDeg, yawDeg, -m_TwistDeg);
    m_RotRad = DegreeToRadian(m_RotDeg);
    // The up vector: +Y twisted around the direction.
    math::Vec3 back = -dir;
    math::Vec3 side = Normalized(math::Vec3(0.0f, 1.0f, 0.0f).Cross(back));
    math::Vec3 upright = Normalized(back.Cross(side));
    f32 twistRad = nn::util::DegreeToRadian(m_TwistDeg);
    f32 s, c;
    nn::util::SinCosEst(&s, &c, twistRad);
    m_Up = upright * c + side * s;
    updateMatrices();
}

// 0x710023f490
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
// 0x710023f490
__attribute__((noinline)) void View::calcRotCam(bool ignored) {
    f32 pitch = nn::util::DegreeToRadian(-m_RotDeg.GetX());
    f32 yaw = nn::util::DegreeToRadian(m_RotDeg.GetY());
    f32 distance = m_TargetDistance;
    f32 horizontal = distance * nn::util::CosEst(pitch);
    m_At = math::Vec3(m_Eye.GetX() - horizontal * nn::util::SinEst(yaw),
                      m_Eye.GetY() - distance * nn::util::SinEst(pitch),
                      m_Eye.GetZ() - horizontal * nn::util::CosEst(yaw));
    m_TwistDeg = m_RotDeg.GetZ();
    m_TwistRad = nn::util::DegreeToRadian(-m_TwistDeg);
    math::Vec3 rotRad = DegreeToRadian(m_RotDeg);
    math::Mtx43 rot;
    {
        float32x4_t s, c;
        nn::util::neon::VectorSinCosEst(&s, &c, rotRad._v);
        f32 sx = vgetq_lane_f32(s, 0);
        f32 sy = vgetq_lane_f32(s, 1);
        f32 sz = vgetq_lane_f32(s, 2);
        f32 cx = vgetq_lane_f32(c, 0);
        f32 cy = vgetq_lane_f32(c, 1);
        f32 cz = vgetq_lane_f32(c, 2);
        float32x2_t czsz = {cz, sz};
        float32x4_t szcz = vcombine_f32(float32x2_t{sz, cz}, vdup_n_f32(0.0f));
        float32x4_t q =
            vcombine_f32(vmul_f32(vdup_n_f32(sy), czsz), vmul_f32(float32x2_t{cy, 0.0f}, float32x2_t{1.0f, 0.0f}));
        float32x4_t row1 =
            vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, cx), float32x4_t{-1.0f, 1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, sx));
        float32x4_t row2 =
            vaddq_f32(vmulq_f32(vmulq_n_f32(szcz, sx), float32x4_t{1.0f, -1.0f, 0.0f, 0.0f}), vmulq_n_f32(q, cx));
        rot._m.val[0] = vcombine_f32(vmul_f32(vdup_n_f32(cy), czsz),
                                     vmul_f32(float32x2_t{sy, 0.0f}, float32x2_t{-1.0f, 0.0f}));
        rot._m.val[1] = row1;
        rot._m.val[2] = row2;
        rot._m.val[3] = nn::util::neon::VectorZero();
    }
    m_Up = rot.TransformNormal(math::Vec3(0.0f, 1.0f, 0.0f));
    m_TargetRotDeg = math::Vec3(-m_RotDeg.GetX(), m_RotDeg.GetY(), -m_RotDeg.GetZ());
    m_TargetRotRad = DegreeToRadian(m_TargetRotDeg);
    updateMatrices();
}

// `world` through the view matrix and `projMtx` to the screen, divided by w; false (nothing
// stored) when it is outside the near and far planes or w is 0.
static inline bool CalcScreenPosIfVisible(math::Vec3* screen, const math::Vec3& world, const math::Mtx43& viewMtx,
                                          const math::Mtx44& projMtx, const Projection& projection) {
    const float32x4x4_t& v = viewMtx._m;
    f32 x = world.get_x();
    f32 y = world.get_y();
    f32 z = world.get_z();
    f32 viewZ = v.val[3][2] + (x * v.val[0][2] + y * v.val[1][2] + z * v.val[2][2]);
    f32 depth = -viewZ;
    if ((depth < projection.m_Near) | (depth >= projection.m_Far)) {
        return false;
    }
    f32 vx0 = x * v.val[0][0] + y * v.val[1][0];
    f32 vz0 = __builtin_bit_cast(f32, __builtin_annotation(__builtin_bit_cast(u32, z * v.val[2][0]), "fake"));
    f32 vy0 = x * v.val[0][1] + y * v.val[1][1];
    f32 vy1 = __builtin_bit_cast(f32, __builtin_annotation(__builtin_bit_cast(u32, vy0 + z * v.val[2][1]), "fake"));
    f32 viewX = v.val[3][0] + (vx0 + vz0);
    f32 viewY = v.val[3][1] + vy1;
    const float32x4x4_t& p = projMtx._m;
    f32 w = p.val[3][3] + (viewX * p.val[0][3] + viewY * p.val[1][3] + viewZ * p.val[2][3]);
    if (w == 0.0f) {
        return false;
    }
    f32 inv = 1.0f / w;
    f32 clipX = p.val[3][0] + (viewX * p.val[0][0] + viewY * p.val[1][0] + viewZ * p.val[2][0]);
    f32 clipY = p.val[3][1] + (viewX * p.val[0][1] + viewY * p.val[1][1] + viewZ * p.val[2][1]);
    f32 clipZ = p.val[3][2] + (viewX * p.val[0][2] + viewY * p.val[1][2] + viewZ * p.val[2][2]);
    *screen = math::Vec3(clipX * inv, clipY * inv, clipZ * inv);
    return true;
}

// 0x710024061c
bool Viewproj::calcScreenPosForMessage(math::Vec3* screen, const math::Vec3& world) {
    math::Mtx44 projMtx = m_ProjMtx;
    if (CalcScreenPosIfVisible(screen, world, m_ViewMtx, projMtx, *m_Projection)) {
        return true;
    }
    // Not visible: onto the near plane along the line to the target.
    math::Vec3 dir = Normalized(math::Vec3(m_View->m_At) - world);
    const nn::util::Vector4fType& normal = m_RenderView.GetNearPlaneNormal();
    f32 t = (-m_RenderView.GetNearPlaneDistance() - vget_lane_f32(nn::util::neon::VectorDot(normal._v, world._v), 0)) /
            vget_lane_f32(nn::util::neon::VectorDot(normal._v, dir._v), 0);
    math::Vec3 point = world + dir * t;
    return CalcScreenPosIfVisible(screen, point + dir, m_ViewMtx, projMtx, *m_Projection);
}

// 0x71002408ec
// FAKE: noinline (docs/FAKES.md): main calls it out of line from GetScreenToWorldPos and ScissorOffscreen.
__attribute__((noinline)) bool Viewproj::calcWorldPos(math::Vec3* world, const math::Vec3& screen, f32 depth) {
    // Through the inverse of view * projection, divided by w.
    math::Mtx44 viewProj;
    ViewProjMtx(&viewProj, m_ViewMtx._m, m_ProjMtx._m);
    f32 det;
    float32x4x4_t invViewProj = nn::util::neon::MatrixInverse4x4(&det, viewProj._m);
    float32x4_t clip = nn::util::neon::VectorSet(screen.get_x(), screen.get_y(), depth + depth - 1.0f, 0.0f);
    float32x4_t point = nn::util::neon::VectorTransform(clip, invViewProj);
    f32 inv = 1.0f / vgetq_lane_f32(point, 3);
    static const uint32x4_t kKeepXyz = {0xffffffffu, 0xffffffffu, 0xffffffffu, 0u};
    world->_v = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(vmulq_n_f32(point, inv)), kKeepXyz));
    return true;
}

// Each angle of `to` moved by whole turns to within half a turn of the same angle of `from`
// (main adjusts the vector's lanes in place; set_z clears w again).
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

// main lerps a vector with one fused multiply-add (fmla).
static math::Vec3 Lerp(const nn::util::Vector3f& from, const nn::util::Vector3f& to, f32 rate) {
    return math::Vec3(vfmaq_f32(from._v, vdupq_n_f32(rate), vsubq_f32(to._v, from._v)));
}

static f32 Lerp(f32 from, f32 to, f32 rate) {
    return (1.0f - rate) * from + to * rate;
}

// 0x7100240b30
void Viewproj::lerp(const Viewproj* from, const Viewproj* to, f32 rate, f32 zoomRate, bool separateZoom) {
    const View* fromView = from->m_View;
    const View* toView = to->m_View;
    // Both projections are read before the view is recalculated (main keeps them across the calls).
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
    // One read of the projection for the zoom (main stores it all through one pointer).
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
