// gfx::ModelReflectionComponent.

#include <arm_neon.h>

#include "gfx/model_reflection_component.h"
#include "math/matrix.h"

#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
#include "gfx/srt.h"
#include "gfx/util/model.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "sys/system.h"

namespace gfx {

static_assert(offsetof(ModelReflectionComponent, m_Ctrl) == 0x20, "");

ModelReflectionComponent::ModelReflectionComponent() = default;

ModelReflectionComponent::~ModelReflectionComponent() {
    m_Finalizer.finalize();
    m_Ctrl->m_Finalizer.finalize();
}

// 0x7100a8ad30
void ModelReflectionComponent::attach(models::DefaultObj* model, const ModelReflectionComponent* source,
                                      const ModelReflectionCtrl::InitArg& arg) {
    if (m_Model != nullptr) {
        return;
    }
    if (source == nullptr) {
        m_Ctrl = std::make_shared<ModelReflectionCtrl>();
        ModelReflectionCtrl* ctrl = m_Ctrl.get();
        ctrl->m_Source = arg.m_Source;
    } else {
        m_Ctrl = source->m_Ctrl;
    }
    m_Model = model;
}

// 0x7100a8aea8
void ModelReflectionComponent::calc() {
    models::DefaultObj* model = m_Model;
    if (model->isHidden()) {
        return;
    }
    ModelReflectionCtrl* ctrl = m_Ctrl.get();
    if (!ctrl->m_Enable || ctrl->m_UpdatedFrame == static_cast<s32>(sys::g_Counter)) {
        return;
    }
    ctrl->m_UpdatedFrame = sys::g_Counter;
    const nn::util::MatrixRowMajor4x3fType& world = model->m_Srt->m_WorldMatrix;
    const ModelReflectionRect* rect = ctrl->m_Source->m_Rect;
    float32x2_t scale = vld1_f32(rect->m_Scale);
    float32x2_t offset = vld1_f32(rect->m_Offset);
    f32 scaleX = vget_lane_f32(scale, 0);
    f32 scaleY = vget_lane_f32(scale, 1);
    f32 offsetX = vget_lane_f32(offset, 0);
    f32 offsetY = vget_lane_f32(offset, 1);
    if (ctrl->m_FitMode == 0) {
        util::ModelBounds bounds;
        if (util::CalcModelBounds(&bounds, model, true)) {
            scaleX = vgetq_lane_f32(bounds.m_Size._v, 0) * 1.01f;
            scaleY = vgetq_lane_f32(bounds.m_Size._v, 1) * 1.01f;
            offsetX = vgetq_lane_f32(bounds.m_Center._v, 0);
            offsetY = vgetq_lane_f32(bounds.m_Center._v, 1);
        }
    }
    // The rectangle's matrix times the world matrix.
    math::Mtx43& screen = *reinterpret_cast<math::Mtx43*>(ctrl->m_ScreenMatrix);
    screen.SetScale(math::Vec3(scaleX, scaleY, 1.0f));
    screen.SetTranslate(math::Vec3(offsetX, offsetY, 0.0f));
    screen = screen * reinterpret_cast<const math::Mtx43&>(world);
}

namespace util {

namespace {

// The box around `sphere`.
nn::g3d::Aabb SphereBox(const nn::g3d::Sphere& sphere) {
    float32x4_t radius = vdupq_n_f32(sphere.radius);
    radius = vsetq_lane_f32(0.0f, radius, 3);
    nn::g3d::Aabb box;
    box.min._v = vsubq_f32(sphere.center._v, radius);
    box.max._v = vaddq_f32(sphere.center._v, radius);
    return box;
}

}  // namespace

// Incomplete: the shapes' boxes are gathered; the bones' part (with `fromBones` the bones' world
// matrices, else the skinned spheres kept in `spheres`, each taken into the model's space through
// the inverse of its world matrix) and the merge of the two boxes are not decompiled yet (the
// function stays U).
// 0x7100a8b148
bool CalcModelBounds(ModelBounds* bounds, models::DefaultObj* model, bool fromBones) {
    nn::util::MatrixRowMajor4x3fType world = model->m_Srt->m_WorldMatrix;
    bounds->m_Box = {};
    bounds->m_Size = {};
    bounds->m_Center = {};
    const nn::g3d::ModelObj* g3d = static_cast<const nn::g3d::ModelObj*>(model->getG3dModel());
    s32 shapeCount = g3d->GetShapeCount();
    bool hasRigid = false;
    bool hasSkinned = false;
    nn::g3d::Aabb rigidBox;
    nn::g3d::Aabb skinnedBox;
    nn::g3d::Sphere skinnedSphere{};
    std::vector<nn::g3d::Sphere> spheres;
    for (s32 i = 0; i < shapeCount; i++) {
        const nn::g3d::ShapeObj* shape = g3d->GetShape(i);
        const Shape* gfxShape = model->m_Shapes[i];
        if (!model->m_Locators->isBoneVisible(shape->GetResource()->GetBoneIndex(), true)) {
            continue;
        }
        if (shape->IsRigidBody()) {
            // The submeshes' boxes, moved by the shape's offset.
            const nn::g3d::Aabb* subMeshes = shape->GetSubMeshBoundingArray();
            nn::g3d::Aabb box;
            box.min._v = vaddq_f32(subMeshes[0].min._v, gfxShape->m_BoundsOffset._v);
            box.max._v = vaddq_f32(subMeshes[0].max._v, gfxShape->m_BoundsOffset._v);
            s32 subMeshCount = shape->GetResource()->GetMesh(0)->GetSubMeshCount();
            for (s32 j = 1; j < subMeshCount; j++) {
                box.Merge(box, subMeshes[j]);
            }
            if (hasRigid) {
                rigidBox.Merge(rigidBox, box);
            } else {
                rigidBox = box;
            }
            hasRigid = true;
        } else if (const nn::g3d::Sphere* sphere = shape->GetBounding()) {
            nn::g3d::Aabb box = SphereBox(*sphere);
            if (hasSkinned) {
                skinnedBox.Merge(skinnedBox, box);
                skinnedSphere.Merge(skinnedSphere, *sphere);
            } else {
                skinnedBox = box;
                skinnedSphere = *sphere;
            }
            spheres.push_back(*sphere);
            hasSkinned = true;
        }
    }
    if (!hasRigid && !hasSkinned) {
        return false;
    }
    math::Mtx43 worldInv(world._m);
    worldInv.Inverse();

    nn::g3d::Aabb shapeBox;
    if (hasRigid && hasSkinned) {
        shapeBox.Merge(rigidBox, skinnedBox);
    } else if (hasRigid) {
        shapeBox = rigidBox;
    } else {
        shapeBox = skinnedBox;
    }

    const nn::g3d::SkeletonObj* skel = g3d->GetSkeleton();
    s32 boneCount = skel->GetBoneCount();
    nn::g3d::Aabb boneBox;
    boneBox.min = nn::util::Vector3f::ConstantZero;
    boneBox.max = nn::util::Vector3f::ConstantZero;
    if (boneCount > 0) {
        bool firstBone = true;
        if (fromBones) {
            const nn::g3d::LocalMtx* localMtxs = skel->GetLocalMtxArray();
            for (s32 i = 0; i < boneCount; i++) {
                if (!model->m_Locators->isBoneVisible(i, true)) {
                    continue;
                }
                nn::util::Vector3fType pos;
                pos._v = localMtxs[i].mtx._m.val[3];
                if (firstBone) {
                    firstBone = false;
                    boneBox.min = pos;
                    boneBox.max = pos;
                } else {
                    boneBox.min._v = vminq_f32(boneBox.min._v, pos._v);
                    boneBox.max._v = vmaxq_f32(boneBox.max._v, pos._v);
                }
            }
        } else {
            const nn::util::MatrixRowMajor4x3fType* worldMtxs = skel->GetWorldMtxArray();
            for (s32 i = 0; i < boneCount; i++) {
                if (!model->m_Locators->isBoneVisible(i, true)) {
                    continue;
                }
                nn::util::Vector3fType pos;
                pos._v = worldMtxs[i]._m.val[3];
                if (firstBone) {
                    firstBone = false;
                    boneBox.min = pos;
                    boneBox.max = pos;
                } else {
                    boneBox.min._v = vminq_f32(boneBox.min._v, pos._v);
                    boneBox.max._v = vmaxq_f32(boneBox.max._v, pos._v);
                }
            }
        }
    }

    auto transformSphere = [&](const nn::g3d::Sphere& s, f32 scale) __attribute__((always_inline)) -> nn::g3d::Aabb {
        math::Vec3 center(s.center._v);
        math::Vec3 c = worldInv.Transform(center);
        math::Vec3 p = worldInv.Transform(
            math::Vec3(center.get_x(), center.get_y() + s.radius, center.get_z()));
        math::Vec3 diff = c - p;
        float32x4_t d2 = vmulq_f32(diff._v, diff._v);
        f32 lenSq = vgetq_lane_f32(d2, 0) + vgetq_lane_f32(d2, 1) + vgetq_lane_f32(d2, 2);
        f32 len = vgetq_lane_f32(vsqrtq_f32(vdupq_n_f32(lenSq)), 0);
        f32 r = std::max(len, 0.1f) * scale;
        nn::g3d::Aabb box;
        float32x4_t rv = vdupq_n_f32(r);
        rv = vsetq_lane_f32(0.0f, rv, 3);
        box.min._v = vsubq_f32(c._v, rv);
        box.max._v = vaddq_f32(c._v, rv);
        return box;
    };

    if (fromBones) {
        if (hasRigid) {
            bool first = true;
            if (hasSkinned) {
                for (const nn::g3d::Sphere& s : spheres) {
                    nn::g3d::Aabb sbox = transformSphere(s, 1.0f);
                    if (first) {
                        first = false;
                        bounds->m_Box = sbox;
                    } else {
                        bounds->m_Box.min._v = vminq_f32(bounds->m_Box.min._v, sbox.min._v);
                        bounds->m_Box.max._v = vmaxq_f32(bounds->m_Box.max._v, sbox.max._v);
                    }
                }
            }
            math::Vec3 min(rigidBox.min._v);
            math::Vec3 max(rigidBox.max._v);
            const math::Vec3 corners[8] = {
                math::Vec3(min.get_x(), min.get_y(), min.get_z()),
                math::Vec3(max.get_x(), min.get_y(), min.get_z()),
                math::Vec3(min.get_x(), max.get_y(), min.get_z()),
                math::Vec3(max.get_x(), max.get_y(), min.get_z()),
                math::Vec3(min.get_x(), min.get_y(), max.get_z()),
                math::Vec3(max.get_x(), min.get_y(), max.get_z()),
                math::Vec3(min.get_x(), max.get_y(), max.get_z()),
                math::Vec3(max.get_x(), max.get_y(), max.get_z()),
            };
#pragma clang loop unroll(full)
            for (s32 i = 0; i < 8; i++) {
                math::Vec3 pt = worldInv.Transform(corners[i]);
                if (first && i == 0) {
                    bounds->m_Box.min._v = pt._v;
                    bounds->m_Box.max._v = pt._v;
                } else {
                    bounds->m_Box.min._v = vminq_f32(bounds->m_Box.min._v, pt._v);
                    bounds->m_Box.max._v = vmaxq_f32(bounds->m_Box.max._v, pt._v);
                }
            }
            bounds->m_Box.min._v = vminq_f32(bounds->m_Box.min._v, boneBox.min._v);
            bounds->m_Box.max._v = vmaxq_f32(bounds->m_Box.max._v, boneBox.max._v);
        } else {
            nn::g3d::Aabb sbox = transformSphere(skinnedSphere, 0.70710677f);
            bounds->m_Box.min._v = vminq_f32(sbox.min._v, boneBox.min._v);
            bounds->m_Box.max._v = vmaxq_f32(sbox.max._v, boneBox.max._v);
        }
    } else {
        if (hasRigid) {
            bounds->m_Box.min._v = vminq_f32(rigidBox.min._v, boneBox.min._v);
            bounds->m_Box.max._v = vmaxq_f32(rigidBox.max._v, boneBox.max._v);
        } else {
            bounds->m_Box.min._v = vminq_f32(skinnedBox.min._v, boneBox.min._v);
            bounds->m_Box.max._v = vmaxq_f32(skinnedBox.max._v, boneBox.max._v);
        }
    }

    bounds->m_ShapeBox = shapeBox;
    bounds->m_Size._v = vsubq_f32(bounds->m_Box.max._v, bounds->m_Box.min._v);
    bounds->m_Center._v = vmulq_n_f32(vaddq_f32(bounds->m_Box.min._v, bounds->m_Box.max._v), 0.5f);
    return true;
}

}  // namespace util

}  // namespace gfx
