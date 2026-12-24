// wld::chr::SyncBones: the bodies of an attached resource that follow the "Sync_<n>" bones of a
// character's model (Chr + 0x6f0).

#include "wld/chr/sync_bones.h"

#include <stdio.h>
#include <string.h>

#include "gfx/lct/locator.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "global/c_collision_scene.h"
#include "global/c_mesh_wii_u.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "sys/system.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace chr {

namespace {

/** The number after "Sync_" in `name`, or -1. */
s32 GetSyncIndex(const char* name) {
    if (strncmp(name, "Sync_", 5) != 0) {
        return -1;
    }
    u32 index = 0;
    if (sscanf(name + 5, "%u", &index) == 0) {
        return -1;
    }
    return static_cast<s32>(index);
}

}  // namespace

/** The identity matrix. */
static inline const math::Mtx43& GetIdentityMtx() {
    static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    return s_Identity;
}

SyncBones::Bone::Bone()
    : m_Locator(nullptr), m_Body(nullptr), m_Parent(nullptr), m_Mode(0), m_Settled(false), m_WasActive(false),
      m_Fixed(false), m_Matrix(GetIdentityMtx()), m_PrevMatrix(GetIdentityMtx()), m_PrevInvMatrix(GetIdentityMtx()),
      m_MtxE0(GetIdentityMtx()) {}

/** Whether two rows of a matrix differ in x, y or z. */
static inline bool RowDiffers(const math::Vec3& a, const math::Vec3& b) {
    return a.get_x() != b.get_x() || a.get_y() != b.get_y() || a.get_z() != b.get_z();
}

bool SyncBones::Bone::setMatrix(const math::Mtx43* mtx, bool force) {
    math::Mtx43 local;
    if (m_Mode == 0 && m_Locator != nullptr) {
        // The bone's world matrix from its locator's skeleton.
        local._m = m_Locator->m_Skeleton->GetWorldMtxArray()[m_Locator->m_BoneIndex]._m;
        mtx = &local;
    }
    math::Mtx43 next = *mtx;
    if (force || RowDiffers(m_Matrix.get_axis_x(), next.get_axis_x()) ||
        RowDiffers(m_Matrix.get_axis_y(), next.get_axis_y()) ||
        RowDiffers(m_Matrix.get_axis_z(), next.get_axis_z()) ||
        RowDiffers(m_Matrix.get_axis_w(), next.get_axis_w())) {
        static const math::Mtx43 s_Zero(nn::util::MatrixRowMajor4x3f::ConstantZero);
        if (!(next == s_Zero)) {
            math::Mtx43 set = *mtx;
            m_Fixed = true;
            m_Matrix = set;
            return true;
        }
    }
    return false;
}

/** The inverse of a 4x3 matrix (its three axes and its position). */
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
    float32x4_t r0 = m.val[0];
    // FAKE: an empty asm hides the first row, so that it stays the second factor of the product below.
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
    float32x2_t t2_zxyw_lo =
        nn::util::neon::VectorSwizzle2(t.val[2], nn::util::neon::detail::SwizzleZX);
    float32x2_t t2_zxyw_hi =
        nn::util::neon::VectorSwizzle2(t.val[2], nn::util::neon::detail::SwizzleYW);
    float32x4_t t2_yzxw = nn::util::neon::VectorSwizzle(
        t.val[2], nn::util::neon::detail::SwizzleYZ, nn::util::neon::detail::SwizzleXW);
    float32x2_t t1_zxyw_lo =
        nn::util::neon::VectorSwizzle2(t.val[1], nn::util::neon::detail::SwizzleZX);
    float32x4_t t2_zxyw = vcombine_f32(t2_zxyw_lo, t2_zxyw_hi);
    float32x2_t t1_zxyw_hi =
        nn::util::neon::VectorSwizzle2(t.val[1], nn::util::neon::detail::SwizzleYW);
    float32x4_t c0_mul = vmulq_f32(t1_yzxw, t2_zxyw);
    // FAKE: an empty asm, so that c0's product is worked out first.
    FAKE_VALUE_FP(c0_mul);
    float32x4_t t1_zxyw = vcombine_f32(t1_zxyw_lo, t1_zxyw_hi);
    float32x4_t c0 = vfmsq_f32(c0_mul, t2_yzxw, t1_zxyw);
    float32x4_t row0 = vmulq_f32(rcp, c0);

    float32x4_t t0_zxyw = nn::util::neon::VectorSwizzle(
        t.val[0], nn::util::neon::detail::SwizzleZX, nn::util::neon::detail::SwizzleYW);
    float32x2_t t0_yzxw_lo =
        nn::util::neon::VectorSwizzle2(t.val[0], nn::util::neon::detail::SwizzleYZ);
    float32x2_t t0_yzxw_hi =
        nn::util::neon::VectorSwizzle2(t.val[0], nn::util::neon::detail::SwizzleXW);
    float32x4_t c1_mul = vmulq_f32(t2_yzxw, t0_zxyw);
    float32x4_t t0_yzxw = vcombine_f32(t0_yzxw_lo, t0_yzxw_hi);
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

// FAKE: noinline: keeps it a function of its own, as in the original.
__attribute__((noinline)) void SyncBones::Bone::calc() {
    if (m_Parent != nullptr) {
        return;
    }
    if (m_Fixed) {
        m_Fixed = false;
        m_PrevMatrix._m = MatrixInverse4x3Local(m_Matrix._m);
    }
    m_PrevInvMatrix = m_PrevMatrix;
}

/** The collision scene whose meshes are the bodies: the second pointer of the object `source` points to. */
static inline const CCollisionScene* GetScene(const void* source) {
    return static_cast<const CCollisionScene* const*>(*static_cast<const void* const*>(source))[1];
}

/** The name of bone `index` of `model`'s skeleton, or null without a name table. */
static inline const char* GetBoneName(gfx::ModelObj* model, s32 index) {
    const nn::g3d::ResSkeleton* skeleton =
        static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton()->GetResource();
    const nn::g3d::ResDic* dic = skeleton->GetBoneDic();
    return dic != nullptr ? dic->GetKeyString(index) : nullptr;
}

/** The bone of `model` named with the sync index of `mesh`, or -1. */
s32 FindSyncBone(gfx::ModelObj* model, CMeshWiiU* mesh) {
    s32 syncIdx = GetSyncIndex(mesh->GetName());
    if (syncIdx != -1) {
        s32 boneCount = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton()->GetBoneCount();
        for (s32 j = 0; j < boneCount; j++) {
            if (syncIdx == GetSyncIndex(GetBoneName(model, j))) {
                return j;
            }
        }
    }
    return -1;
}

void SyncBones::setup(const void* source, gfx::ModelObj* model) {
    if (m_Setup) {
        for (size_t i = 0; i < m_Bones.size(); i++) {
            delete m_Bones[i];
        }
    }
    m_Setup = true;
    m_Bones.clear();
    if (*static_cast<const void* const*>(source) == nullptr) {
        return;
    }
    u32 count = GetScene(source)->m_Model.m_MeshCount;
    if (count == 0) {
        return;
    }

    gfx::models::DefaultObj* defaultObj = static_cast<gfx::models::DefaultObj*>(model);
    for (u32 i = 0; i < count; i++) {
        CMeshWiiU* mesh = GetScene(source)->GetMesh(i);
        s32 boneIdx = FindSyncBone(model, mesh);

        Bone* bone = new Bone();
        m_Bones.push_back(bone);
        bone->m_Body = reinterpret_cast<Body*>(mesh);
        if (boneIdx != -1) {
            bone->m_Locator = defaultObj->m_Locators->add(boneIdx);
        } else {
            // No bone for the body: the index is read again (for a message the release build drops)
            // and the body keeps its place.
            GetSyncIndex(mesh->GetName());
            mesh->ApplyTranslate();
        }
    }

    for (size_t i = 0; i < m_Bones.size(); i++) {
        for (size_t j = 0; j < i; j++) {
            if (m_Bones[j]->m_Locator == m_Bones[i]->m_Locator) {
                m_Bones[i]->m_Parent = m_Bones[j];
                break;
            }
        }
    }
    for (size_t i = 0; i < m_Bones.size(); i++) {
        if (m_Bones[i]->m_Body != nullptr) {
            m_Bones[i]->m_Body->m_Flags |= 2;
        }
    }
}

/** Moves a body to a matrix: the position from its last row, then the rest. */
static inline void SetBodyMatrix(SyncBones::Body* body, const math::Mtx43& matrix) {
    math::Mtx43 mtx = matrix;
    CMeshWiiU* mesh = reinterpret_cast<CMeshWiiU*>(body);
    mesh->m_Origin = mtx.get_axis_w();
    mesh->SetMatrix(mtx);
}

/** A body takes the work matrix of the body it follows. */
static inline void CopyWork(SyncBones::Body* from, SyncBones::Body* body) {
    body->m_Work = static_cast<const math::Mtx43*>(reinterpret_cast<CMeshWiiU*>(from)->GetWork());
}

void SyncBones::update(const void* matrices, bool sleep, bool force) {
    bool newFrame = m_Frame != static_cast<s32>(sys::g_Counter);
    m_Frame = static_cast<s32>(sys::g_Counter);
    bool reset = force || newFrame;
    for (size_t i = 0; i < m_Bones.size(); i++) {
        Bone* bone = m_Bones[i];
        u32 flags = bone->m_Body->m_Flags;
        bool active = flags != 0;
        bool inactive = flags == 0;
        bool wasActive = bone->m_WasActive;
        bone->m_WasActive = active;
        bool released = wasActive && inactive;
        bool awake = sleep ? true : (static_cast<u32>(bone->m_Body->m_State) >> 31) != 0;
        bool settled = bone->m_Settled;
        if (reset) {
            bone->m_Settled = false;
        }
        if (flags != 0 || !awake) {
            bone->m_Body->m_Work = nullptr;
        }
        // Once a bone lets go of its body, the bones after it are updated too.
        force = released || force;
        if (bone->m_Mode != 0) {
            continue;
        }
        if (Bone* parent = bone->m_Parent) {
            if (parent->m_Settled) {
                SetBodyMatrix(bone->m_Body, parent->m_Matrix);
                CopyWork(bone->m_Parent->m_Body, bone->m_Body);
                bone->m_Settled = true;
            } else {
                CopyWork(parent->m_Body, bone->m_Body);
            }
            continue;
        }
        bool moved = force;
        if (flags == 0) {
            moved = bone->setMatrix(static_cast<const math::Mtx43*>(matrices), force) || moved;
        }
        if (awake) {
            if (force) {
                bone->calc();
            }
            if (flags != 0) {
                bone->m_Body->m_Work = nullptr;
            } else if (reset) {
                bone->m_Body->m_Work = nullptr;
                if (settled || moved) {
                    bone->m_MtxE0 = bone->getRoot()->m_PrevInvMatrix * bone->getRoot()->m_Matrix;
                    static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
                    if (RowDiffers(bone->m_MtxE0.get_axis_x(), s_Identity.get_axis_x()) ||
                        RowDiffers(bone->m_MtxE0.get_axis_y(), s_Identity.get_axis_y()) ||
                        RowDiffers(bone->m_MtxE0.get_axis_z(), s_Identity.get_axis_z()) ||
                        RowDiffers(bone->m_MtxE0.get_axis_w(), s_Identity.get_axis_w())) {
                        bone->m_Body->m_Work = &bone->m_MtxE0;
                    }
                }
            }
            if (reset && !force) {
                bone->calc();
            }
        }
        if (moved) {
            SetBodyMatrix(bone->m_Body, bone->getRoot()->m_Matrix);
            bone->m_Settled = true;
        }
    }
}

void SyncBones::updateVisible(const void* chrState, bool hidden) {
    const ChrState* state = static_cast<const ChrState*>(chrState);
    bool hide;
    u8 mode = 1;
    if (hidden) {
        mode = 2;
        hide = true;
    } else {
        // STATUS_NO_TOUCH and the bits 20 and 31, whose meaning is not known.
        u32 flags = state->m_StatusFlags & 0x80110000;
        hide = flags != 0;
        mode += hide;
        if (!hide & ((state->m_StyleFlags & 3) == 1)) {
            m_VisibleMode = 0;
            for (size_t i = 0; i < m_Bones.size(); i++) {
                Bone* bone = m_Bones[i];
                if (bone->m_Body == nullptr) {
                    continue;
                }
                if (bone->m_Locator != nullptr) {
                    bool visible = bone->m_Locator->m_Manager->isBoneVisible(bone->m_Locator->m_BoneIndex, true);
                    bone->m_Body->m_Flags = (bone->m_Body->m_Flags & ~2u) | (visible ? 0 : 2);
                } else {
                    bone->m_Body->m_Flags &= ~2u;
                }
            }
            return;
        }
    }
    if (m_VisibleMode == mode) {
        return;
    }
    m_VisibleMode = mode;
    u32 bit = hide ? 2 : 0;
    for (size_t i = 0; i < m_Bones.size(); i++) {
        Body* body = m_Bones[i]->m_Body;
        if (body != nullptr) {
            body->m_Flags = (body->m_Flags & ~2u) | bit;
        }
    }
}

}  // namespace chr
}  // namespace wld
