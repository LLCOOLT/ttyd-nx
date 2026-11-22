#include "gfx/cam/viewproj.h"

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

void Projection::calcZoom(f32* left, f32* right, f32* bottom, f32* top) {
    if (m_ZoomAlpha == 0.0f || (m_ZoomCenterX == 0.0f && m_ZoomCenterY == 0.0f && m_ZoomScale == 1.0f)) {
        m_ZoomResult = math::Vec3(0.0f, 0.0f, 1.0f);
        return;
    }
    // From no zoom (centre 0, scale 1) to the zoom, by m_ZoomAlpha.
    f32 rate = 1.0f - m_ZoomAlpha;
    f32 x = rate * 0.0f + m_ZoomAlpha * (0.0f + m_ZoomCenterX);
    f32 y = rate * 0.0f + m_ZoomAlpha * (0.0f + m_ZoomCenterY);
    f32 scale = 1.0f / (rate + m_ZoomAlpha * (1.0f / m_ZoomScale));
    math::Vec3 zoom(x, y, scale);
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
    m_ZoomResult = zoom;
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
static bool CalcScreenPos(math::Vec3* screen, const math::Vec3& world, const math::Mtx43& viewMtx,
                          const math::Mtx44& projMtx, const Projection& projection) {
    const float32x4x4_t& v = viewMtx._m;
    f32 x = world.get_x();
    f32 y = world.get_y();
    f32 z = world.get_z();
    f32 viewZ = v.val[3][2] + (x * v.val[0][2] + y * v.val[1][2] + z * v.val[2][2]);
    f32 near = projection.m_Near;
    f32 far = projection.m_Far;
    if (near > -viewZ || far <= -viewZ) {
        return false;
    }
    f32 viewX = v.val[3][0] + (x * v.val[0][0] + y * v.val[1][0] + z * v.val[2][0]);
    f32 viewY = v.val[3][1] + (x * v.val[0][1] + y * v.val[1][1] + z * v.val[2][1]);
    const float32x4x4_t& p = projMtx._m;
    f32 w = p.val[3][3] + (viewX * p.val[0][3] + viewY * p.val[1][3] + viewZ * p.val[2][3]);
    if (w != 0.0f) {
        f32 clipX = p.val[3][0] + (viewX * p.val[0][0] + viewY * p.val[1][0] + viewZ * p.val[2][0]);
        f32 clipY = p.val[3][1] + (viewX * p.val[0][1] + viewY * p.val[1][1] + viewZ * p.val[2][1]);
        f32 clipZ = p.val[3][2] + (viewX * p.val[0][2] + viewY * p.val[1][2] + viewZ * p.val[2][2]);
        f32 inv = 1.0f / w;
        *screen = math::Vec3(clipX * inv, clipY * inv, clipZ * inv);
    }
    return w != 0.0f;
}

bool Viewproj::calcScreenPos(math::Vec3* screen, const math::Vec3& world) {
    return CalcScreenPos(screen, world, m_ViewMtx, m_ProjMtx, *m_Projection);
}

bool Viewproj::calcScreenPosNoEft(math::Vec3* screen, const math::Vec3& world) {
    return CalcScreenPos(screen, world, m_ViewMtx, m_Projection->m_BaseProjMtx, *m_Projection);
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

}  // namespace cam
}  // namespace gfx
