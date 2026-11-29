// gfx::PeraShadowComponent: the light direction and the shadow projection gfx::PeraObjShadow::calc
// asks of each model that casts a pera shadow.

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

}  // namespace

// 0x71009eda10
nn::util::Vector3fType PeraShadowComponent::clampLightDirection(f32 maxAngle, const nn::util::Vector3fType& direction,
                                                                const nn::util::Vector3fType& reference) const {
    if (m_Model == nullptr) {
        return direction;
    }
    f32 lengthSquared;
    float32x4_t ref = nn::util::neon::VectorNormalize(&lengthSquared, vnegq_f32(reference._v));
    float32x4_t dir = nn::util::neon::VectorNormalize(&lengthSquared, vnegq_f32(direction._v));
    // The angle between the two lines, whichever way they point.
    f32 cosine = vget_lane_f32(nn::util::neon::VectorDot(ref, dir), 0);
    f32 radians = std::acos(cosine);
    f32 sign = cosine >= 0.0f ? -1.0f : 1.0f;
    f32 angle = cosine >= 0.0f ? radians * RAD_TO_DEG : 180.0f - radians * RAD_TO_DEG;
    if (angle <= maxAngle) {
        return direction;
    }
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
    nn::util::Vector3fType result;
    result._v = nn::util::neon::VectorRotate(direction._v, rotation);
    return result;
}

// 0x71009ede04
bool PeraShadowComponent::calcShadowMtxs(f32 offset, f32 depth, f32 rayLength, bool* outHasShapes,
                                         nn::util::MatrixRowMajor4x3fType* outView,
                                         nn::util::MatrixRowMajor4x4fType* outProj,
                                         const nn::util::MatrixRowMajor4x4fType& viewProj,
                                         const nn::util::Vector3fType& lightDir) {
    *outHasShapes = true;
    const nn::g3d::ModelObj* g3dModel = static_cast<const nn::g3d::ModelObj*>(m_Model->getG3dModel());
    s32 shapeCount = g3dModel->GetShapeCount();
    if (shapeCount == 0) {
        // TODO: the path for a model without shapes.
        return false;
    }

    // The box of the rigid shapes (their submesh boxes, placed by the shape's offset) and the box
    // of the skinned ones (their spheres through `viewProj`, as cubes of 0.7 the radius).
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
            nn::util::Vector3fType center = TransformCoord(viewProj, sphere->center._v);
            f32 half = sphere->radius * 0.70710677f;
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
        // TODO: the path when no shape casts the shadow.
        return false;
    }

    // TODO: the rest (about 2.5 KB): the rigid box's eight corners through `viewProj` (and, with
    // m_FitsCircle, their farthest distance from the centre, 0.8 of it as the half size), merged
    // with the skinned box; with m_ClipsToRay the box is clipped to the ray from (0, 0) to
    // (-1000, rayLength) through `viewProj`; then the view along `lightDir` (from
    // nn::util::Vector3f::ConstantUnitY) and the orthographic projection of the box are written to
    // `outView` and `outProj`, and m_ShadowWidth, m_ShadowHeight and m_ShadowCenter are stored
    // (`offset` and `depth` move the near and far planes).
    (void)offset;
    (void)depth;
    (void)rayLength;
    (void)outView;
    (void)outProj;
    (void)lightDir;
    return true;
}

// 0x71009eeaf0
bool PeraShadowComponent::calcShadowMtxsFromBounds(f32 offset, f32 depth, nn::util::MatrixRowMajor4x3fType* outView,
                                                   nn::util::MatrixRowMajor4x4fType* outProj,
                                                   const nn::util::Vector3fType& corner0,
                                                   const nn::util::Vector3fType& corner1,
                                                   const nn::util::MatrixRowMajor4x4fType& viewProj,
                                                   const nn::util::Vector3fType& lightDir) {
    // TODO: the body (about 2 KB): the tail of calcShadowMtxs for the box between `corner0` and
    // `corner1` (with m_FitsCircle choosing the corners by the axes of `viewProj`), writing
    // m_ShadowWidth and m_ShadowHeight and the view and projection along `lightDir`.
    (void)offset;
    (void)depth;
    (void)outView;
    (void)outProj;
    (void)corner0;
    (void)corner1;
    (void)viewProj;
    (void)lightDir;
    return true;
}

}  // namespace gfx
