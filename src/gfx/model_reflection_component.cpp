// gfx::ModelReflectionComponent: fits the picture of a paper character to its place in the reflections. What
// copies of the component share is gfx::ModelReflectionCtrl.

#include <arm_neon.h>

#include <algorithm>
#include <vector>

#include "gfx/model_reflection_component.h"
#include "math/matrix.h"

#include "gfx/lct/locator.h"
#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
#include "gfx/srt.h"
#include "gfx/util/model.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"
#include "nn/util/util_VectorApi.h"
#include "sys/system.h"
#include "fake.h"

namespace gfx {

static_assert(offsetof(ModelReflectionComponent, m_Ctrl) == 0x20, "");

ModelReflectionComponent::ModelReflectionComponent() = default;

ModelReflectionComponent::~ModelReflectionComponent() {
    m_Finalizer.finalize();
    m_Ctrl->m_Finalizer.finalize();
}

/**
 * Binds the component to `model`, sharing `source`'s settings or making new ones from `arg` (Party::init and
 * Player::init).
 */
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

/** Fits the screen matrix to the model once a frame. */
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

/** The box around the sphere of `radius` at `center`. */
inline nn::g3d::Aabb SphereBox(const nn::util::Vector3fType& center, f32 radius) {
    float32x4_t extent = vsetq_lane_f32(0.0f, vdupq_n_f32(radius), 3);
    nn::g3d::Aabb box;
    box.min._v = vsubq_f32(center._v, extent);
    box.max._v = vaddq_f32(center._v, extent);
    return box;
}

/** Grows `box` to hold `other`. */
inline void ExpandBox(nn::g3d::Aabb* box, const nn::g3d::Aabb& other) {
    box->min._v = math::Vec3Static::Minimize(math::Vec3(box->min._v), math::Vec3(other.min._v))._v;
    box->max._v = math::Vec3Static::Maximize(math::Vec3(box->max._v), math::Vec3(other.max._v))._v;
}

/** Grows `box` to hold `other`, or makes it `other` when nothing is in it yet (`first`). */
// FAKE: `first` is a u32 of which bit 0 is tested, not a bool.
inline void AddBox(nn::g3d::Aabb* box, const nn::g3d::Aabb& other, u32* first) {
    if ((*first & 1) != 0) {
        *first = 0;
        box->min._v = other.min._v;
        box->max._v = other.max._v;
    } else {
        ExpandBox(box, other);
    }
}

/** Sets `box` to the box around `sphere`. */
inline void SetSphereBox(nn::g3d::Aabb* box, const nn::g3d::Sphere& sphere) {
    float32x4_t extent = vsetq_lane_f32(0.0f, vdupq_n_f32(sphere.radius), 3);
    box->min._v = vsubq_f32(sphere.center._v, extent);
    box->max._v = vaddq_f32(sphere.center._v, extent);
}

/** The box of the world space sphere `sphere` in the space of `worldInv`, its radius times `scale`. */
inline nn::g3d::Aabb TransformSphereBox(const math::Mtx43& worldInv, const nn::g3d::Sphere& sphere,
                                        f32 scale) {
    math::Vec3 center(sphere.center._v);
    math::Vec3 local = worldInv.Transform(center);
    math::Vec3 edge =
        worldInv.Transform(math::Vec3(center.get_x(), center.get_y() + sphere.radius, center.get_z()));
    f32 radius = std::max((local - edge).Length(), 0.1f) * scale;
    return SphereBox(local, radius);
}

/** The bounds of the shapes of a model whose bones are visible. */
struct ShapeBounds {
    // FAKE: the empty vector is written out pointer by pointer; __builtin_annotation has no effect.
    ShapeBounds() {
        ShapeBounds* self =
            reinterpret_cast<ShapeBounds*>(__builtin_annotation(reinterpret_cast<uintptr_t>(this), "fake"));
        self->m_SpherePtrs[2] = nullptr;
        m_SpherePtrs[1] = nullptr;
        m_SpherePtrs[0] = nullptr;
    }
    ~ShapeBounds() { m_Spheres.~vector(); }
    bool hasRigid() const { return m_HasRigid; }
    bool hasSkinned() const { return m_HasSkinned; }

    nn::g3d::Aabb m_RigidBox;                // 0x00: of the shapes without skinning, in model space
    nn::g3d::Aabb m_SkinnedBox;              // 0x20: around the skinned shapes' spheres
    nn::g3d::Aabb m_Box;                     // 0x40: both
    nn::g3d::Sphere m_SkinnedSphere;         // 0x60: around the skinned shapes' spheres
    union {
        std::vector<nn::g3d::Sphere> m_Spheres;  // 0x80: of each skinned shape
        nn::g3d::Sphere* m_SpherePtrs[3];        // its begin, end and capacity
    };
    bool m_HasRigid = false;                 // 0x98
    bool m_HasSkinned = false;               // 0x99
};
static_assert(sizeof(std::vector<nn::g3d::Sphere>) == sizeof(nn::g3d::Sphere*[3]));
static_assert(offsetof(ShapeBounds, m_HasRigid) == 0x98);

/** Grows `total` to hold `box`, or makes it `box` when it has none yet. */
inline void MergeOrSet(nn::g3d::Aabb* total, const nn::g3d::Aabb& box, bool hasBox) {
    if (hasBox) {
        total->Merge(*total, box);
    } else {
        *total = box;
    }
}

/**
 * Adds the box of a shape without skinning: its submeshes' boxes, of which only the first is moved by the
 * shape's offset.
 */
inline void AddRigidShape(nn::g3d::Aabb* total, const nn::g3d::ShapeObj& shape,
                          const nn::util::Vector3fType& boundsOffset, bool hasBox) {
    const nn::g3d::Aabb* subMeshes = shape.GetSubMeshBoundingArray();
    nn::g3d::Aabb box;
    box.min = subMeshes[0].min;
    box.max = subMeshes[0].max;
    box.min._v = vaddq_f32(boundsOffset._v, box.min._v);
    box.max._v = vaddq_f32(boundsOffset._v, box.max._v);
    for (s32 j = 1; j < shape.GetResource()->GetMesh(0)->GetSubMeshCount(); j++) {
        box.Merge(box, subMeshes[j]);
    }
    MergeOrSet(total, box, hasBox);
}

/** Adds the box around the sphere of a skinned shape. */
inline void AddSkinnedShape(nn::g3d::Aabb* total, const nn::g3d::ShapeObj& shape, bool hasBox) {
    nn::g3d::Aabb box;
    SetSphereBox(&box, *shape.GetBounding());
    MergeOrSet(total, box, hasBox);
}

/** The inverse of the 4x3 matrix `m`: nn::util::neon::MatrixInverse4x3 with its steps in another order. */
static inline float32x4x4_t MatrixInverse4x3Local(float32x4x4_t m) {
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

/** The point `v` transformed by `m`. */
inline math::Vec3 TransformPoint(const math::Mtx43& m, const math::Vec3& v) {
    float32x4_t r = vmulq_laneq_f32(m._m.val[0], v._v, 0);
    r = vfmaq_f32(r, m._m.val[1], vdupq_laneq_f32(v._v, 1));
    r = vfmaq_f32(r, m._m.val[2], vdupq_laneq_f32(v._v, 2));
    return math::Vec3(vaddq_f32(m._m.val[3], r));
}

/**
 * Adds the boxes of the spheres in `list`, taken into the space of `inverse`, to `total`, the first in place
 * of what it holds. False once there was one.
 */
inline bool AddSpheres(nn::g3d::Aabb* total, const math::Mtx43& inverse,
                       const std::vector<nn::g3d::Sphere>& list) {
    u32 first = 1;
    const nn::g3d::Sphere* spheres = list.data();
    size_t count = list.size();
    if (count == 0) {
        return true;
    }
    for (size_t i = 0; i < count; i++) {
        AddBox(total, TransformSphereBox(inverse, spheres[i], 1.0f), &first);
    }
    return (first & 1) != 0;
}

/**
 * The bounds of the shapes of `model` whose bones are visible, with `fromBones` from the bones' matrices
 * instead of the skinned ones; false when there are none (ModelTranslucentComponent and
 * ModelReflectionComponent fit their screen rectangles with it).
 */
bool CalcModelBounds(ModelBounds* bounds, models::DefaultObj* model, bool fromBones) {
    math::Mtx43 worldInv(model->m_Srt->m_WorldMatrix._m);
    bounds->m_Box.min = {};
    bounds->m_Box.max = {};
    bounds->m_Size = {};
    bounds->m_Center = {};

    ShapeBounds shapes;
    {
        const nn::g3d::ModelObj* g3d = static_cast<const nn::g3d::ModelObj*>(model->getG3dModel());
        s32 shapeCount = g3d->GetShapeCount();
        lct::Manager* locators = model->m_Locators;
        bool hasRigid = false;
        bool hasSkinned = false;
        for (s32 i = 0; i < shapeCount; i++) {
            const nn::g3d::ShapeObj* shape = g3d->GetShape(i);
            const Shape* gfxShape = model->m_Shapes[i];
            if (!locators->isBoneVisible(shape->GetResource()->GetBoneIndex(), true)) {
                continue;
            }
            if (shape->IsRigidBody()) {
                AddRigidShape(&shapes.m_RigidBox, *shape, gfxShape->m_BoundsOffset, hasRigid);
                hasRigid = true;
            } else if (const nn::g3d::Sphere* sphere = shape->GetBounding()) {
                AddSkinnedShape(&shapes.m_SkinnedBox, *shape, hasSkinned);
                shapes.m_Spheres.emplace_back(*sphere);
                if (hasSkinned) {
                    shapes.m_SkinnedSphere.Merge(shapes.m_SkinnedSphere, *sphere);
                } else {
                    shapes.m_SkinnedSphere = *sphere;
                }
                hasSkinned = true;
            }
        }
        worldInv._m = MatrixInverse4x3Local(worldInv._m);
        shapes.m_HasRigid = hasRigid;
        shapes.m_HasSkinned = hasSkinned;
    }

    if (shapes.m_HasRigid && shapes.m_HasSkinned) {
        shapes.m_Box.Merge(shapes.m_RigidBox, shapes.m_SkinnedBox);
    } else if (shapes.m_HasRigid) {
        shapes.m_Box = shapes.m_RigidBox;
    } else if (shapes.m_HasSkinned) {
        shapes.m_Box = shapes.m_SkinnedBox;
    }

    // The box of the visible bones' positions, which only a model with skinned shapes takes.
    bool first = true;
    nn::g3d::Aabb boneBox;
    boneBox.min = nn::util::Vector3f::ConstantZero;
    boneBox.max = boneBox.min;
    if (shapes.hasSkinned()) {
        lct::Manager* locators = model->m_Locators;
        const nn::g3d::SkeletonObj* skeleton =
            static_cast<const nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton();
        s32 boneCount = static_cast<const nn::g3d::ResModel*>(model->getResFile())->GetSkeleton()->GetBoneCount();
        for (s32 i = 0; i < boneCount; i++) {
            if (!locators->isBoneVisible(i, true)) {
                continue;
            }
            // In the parent bone's space with `fromBones`, in the world's without.
            float32x4_t pos =
                fromBones ? skeleton->GetLocalMtxArray()[i].mtx._m.val[3] : skeleton->GetWorldMtxArray()[i]._m.val[3];
            if (first) {
                first = false;
                boneBox.min._v = pos;
                boneBox.max._v = pos;
            } else {
                boneBox.min._v = vminq_f32(boneBox.min._v, pos);
                boneBox.max._v = vmaxq_f32(boneBox.max._v, pos);
            }
        }
    }

    // FAKE: a copy.
    const math::Mtx43 inverse = worldInv;
    if (!shapes.hasSkinned() && !shapes.hasRigid()) {
        return false;
    }
    if (shapes.hasRigid()) {
        if (fromBones) {
            bool firstCorner = true;
            if (shapes.hasSkinned()) {
                firstCorner = AddSpheres(&bounds->m_Box, inverse, shapes.m_Spheres);
            }
            // The rigid shapes' box, corner by corner.
            const nn::g3d::Aabb box = shapes.m_RigidBox;
// Kept (possibly original): the pragma unrolls the loop.
#pragma unroll
            for (s32 i = 0; i < 8; i++) {
                const nn::util::Vector3fType& cx = (i & 1) != 0 ? box.max : box.min;
                const nn::util::Vector3fType& cy = (i & 2) != 0 ? box.max : box.min;
                const nn::util::Vector3fType& cz = (i & 4) != 0 ? box.max : box.min;
                math::Vec3 point = TransformPoint(
                    inverse, math::Vec3(nn::util::VectorGetX(cx), nn::util::VectorGetY(cy), nn::util::VectorGetZ(cz)));
                if (firstCorner) {
                    firstCorner = false;
                    bounds->m_Box.max._v = point._v;
                    bounds->m_Box.min._v = point._v;
                } else {
                    bounds->m_Box.min._v = vminq_f32(bounds->m_Box.min._v, point._v);
                    bounds->m_Box.max._v = vmaxq_f32(bounds->m_Box.max._v, point._v);
                }
            }
        } else {
            bounds->m_Box.min._v = shapes.m_RigidBox.min._v;
            bounds->m_Box.max._v = shapes.m_RigidBox.max._v;
        }
    } else if (fromBones) {
        nn::g3d::Aabb box = TransformSphereBox(inverse, shapes.m_SkinnedSphere, 0.70710677f);
        bounds->m_Box.min._v = box.min._v;
        bounds->m_Box.max._v = box.max._v;
    } else {
        bounds->m_Box.min._v = shapes.m_SkinnedBox.min._v;
        bounds->m_Box.max._v = shapes.m_SkinnedBox.max._v;
    }
    if (shapes.hasSkinned()) {
        bounds->m_Box.min._v = vminq_f32(bounds->m_Box.min._v, boneBox.min._v);
        bounds->m_Box.max._v = vmaxq_f32(bounds->m_Box.max._v, boneBox.max._v);
    }

    bounds->m_ShapeBox = shapes.m_Box;
    bounds->m_Size._v = vsubq_f32(bounds->m_Box.max._v, bounds->m_Box.min._v);
    bounds->m_Center._v = vmulq_n_f32(vaddq_f32(bounds->m_Box.min._v, bounds->m_Box.max._v), 0.5f);
    return true;
}

}  // namespace util

}  // namespace gfx
