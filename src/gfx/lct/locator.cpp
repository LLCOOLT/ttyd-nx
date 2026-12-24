// gfx::lct: locators, transforms bound to a bone of a model, and the manager that keeps a model's locators.

#include "gfx/lct/locator.h"

#include "gfx/model_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {
namespace lct {

namespace {

/** The g3d model of the model whose bones `manager`'s locators follow. */
inline nn::g3d::ModelObj* G3dModelOf(const Manager* manager) {
    return static_cast<nn::g3d::ModelObj*>(manager->m_Model->getG3dModel());
}

/** The box around the submesh boxes of `shape`; nothing for a shape without submeshes. */
inline void CalcShapeBounds(const nn::g3d::ShapeObj* shape, nn::util::Vector3fType* min,
                            nn::util::Vector3fType* max) {
    const nn::g3d::Aabb* boxes = shape->GetSubMeshBoundingArray();
    s32 count = shape->GetResource()->GetSubMeshCount();
    if (count == 0) {
        return;
    }
    for (s32 i = 0; i < count; i++) {
        if (i == 0) {
            *min = boxes[i].min;
            *max = boxes[i].max;
        }
        min->_v = vminq_f32(min->_v, boxes[i].min._v);
        max->_v = vmaxq_f32(max->_v, boxes[i].max._v);
    }
}

}  // namespace

Locator::Locator(Manager* manager, s32 boneIndex)
    : m_Manager(manager), m_BoneIndex(boneIndex), m_ShapeIndex(-1) {
    nn::g3d::ModelObj* model = G3dModelOf(manager);
    m_Skeleton = model->GetSkeleton();
    const nn::g3d::ResDic* dic = m_Skeleton->GetResource()->GetBoneDic();
    m_Name = dic != nullptr ? dic->GetKeyString(m_BoneIndex) : nullptr;
    m_RefCount = 0;
    m_Translate = nullptr;
    m_Scale = nullptr;
    m_Rotate = nullptr;
    m_IsVisible = true;
    m_IsShownByScale = true;
    m_IsBoneVisible = true;
    m_IsApplied = false;
    m_IsEnabled = false;
    m_KeepsBounds = false;
    m_ReplacesLocal = false;
    m_SetsWorldMatrix = false;
    m_SetsTranslation = false;
    m_AddsTranslation = false;
    m_WorldPos = {};
    m_LocalPos = {};
    m_SavedLocal = {};
    m_BoundsMin = {};
    m_BoundsMax = {};
    m_Scale = createSrtOrder_MulScaleVec3(nullptr);
    m_Scale->m_Name = "スケール";
    m_Rotate = createSrtOrder_MulRotateVec3(SrtOrderRotateVec3::AXIS_ORDER_XYZ, nullptr);
    m_Rotate->m_Name = "回転（１）";
    m_Translate = createSrtOrder_MulTranslateVec3(nullptr);
    m_Translate->m_Name = "座標";
    m_SavedLocal = m_Skeleton->GetLocalMtxArray()[m_BoneIndex];
    update();
    const nn::g3d::ResModel* res = G3dModelOf(manager)->GetResource();
    for (s32 i = 0; i < res->GetShapeCount(); i++) {
        if (res->GetShape(i)->GetBoneIndex() == m_BoneIndex) {
            m_ShapeIndex = i;
            break;
        }
    }
    m_IsBoneVisible = G3dModelOf(m_Manager)->IsBoneVisible(m_BoneIndex);
}

Locator::~Locator() {}

/**
 * Before the skeleton is calculated: saves the bone's local transform and replaces it by the locator's (or
 * hides the bone), once per calculation (DefaultObj::calcAnim).
 */
void Locator::applyToBone() {
    if (!m_IsEnabled || m_IsApplied) {
        return;
    }
    nn::g3d::LocalMtx& local = m_Skeleton->GetLocalMtxArray()[m_BoneIndex];
    m_SavedLocal = local;
    if (m_IsVisible && m_IsBoneVisible && m_IsShownByScale) {
        G3dModelOf(m_Manager)->SetBoneVisibility(m_BoneIndex, true);
        update();
        if (!m_SetsWorldMatrix && !m_AddsTranslation) {
            if (m_IsIdentity) {
                return;
            }
            if (m_ReplacesLocal) {
                local.mtx = m_WorldMatrix;
            } else {
                // The matrix product (the SDK's MatrixMultiply4x3) written out.
                float32x4x4_t a = m_WorldMatrix._m;
                float32x4x4_t b = m_SavedLocal.mtx._m;
                float32x4x4_t r;
                for (int i = 0; i < 4; i++) {
                    r.val[i] = nn::util::neon::VectorTransformNormal(a.val[i], b);
                }
                r.val[3] = vaddq_f32(b.val[3], r.val[3]);
                local.mtx._m = r;
            }
        }
    } else if (!m_IsShownByScale) {
        G3dModelOf(m_Manager)->SetBoneVisibility(m_BoneIndex, false);
    } else {
        local.scale._v = vdupq_n_f32(0.0f);
    }
    local.flag &= ~nn::g3d::LocalMtx::FLAG_IDENTITY_MASK;
    m_IsApplied = true;
}

/**
 * After the skeleton is calculated: reads back the bone's positions, restores the saved local transform and,
 * with m_KeepsBounds, keeps the bone's shape bounds.
 */
void Locator::updateFromBone() {
    nn::g3d::LocalMtx& local = m_Skeleton->GetLocalMtxArray()[m_BoneIndex];
    const nn::util::MatrixRowMajor4x3fType& world = m_Skeleton->GetWorldMtxArray()[m_BoneIndex];
    if (!m_IsEnabled && (update(), !m_IsIdentity)) {
        float32x4_t offset = m_WorldMatrix._m.val[3];
        m_WorldPos._v = nn::util::neon::VectorTransform(offset, world._m);
        m_LocalPos._v = nn::util::neon::VectorTransform(offset, local.mtx._m);
    } else {
        m_WorldPos._v = world._m.val[3];
        m_LocalPos._v = local.mtx._m.val[3];
    }
    if (m_IsApplied) {
        local = m_SavedLocal;
        m_IsApplied = false;
    }
    if (m_KeepsBounds) {
        CalcShapeBounds(G3dModelOf(m_Manager)->GetShape(m_ShapeIndex), &m_BoundsMin, &m_BoundsMax);
    }
}

/** The bounds of the locator's shape: the kept ones, or worked out from the model. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) void Locator::getShapeBounds(nn::util::Vector3fType* min,
                                                       nn::util::Vector3fType* max) const {
    if (!m_KeepsBounds) {
        CalcShapeBounds(G3dModelOf(m_Manager)->GetShape(m_ShapeIndex), min, max);
    } else {
        min->_v = m_BoundsMin._v;
        max->_v = m_BoundsMax._v;
    }
}

/** The bounds of the locator's shape, for TextPane::draw: the kept ones, or worked out from the model. */
// FAKE: getShapeBounds without the noinline, so that it is inlined into TextPane::draw at the link.
void Locator::getShapeBoundsLate(nn::util::Vector3fType* min, nn::util::Vector3fType* max) const {
    if (!m_KeepsBounds) {
        CalcShapeBounds(G3dModelOf(m_Manager)->GetShape(m_ShapeIndex), min, max);
    } else {
        min->_v = m_BoundsMin._v;
        max->_v = m_BoundsMax._v;
    }
}

Manager::WorldCallback::~WorldCallback() {}

/**
 * The locator on the bone called `name`, created if there is none yet, with its reference count raised; null
 * if the skeleton has no such bone.
 */
Locator* Manager::find(const char* name) {
    s32 boneIndex = FindBoneIndex(m_Skeleton, name);
    if (boneIndex < 0) {
        return nullptr;
    }
    return add(boneIndex);
}

/** The index of the bone called `name`, -1 when the skeleton has none. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) s32 FindBoneIndex(const nn::g3d::SkeletonObj* skeleton, const char* name) {
    const nn::g3d::ResDic* dic = skeleton->GetResource()->GetBoneDic();
    if (dic == nullptr) {
        return -1;
    }
    return dic->FindIndex(name);
}

/** The locator of bone `boneIndex`; it is made if there is none yet. */
// FAKE: noinline, so that it stays a call.
__attribute__((noinline)) Locator* Manager::find(s32 boneIndex) {
    return add(boneIndex);
}

/**
 * The locator on bone `boneIndex` of `manager`, with its reference count raised, created if there is none
 * yet.
 */
Locator* AddLocator(Manager* manager, s32 boneIndex) {
    Locator* locator = manager->findLocator(boneIndex);
    if (locator == nullptr) {
        locator = new Locator(manager, boneIndex);
        locator->m_RefCount++;
        manager->m_Locators.push_back(*locator);
        return locator;
    }
    locator->m_RefCount++;
    return locator;
}

/** The locator on bone `boneIndex` of `manager`, or null. */
Locator* FindLocator(Manager* manager, s32 boneIndex) {
    return manager->findLocator(boneIndex);
}

/** Whether bone `boneIndex` is shown (and, with `recursive`, every bone above it). */
bool Manager::isBoneVisible(s32 boneIndex, bool recursive) {
    s32 count = m_Skeleton->GetBoneCount();
    if (boneIndex >= count) {
        return false;
    }
    const nn::g3d::ModelObj* model = G3dModelOf(this);
    if (!model->IsBoneVisible(boneIndex)) {
        return false;
    }
    if (!recursive) {
        Locator* locator = findLocator(boneIndex);
        return locator == nullptr || locator->m_IsVisible;
    }
    // The bone and every bone above it.
    s32 bone = boneIndex;
    do {
        Locator* locator = findLocator(bone);
        if (locator != nullptr && !locator->m_IsVisible) {
            return false;
        }
        bone = m_Skeleton->GetBoneArray()[bone].GetParentIndex();
        if (bone >= count) {
            return true;
        }
    } while (model->IsBoneVisible(bone));
    return false;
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

/** The world matrix of bone `boneIndex` in the space of its parent bone, in `out`; `out`. */
nn::util::MatrixRowMajor4x3fType* Manager::getBoneLocalMatrix(nn::util::MatrixRowMajor4x3fType* out,
                                                              s32 boneIndex) const {
    if (boneIndex >= m_Skeleton->GetBoneCount()) {
        return nullptr;
    }
    const nn::util::MatrixRowMajor4x3fType* worlds = m_Skeleton->GetWorldMtxArray();
    s32 parent = m_Skeleton->GetBoneArray()[boneIndex].GetParentIndex();
    float32x4x4_t inverse = MatrixInverse4x3Local(worlds[parent]._m);
    out->_m = nn::util::neon::MatrixMultiply4x3(inverse, worlds[boneIndex]._m);
    return out;
}

/**
 * Run for every bone while the skeleton's world matrices are calculated: a locator that sets its bone's
 * matrix does so here.
 */
void Manager::WorldCallback::Exec(nn::g3d::CalculateWorldCallbackArg& arg,
                                  nn::g3d::WorldMtxManip& manip) {
    // findLocator written out, with the matrix update inside the search loop.
    LocatorList& locators = m_Manager->m_Locators;
    for (LocatorList::iterator it = locators.begin(); it != locators.end(); ++it) {
        if (it->m_BoneIndex != arg.GetBoneIndex()) {
            continue;
        }
        Locator* locator = &*it;
        if (!locator->m_IsEnabled) {
            break;
        }
        if (locator->m_SetsWorldMatrix) {
            *manip.EditMtx() = locator->m_WorldMatrix;
        } else if (locator->m_SetsTranslation || locator->m_AddsTranslation) {
            // FAKE: FAKE_VALUE has no effect; it makes m_SetsTranslation be read again.
            FAKE_VALUE(locator);
            if (locator->m_SetsTranslation) {
                nn::util::MatrixRowMajor4x3fType* mtx = manip.EditMtx();
                mtx->_m.val[3] = locator->m_WorldMatrix._m.val[3];
            } else if (locator->m_AddsTranslation) {
                float32x4x4_t translate = nn::util::MatrixRowMajor4x3f::ConstantZero._m;
                translate.val[3] = locator->m_WorldMatrix._m.val[3];
                nn::util::MatrixRowMajor4x3fType* out = manip.EditMtx();
                out->_m = nn::util::neon::MatrixAdd(translate, manip.EditMtx()->_m);
            }
        }
        break;
    }
    arg.SetCallbackBoneIndex(arg.GetBoneIndex() + 1);
}

}  // namespace lct
}  // namespace gfx
