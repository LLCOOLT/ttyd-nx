// gfx::PeraShadowComponent: the light direction and the shadow projection gfx::PeraObjShadow::calc
// asks of each model that casts a pera shadow.

#include <cfloat>
#include <cmath>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
#include "nn/g3d/g3d_Bounding.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/util/util_MathEst.h"
#include "nn/util/util_Vector.h"

namespace gfx {

namespace {

const f32 RAD_TO_DEG = 57.29578f;
const f32 DEG_TO_RAD = 0.017453292f;

// The draw passes of a shape that casts a shadow (bits 1, 7, 8 and 9 of Shape::m_DrawPass).
const u32 SHADOW_PASS_MASK = 0x382;

// `point` through `mtx`, divided by w.
inline nn::util::Vector3fType TransformCoord(const nn::util::MatrixRowMajor4x4fType& mtx, float32x4_t point) {
    float32x4_t r = vmlaq_laneq_f32(mtx._m.val[3], mtx._m.val[0], point, 0);
    r = vmlaq_laneq_f32(r, mtx._m.val[1], point, 1);
    r = vmlaq_laneq_f32(r, mtx._m.val[2], point, 2);
    nn::util::Vector3fType result;
    result._v = nn::util::neon::VectorMaskW(vmulq_n_f32(r, 1.0f / vgetq_lane_f32(r, 3)));
    return result;
}

// A skinned shape's sphere becomes a cube of this half size per unit of radius (a double
// constant in main, close to sqrt(1/2)).
const f64 SKINNED_HALF_SIZE = 0.7071067932881648;
// The half size of a circle-fitted box per unit of its corner radius.
const f32 CIRCLE_SCALE = 0.8f;

// The parameters at which the line `origin` + t `direction` enters and leaves `box` (the slab test,
// axis by axis); false when it misses. An axis the line runs along (|d| < FLT_EPSILON) only tests
// that the origin is inside the slab.
bool IntersectLine(float32x4_t origin, float32x4_t direction, const nn::g3d::Aabb& box, f32* outMin, f32* outMax) {
    f32 tMin = -FLT_MAX;
    f32 tMax = FLT_MAX;
    for (s32 axis = 0; axis < 3; axis++) {
        f32 o = origin[axis];
        f32 d = direction[axis];
        f32 lo = box.min._v[axis];
        f32 hi = box.max._v[axis];
        if (std::fabs(d) < FLT_EPSILON) {
            if (o < lo || o > hi) {
                return false;
            }
            continue;
        }
        f32 inv = 1.0f / d;
        f32 t0 = (lo - o) * inv;
        f32 t1 = (hi - o) * inv;
        f32 enter = t0 > t1 ? t1 : t0;
        f32 leave = t0 > t1 ? t0 : t1;
        tMin = enter > tMin ? enter : tMin;
        tMax = leave < tMax ? leave : tMax;
        if (tMin >= tMax) {
            return false;
        }
    }
    *outMin = tMin;
    *outMax = tMax;
    return true;
}

// The shadow camera: a right-handed look-at from `eye` toward `eye` + `lightDir` with Y up, and
// an orthographic projection of +/-halfWidth by +/-halfHeight, depth 0 at the eye to 1 at
// `farDistance`.
void WriteShadowCamera(nn::util::MatrixRowMajor4x3fType* outView, nn::util::MatrixRowMajor4x4fType* outProj,
                       float32x4_t eye, float32x4_t lightDir, f32 halfWidth, f32 halfHeight, f32 farDistance) {
    f32 lengthSquared;
    float32x4_t zAxis = nn::util::neon::VectorNormalize(&lengthSquared, vsubq_f32(eye, vaddq_f32(eye, lightDir)));
    float32x4_t xAxis = nn::util::neon::VectorNormalize(
        &lengthSquared, nn::util::neon::VectorCross(nn::util::Vector3f::ConstantUnitY._v, zAxis));
    float32x4_t yAxis = nn::util::neon::VectorCross(zAxis, xAxis);
    float32x4_t negEye = vnegq_f32(eye);
    xAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(xAxis, negEye), 0), xAxis, 3);
    yAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(yAxis, negEye), 0), yAxis, 3);
    zAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(zAxis, negEye), 0), zAxis, 3);
    nn::util::neon::MatrixTranspose4x3(&outView->_m, xAxis, yAxis, zAxis);

    f32 invWidth = 1.0f / (halfWidth + halfWidth);
    f32 invHeight = 1.0f / (halfHeight + halfHeight);
    f32 invDepth = -1.0f / farDistance;
    outProj->_m.val[0] = float32x4_t{invWidth + invWidth, 0.0f, 0.0f, 0.0f};
    outProj->_m.val[1] = float32x4_t{0.0f, invHeight + invHeight, 0.0f, 0.0f};
    outProj->_m.val[2] = float32x4_t{0.0f, 0.0f, invDepth, 0.0f};
    outProj->_m.val[3] = float32x4_t{0.0f, 0.0f, 0.0f, 1.0f};
}

}  // namespace

PeraShadowComponent::~PeraShadowComponent() {}

void PeraShadowComponent::calc() {}

// 0x71009eda10
nn::util::Vector3fType PeraShadowComponent::clampLightDirection(f32 maxAngle, const nn::util::Vector3fType& direction,
                                                                const nn::util::Vector3fType& reference) const {
    nn::util::Vector3fType result = direction;
    if (m_Model == nullptr) {
        return result;
    }
    f32 lengthSquared;
    float32x4_t ref = nn::util::neon::VectorNormalize(&lengthSquared, vsetq_lane_f32(0.0f, vnegq_f32(reference._v), 1));
    float32x4_t dir = nn::util::neon::VectorNormalize(&lengthSquared, vsetq_lane_f32(0.0f, vnegq_f32(direction._v), 1));
    // The angle between the two lines, whichever way they point.
    f32 cosine = vget_lane_f32(nn::util::neon::VectorDot(ref, dir), 0);
    f32 radians = std::acos(cosine);
    f32 sign = cosine < 0.0f ? 1.0f : -1.0f;
    f32 angle = cosine < 0.0f ? 180.0f - radians * RAD_TO_DEG : radians * RAD_TO_DEG;
    if (angle > maxAngle) {
        // Turn about Y by the excess, toward the reference.
        if (vgetq_lane_f32(nn::util::neon::VectorCross(ref, dir), 1) < 0.0f) {
            sign = -sign;
        }
        f32 halfAngle = (angle - maxAngle) * DEG_TO_RAD * sign * 0.5f;
        f32 s;
        f32 c;
        nn::util::SinCosEst(&s, &c, halfAngle);
        float32x4_t axis = nn::util::neon::VectorNormalize(&lengthSquared, float32x4_t{0.0f, 1.0f, 0.0f, 0.0f});
        float32x4_t rotation = vsetq_lane_f32(c, vmulq_n_f32(axis, s), 3);
        result._v = nn::util::neon::VectorRotate(direction._v, rotation);
    }
    return result;
}

void PeraShadowComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {}

// 0x71009ede04
bool PeraShadowComponent::calcShadowMtxs(f32 offset, f32 depth, f32 rayLength, bool* outHasShapes,
                                         nn::util::MatrixRowMajor4x3fType* outView,
                                         nn::util::MatrixRowMajor4x4fType* outProj,
                                         const nn::util::MatrixRowMajor4x4fType& lightRotation,
                                         const nn::util::Vector3fType& lightDir) {
    *outHasShapes = true;
    const nn::g3d::ModelObj* g3dModel = static_cast<const nn::g3d::ModelObj*>(m_Model->getG3dModel());
    s32 shapeCount = g3dModel->GetShapeCount();
    if (shapeCount == 0) {
        *outHasShapes = false;
        return false;
    }

    // The world box of the rigid shapes (their submesh boxes, the first placed by the shape's
    // offset) and the light-space box of the skinned ones (their spheres' centres through
    // `lightRotation`, as cubes of 0.707 the radius).
    nn::g3d::Aabb rigidBounds;
    nn::g3d::Aabb skinnedBounds;
    bool hasRigid = false;
    bool hasSkinned = false;
    s32 casterCount = 0;
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ShapeObj* shapeObj = g3dModel->GetShape(i);
        const nn::g3d::ResShape* res = shapeObj->GetResource();
        if (!g3dModel->IsMatVisible(res->GetMaterialIndex()) || !g3dModel->IsBoneVisible(res->GetBoneIndex())) {
            continue;
        }
        const Shape* shape = m_Model->m_Shapes[i];
        if (!shape->m_Visible || shape->m_DrawPass >= 10 || ((1u << shape->m_DrawPass) & SHADOW_PASS_MASK) == 0 ||
            shape->m_ShadowBoneIndex < 0) {
            continue;
        }
        if (shapeObj->IsRigidBody()) {
            const nn::g3d::Aabb* boxes = shapeObj->GetSubMeshBoundingArray();
            nn::g3d::Aabb box;
            box.min._v = vaddq_f32(shape->m_BoundsOffset._v, boxes[0].min._v);
            box.max._v = vaddq_f32(shape->m_BoundsOffset._v, boxes[0].max._v);
            for (s32 j = 1; j < res->GetSubMeshCount(); j++) {
                box.Merge(box, boxes[j]);
            }
            if (hasRigid) {
                rigidBounds.Merge(rigidBounds, box);
            } else {
                rigidBounds = box;
            }
            hasRigid = true;
        } else {
            const nn::g3d::Sphere* sphere = shapeObj->GetBounding();
            nn::util::Vector3fType center = TransformCoord(lightRotation, sphere->center._v);
            f32 half = static_cast<f32>(sphere->radius * SKINNED_HALF_SIZE);
            nn::g3d::Aabb box;
            box.min._v = vsubq_f32(center._v, vdupq_n_f32(half));
            box.max._v = vaddq_f32(center._v, vdupq_n_f32(half));
            box.min._v = vsetq_lane_f32(0.0f, box.min._v, 3);
            if (hasSkinned) {
                skinnedBounds.Merge(skinnedBounds, box);
            } else {
                skinnedBounds = box;
            }
            hasSkinned = true;
        }
        casterCount++;
    }
    if (casterCount == 0) {
        *outHasShapes = false;
        return false;
    }

    // The light-space box: the eight corners of the rigid box through `lightRotation`, merged with
    // the skinned box. Only a caster whose shapes are all rigid may be fitted with a circle: the
    // largest light-plane (x, y) distance of a corner from the rigid box's centre.
    bool rigidOnly = hasRigid && !hasSkinned;
    nn::g3d::Aabb bounds;
    f32 radius = -FLT_MAX;
    if (hasRigid) {
        nn::util::Vector3fType center =
            TransformCoord(lightRotation, vmulq_n_f32(vaddq_f32(rigidBounds.max._v, rigidBounds.min._v), 0.5f));
        nn::g3d::Aabb box;
        box.min._v = float32x4_t{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f};
        box.max._v = float32x4_t{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f};
        for (s32 i = 0; i < 8; i++) {
            float32x4_t corner = {
                vgetq_lane_f32((i & 1) ? rigidBounds.max._v : rigidBounds.min._v, 0),
                vgetq_lane_f32((i & 2) ? rigidBounds.max._v : rigidBounds.min._v, 1),
                vgetq_lane_f32((i & 4) ? rigidBounds.max._v : rigidBounds.min._v, 2),
                0.0f,
            };
            nn::util::Vector3fType p = TransformCoord(lightRotation, corner);
            if (rigidOnly && m_FitsCircle) {
                float32x4_t offsetXY = vsubq_f32(p._v, center._v);
                radius = fmaxf(radius, nn::util::neon::VectorLength(
                                           vcombine_f32(vget_low_f32(offsetXY), vdup_n_f32(0.0f))));
            }
            box.min._v = vminq_f32(box.min._v, p._v);
            box.max._v = vmaxq_f32(box.max._v, p._v);
        }
        if (hasSkinned) {
            bounds.Merge(skinnedBounds, box);
        } else {
            bounds = box;
        }
    } else {
        bounds = skinnedBounds;
    }

    f32 minX = vgetq_lane_f32(bounds.min._v, 0);
    f32 minY = vgetq_lane_f32(bounds.min._v, 1);
    f32 minZ = vgetq_lane_f32(bounds.min._v, 2);
    f32 maxX = vgetq_lane_f32(bounds.max._v, 0);
    f32 maxY = vgetq_lane_f32(bounds.max._v, 1);
    f32 maxZ = vgetq_lane_f32(bounds.max._v, 2);
    f32 centerX = (maxX + minX) * 0.5f;
    f32 centerY = (maxY + minY) * 0.5f;
    f32 centerZ = (maxZ + minZ) * 0.5f;
    f32 halfWidth = (maxX - minX) * 0.5f;
    f32 halfHeight = (maxY - minY) * 0.5f;
    f32 halfDepth = (maxZ - minZ) * 0.5f;
    if (rigidOnly && m_FitsCircle) {
        halfWidth = radius * CIRCLE_SCALE;
        halfHeight = radius * CIRCLE_SCALE;
    }

    // The far plane is the far face of the box, or with m_ClipsToRay the nearer light depth at
    // which the line along world X at height `rayLength` (from x = -1000) enters or leaves it.
    f32 farZ = centerZ + halfDepth;
    if (m_ClipsToRay) {
        float32x4_t origin = TransformCoord(lightRotation, float32x4_t{-1000.0f, rayLength, 0.0f, 0.0f})._v;
        float32x4_t direction = TransformCoord(lightRotation, float32x4_t{1.0f, 0.0f, 0.0f, 0.0f})._v;
        f32 tMin;
        f32 tMax;
        if (IntersectLine(origin, direction, bounds, &tMin, &tMax)) {
            f32 zFar = vgetq_lane_f32(direction, 2) * tMax + vgetq_lane_f32(origin, 2);
            f32 zNear = vgetq_lane_f32(direction, 2) * tMin + vgetq_lane_f32(origin, 2);
            farZ = zFar <= zNear ? zFar : zNear;
        }
    }

    // The near point (`offset` before the box toward the light) and the far point (`depth` past
    // it), back in the world.
    f32 determinant;
    nn::util::MatrixRowMajor4x4fType inverse;
    inverse._m = nn::util::neon::MatrixInverse4x4(&determinant, lightRotation._m);
    nn::util::Vector3fType nearPoint =
        TransformCoord(inverse, float32x4_t{centerX, centerY, centerZ - halfDepth - offset, 0.0f});
    nn::util::Vector3fType farPoint = TransformCoord(inverse, float32x4_t{centerX, centerY, farZ + depth, 0.0f});
    float32x4_t ray = vsubq_f32(farPoint._v, nearPoint._v);
    f32 farDistance = nn::util::neon::VectorLength(ray);

    m_ShadowWidth = halfWidth + halfWidth;
    m_ShadowHeight = halfHeight + halfHeight;
    m_ShadowCenter = {vgetq_lane_f32(nearPoint._v, 0), vgetq_lane_f32(nearPoint._v, 1),
                      vgetq_lane_f32(nearPoint._v, 2)};
    WriteShadowCamera(outView, outProj, nearPoint._v, lightDir._v, halfWidth, halfHeight, farDistance);
    return hasSkinned;
}

// 0x71009eeaf0
bool PeraShadowComponent::calcShadowMtxsFromBounds(f32 offset, f32 depth, nn::util::MatrixRowMajor4x3fType* outView,
                                                   nn::util::MatrixRowMajor4x4fType* outProj,
                                                   const nn::util::Vector3fType& corner0,
                                                   const nn::util::Vector3fType& corner1,
                                                   const nn::util::MatrixRowMajor4x4fType& lightRotation,
                                                   const nn::util::Vector3fType& lightDir) {
    float32x4_t minBound = vdupq_n_f32(FLT_MAX);
    float32x4_t maxBound = vdupq_n_f32(-FLT_MAX);
    f32 radius = 0.0f;

    if (m_FitsCircle) {
        float32x4_t center = vmulq_n_f32(vaddq_f32(corner0._v, corner1._v), 0.5f);
        nn::util::Vector3fType projCenter = TransformCoord(lightRotation, center);
        f32 maxDist = -FLT_MAX;
        for (s32 i = 0; i < 8; i++) {
            float32x4_t pt = {
                vgetq_lane_f32((i & 1) ? corner1._v : corner0._v, 0),
                vgetq_lane_f32((i & 2) ? corner1._v : corner0._v, 1),
                vgetq_lane_f32((i & 4) ? corner1._v : corner0._v, 2),
                0.0f,
            };
            nn::util::Vector3fType p = TransformCoord(lightRotation, pt);
            minBound = vminq_f32(minBound, p._v);
            maxBound = vmaxq_f32(maxBound, p._v);
            float32x4_t diff = vsubq_f32(p._v, projCenter._v);
            diff = vsetq_lane_f32(0.0f, diff, 2);
            diff = vsetq_lane_f32(0.0f, diff, 3);
            f32 dist = vgetq_lane_f32(vsqrtq_f32(vdupq_n_f32(vaddvq_f32(vmulq_f32(diff, diff)))), 0);
            maxDist = fmaxf(maxDist, dist);
        }
        radius = maxDist * 0.8f;
    } else {
        for (s32 i = 0; i < 8; i++) {
            float32x4_t pt = {
                vgetq_lane_f32((i & 1) ? corner1._v : corner0._v, 0),
                vgetq_lane_f32((i & 2) ? corner1._v : corner0._v, 1),
                vgetq_lane_f32((i & 4) ? corner1._v : corner0._v, 2),
                0.0f,
            };
            nn::util::Vector3fType p = TransformCoord(lightRotation, pt);
            minBound = vminq_f32(minBound, p._v);
            maxBound = vmaxq_f32(maxBound, p._v);
        }
    }

    f32 det;
    nn::util::MatrixRowMajor4x4fType inverse;
    inverse._m = nn::util::neon::MatrixInverse4x4(&det, lightRotation._m);

    float32x4_t boxCenter = vmulq_n_f32(vaddq_f32(minBound, maxBound), 0.5f);
    float32x4_t boxHalf = vmulq_n_f32(vsubq_f32(maxBound, minBound), 0.5f);
    f32 halfW = m_FitsCircle ? radius : vgetq_lane_f32(boxHalf, 0);
    f32 halfH = m_FitsCircle ? radius : vgetq_lane_f32(boxHalf, 1);
    m_ShadowWidth = halfW + halfW;
    m_ShadowHeight = halfH + halfH;

    nn::util::Vector3fType nearPt = TransformCoord(
        inverse,
        float32x4_t{vgetq_lane_f32(boxCenter, 0), vgetq_lane_f32(boxCenter, 1),
                    vgetq_lane_f32(boxCenter, 2) - vgetq_lane_f32(boxHalf, 2) - offset, 0.0f});
    nn::util::Vector3fType farPt = TransformCoord(
        inverse,
        float32x4_t{vgetq_lane_f32(boxCenter, 0), vgetq_lane_f32(boxCenter, 1),
                    vgetq_lane_f32(boxCenter, 2) + vgetq_lane_f32(boxHalf, 2) + depth, 0.0f});

    float32x4_t ray = vsubq_f32(farPt._v, nearPt._v);
    f32 farDist = vgetq_lane_f32(vsqrtq_f32(vdupq_n_f32(vaddvq_f32(vmulq_f32(ray, ray)))), 0);

    // LookAtRightHanded(outView, nearPt, nearPt + lightDir, ConstantUnitY)
    f32 lenSq;
    float32x4_t zAxis = nn::util::neon::VectorNormalize(&lenSq, vsubq_f32(nearPt._v, vaddq_f32(nearPt._v, lightDir._v)));
    float32x4_t xAxis = nn::util::neon::VectorNormalize(&lenSq, nn::util::neon::VectorCross(nn::util::Vector3f::ConstantUnitY._v, zAxis));
    float32x4_t yAxis = nn::util::neon::VectorCross(zAxis, xAxis);
    float32x4_t negEye = vnegq_f32(nearPt._v);
    xAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(xAxis, negEye), 0), xAxis, 3);
    yAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(yAxis, negEye), 0), yAxis, 3);
    zAxis = vsetq_lane_f32(vget_lane_f32(nn::util::neon::VectorDot(zAxis, negEye), 0), zAxis, 3);
    nn::util::neon::MatrixTranspose4x3(&outView->_m, xAxis, yAxis, zAxis);

    // MatrixOrthographicOffCenterRightHanded(outProj, -halfW, halfW, -halfH, halfH, 0.0f, farDist)
    f32 invW = 1.0f / (halfW + halfW);
    f32 invH = 1.0f / (halfH + halfH);
    f32 invD = -1.0f / farDist;
    outProj->_m.val[0] = float32x4_t{invW + invW, 0.0f, 0.0f, 0.0f};
    outProj->_m.val[1] = float32x4_t{0.0f, invH + invH, 0.0f, 0.0f};
    outProj->_m.val[2] = float32x4_t{0.0f, 0.0f, invD, 0.0f};
    outProj->_m.val[3] = float32x4_t{0.0f, 0.0f, 0.0f, 1.0f};
    return true;
}

}  // namespace gfx
