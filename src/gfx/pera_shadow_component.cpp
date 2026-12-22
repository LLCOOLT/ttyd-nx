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

__attribute__((always_inline)) inline float32x4_t VectorCrossZxyFirst(float32x4_t a, float32x4_t b) {
    using namespace nn::util::neon::detail;
    float32x2_t aZxyLo = vreinterpret_f32_u8(vqtbl1_u8(vreinterpretq_u8_f32(a), SwizzleZX));
    float32x2_t aZxyHi = vreinterpret_f32_u8(vqtbl1_u8(vreinterpretq_u8_f32(a), SwizzleYW));
    float32x4_t aZxy = vcombine_f32(aZxyLo, aZxyHi);
    float32x2_t bYzxLo = vreinterpret_f32_u8(vqtbl1_u8(vreinterpretq_u8_f32(b), SwizzleYZ));
    float32x2_t bYzxHi = vreinterpret_f32_u8(vqtbl1_u8(vreinterpretq_u8_f32(b), SwizzleXW));
    float32x4_t bYzx = vcombine_f32(bYzxLo, bYzxHi);
    float32x2_t aYzxLo = vreinterpret_f32_u8(vqtbl1_u8(vreinterpretq_u8_f32(a), SwizzleYZ));
    float32x2_t bZxyLo = vreinterpret_f32_u8(vqtbl1_u8(vreinterpretq_u8_f32(b), SwizzleZX));
    float32x2_t aYzxHi = vreinterpret_f32_u8(vqtbl1_u8(vreinterpretq_u8_f32(a), SwizzleXW));
    float32x2_t bZxyHi = vreinterpret_f32_u8(vqtbl1_u8(vreinterpretq_u8_f32(b), SwizzleYW));
    float32x2_t prodLo = vmul_f32(aYzxLo, bZxyLo);
    float32x2_t prodHi = vmul_f32(aYzxHi, bZxyHi);
    float32x4_t product = vcombine_f32(prodLo, prodHi);
    return vfmaq_f32(product, bYzx, vnegq_f32(aZxy));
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

// `point` through `mtx` (the SDK's fused form), divided by w.
inline nn::util::Vector3fType TransformCoordFma(const nn::util::MatrixRowMajor4x4fType& mtx, float32x4_t point) {
    nn::util::Vector3fType result;
    result._v = nn::util::neon::VectorTransformCoord(point, mtx._m);
    return result;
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
    f32 angle = cosine < 0.0f ? 180.0f - radians * RAD_TO_DEG : radians * RAD_TO_DEG;
    f32 sign = cosine < 0.0f ? 1.0f : -1.0f;
    if (angle > maxAngle) {
        // Turn about Y by the excess, toward the reference.
        if (vgetq_lane_f32(VectorCrossZxyFirst(ref, dir), 1) < 0.0f) {
            sign = -sign;
        }
        f32 halfAngle = (angle - maxAngle) * DEG_TO_RAD;
        halfAngle *= sign;
        halfAngle *= 0.5f;
        float32x4_t axisV = float32x4_t{0.0f, 1.0f, 0.0f, 0.0f};
        float32x2_t axisDot = nn::util::neon::VectorDot(axisV, axisV);
        float32x4_t axisLenSq = vcombine_f32(axisDot, axisDot);
        float32x4_t axisRsqrt = vrsqrteq_f32(axisLenSq);
        axisRsqrt = vmulq_f32(axisRsqrt, vrsqrtsq_f32(axisRsqrt, vmulq_f32(axisRsqrt, axisLenSq)));
        f32 sinSign;
        f32 x = nn::util::detail::ReduceRadian(&sinSign, halfAngle);
        uint32x4_t axisIsZero = vceqq_f32(axisLenSq, vdupq_n_f32(0.0f));
        axisRsqrt = vmulq_f32(axisRsqrt, vrsqrtsq_f32(axisRsqrt, vmulq_f32(axisLenSq, axisRsqrt)));
        float32x4_t axisScaled = vmulq_f32(axisV, axisRsqrt);
        float32x4_t axis = vreinterpretq_f32_u32(vbicq_u32(vreinterpretq_u32_f32(axisScaled), axisIsZero));
        f32 x2 = x * x;
        f32 s = nn::util::detail::SinCoefficients[0];
        s = nn::util::detail::SinCoefficients[1] - s * x2;
        s = x2 * s - nn::util::detail::SinCoefficients[2];
        s = nn::util::detail::SinCoefficients[3] + x2 * s;
        s = x2 * s - nn::util::detail::SinCoefficients[4];
        s = x2 * s + 1.0f;
        s = x * s;
        f32 c = nn::util::detail::CosCoefficients[0];
        c = nn::util::detail::CosCoefficients[1] - c * x2;
        c = x2 * c - nn::util::detail::CosCoefficients[2];
        c = nn::util::detail::CosCoefficients[3] + x2 * c;
        c = x2 * c - nn::util::detail::CosCoefficients[4];
        c = x2 * c + 1.0f;
        c = sinSign * c;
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
    float32x4_t c0 = corner0._v;
    float32x4_t c1 = corner1._v;
    nn::util::MatrixRowMajor4x4fType rotation = lightRotation;
    nn::g3d::Aabb bounds;
    bounds.min._v = float32x4_t{FLT_MAX, FLT_MAX, FLT_MAX, 0.0f};
    bounds.max._v = float32x4_t{-FLT_MAX, -FLT_MAX, -FLT_MAX, 0.0f};
    f32 maxDist = -FLT_MAX;
    nn::util::Vector3fType center = TransformCoordFma(rotation, vmulq_n_f32(vaddq_f32(c0, c1), 0.5f));
    // The box around the eight corners seen from the light, and the farthest one from the centre in x, y.
    for (s32 i = 0; i < 8; i++) {
        const nn::util::Vector3fType* x = (i & 1) ? &corner0 : &corner1;
        float32x4_t pt;
        pt = vsetq_lane_f32(vgetq_lane_f32(x->_v, 0), vdupq_n_f32(0.0f), 0);
        const nn::util::Vector3fType* y = (i & 2) ? &corner0 : &corner1;
        pt = vsetq_lane_f32(vgetq_lane_f32(y->_v, 1), pt, 1);
        const nn::util::Vector3fType* z = (i & 4) ? &corner0 : &corner1;
        pt = vsetq_lane_f32(vgetq_lane_f32(z->_v, 2), pt, 2);
        nn::util::Vector3fType p = TransformCoordFma(rotation, pt);
        bounds.min._v = vminq_f32(bounds.min._v, p._v);
        bounds.max._v = vmaxq_f32(bounds.max._v, p._v);
        if (m_FitsCircle) {
            float32x4_t offsetXY = vsubq_f32(p._v, center._v);
            offsetXY = vsetq_lane_f32(0.0f, offsetXY, 2);
            offsetXY = vsetq_lane_f32(0.0f, offsetXY, 3);
            maxDist = fmaxf(maxDist, nn::util::neon::VectorLength(offsetXY));
        }
    }
    f32 radius = maxDist * CIRCLE_SCALE;

    f32 minX = vgetq_lane_f32(bounds.min._v, 0);
    f32 maxX = vgetq_lane_f32(bounds.max._v, 0);
    f32 maxY = vgetq_lane_f32(bounds.max._v, 1);
    f32 minY = vgetq_lane_f32(bounds.min._v, 1);
    f32 maxZ = vgetq_lane_f32(bounds.max._v, 2);
    f32 minZ = vgetq_lane_f32(bounds.min._v, 2);
    f32 halfW = (maxX - minX) * 0.5f;
    f32 halfH = (maxY - minY) * 0.5f;
    f32 halfD = (maxZ - minZ) * 0.5f;
    f32 centerX = (minX + maxX) * 0.5f;
    f32 centerY = (minY + maxY) * 0.5f;
    f32 centerZ = (minZ + maxZ) * 0.5f;
    float32x4_t boxCenter = nn::util::neon::VectorSet(centerX, centerY, centerZ);
    float32x4_t half = nn::util::neon::VectorSet(halfW, halfH, halfD);
    if (m_FitsCircle) {
        half = vsetq_lane_f32(radius, half, 0);
        half = vsetq_lane_f32(radius, half, 1);
    }

    float32x4_t nearLocal = vaddq_f32(boxCenter, float32x4_t{0.0f, 0.0f, -vgetq_lane_f32(half, 2), 0.0f});
    nearLocal = vsetq_lane_f32(vgetq_lane_f32(nearLocal, 2) - offset, nearLocal, 2);
    float32x4_t farLocal = vaddq_f32(boxCenter, vcombine_f32(vdup_n_f32(0.0f), vget_high_f32(half)));
    farLocal = vsetq_lane_f32(vgetq_lane_f32(farLocal, 2) + depth, farLocal, 2);
    f32 det;
    nn::util::MatrixRowMajor4x4fType inverse;
    inverse._m = nn::util::neon::MatrixInverse4x4(&det, lightRotation._m);
    nn::util::Vector3fType nearPt = TransformCoordFma(inverse, nearLocal);
    nn::util::Vector3fType farPt = TransformCoordFma(inverse, farLocal);

    halfW = vgetq_lane_f32(half, 0);
    halfH = vgetq_lane_f32(half, 1);
    m_ShadowWidth = halfW * 2.0f;
    m_ShadowHeight = halfH * 2.0f;
    // Up is the world Y turned square to the light.
    float32x4_t up = nn::util::neon::VectorCross(
        lightDir._v, nn::util::neon::VectorCross(lightDir._v, nn::util::Vector3f::ConstantUnitY._v));
    nn::util::neon::MatrixLookAtRightHanded(&outView->_m, nearPt._v, vaddq_f32(nearPt._v, lightDir._v), up);

    // MatrixOrthographicOffCenterRightHanded(outProj, -halfW, halfW, -halfH, halfH, 0.0f, farDist)
    f32 left = -halfW;
    f32 right = halfW;
    f32 bottom = -halfH;
    f32 top = halfH;
    f32 nearClip = 0.0f;
    f32 rcpWidth = 1.0f / (right - left);
    f32 rcpHeight = 1.0f / (top - bottom);
    f32 farDist = nn::util::neon::VectorLength(vsubq_f32(farPt._v, nearPt._v));
    f32 rcpDepth = -1.0f / (farDist - nearClip);
    outProj->_m.val[0] = float32x4_t{rcpWidth + rcpWidth, 0.0f, 0.0f, 0.0f};
    outProj->_m.val[1] = float32x4_t{0.0f, rcpHeight + rcpHeight, 0.0f, 0.0f};
    outProj->_m.val[2] = float32x4_t{0.0f, 0.0f, rcpDepth, 0.0f};
    outProj->_m.val[3] = float32x4_t{rcpWidth * -(left + right), rcpHeight * -(bottom + top), rcpDepth * nearClip, 1.0f};
    return true;
}

}  // namespace gfx
