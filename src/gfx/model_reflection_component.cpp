// gfx::ModelReflectionComponent.

#include "gfx/model_reflection_component.h"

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
    f32 scaleX = rect->m_Scale[0];
    f32 scaleY = rect->m_Scale[1];
    f32 offsetX = rect->m_Offset[0];
    f32 offsetY = rect->m_Offset[1];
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
    for (s32 i = 0; i < 4; i++) {
        f32 x = world._m.val[0][i];
        f32 y = world._m.val[1][i];
        f32 z = world._m.val[2][i];
        f32 w = world._m.val[3][i];
        ctrl->m_ScreenMatrix[0][i] = x * scaleX;
        ctrl->m_ScreenMatrix[1][i] = y * scaleY;
        ctrl->m_ScreenMatrix[2][i] = z;
        ctrl->m_ScreenMatrix[3][i] = w + x * offsetX + y * offsetY;
    }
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
            } else {
                skinnedBox = box;
            }
            spheres.push_back(*sphere);
            hasSkinned = true;
        }
    }
    if (!hasRigid && !hasSkinned) {
        return false;
    }
    bounds->m_ShapeBox = hasRigid ? rigidBox : skinnedBox;
    if (hasRigid && hasSkinned) {
        bounds->m_ShapeBox.Merge(rigidBox, skinnedBox);
    }
    // TODO: the bones' boxes (fromBones picks the table at 0x18, stride 0x60, else the one at
    // 0x20, stride 0x40, of the skeleton), each through `world`'s inverse, into bounds->m_Box.
    (void)world;
    (void)fromBones;
    bounds->m_Box = bounds->m_ShapeBox;
    bounds->m_Size._v = vsubq_f32(bounds->m_Box.max._v, bounds->m_Box.min._v);
    bounds->m_Center._v = vmulq_n_f32(vaddq_f32(bounds->m_Box.min._v, bounds->m_Box.max._v), 0.5f);
    return true;
}

}  // namespace util

}  // namespace gfx
