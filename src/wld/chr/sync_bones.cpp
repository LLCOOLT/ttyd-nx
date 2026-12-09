// wld::chr::SyncBones: the bodies of an attached resource that follow the "Sync_<n>" bones of a
// character's model (Chr + 0x6f0), and the static tables of the file.

#include "wld/chr/sync_bones.h"

#include <stdio.h>
#include <string.h>

#include "gfx/lct/locator.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "global/c_mesh_wii_u.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "sys/system.h"
#include "wld/fld/player/state.h"

namespace wld {
namespace chr {

namespace {

// The number after "Sync_" in `name`, or -1.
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

static inline const math::Mtx43& GetIdentityMtx() {
    static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
    return s_Identity;
}

// 0x71003d7830
SyncBones::Bone::Bone()
    : m_Locator(nullptr), m_Body(nullptr), m_Parent(nullptr), m_Mode(0), m_Settled(false), m_WasActive(false),
      m_Fixed(false), m_Matrix(GetIdentityMtx()), m_PrevMatrix(GetIdentityMtx()), m_PrevInvMatrix(GetIdentityMtx()),
      m_MtxE0(GetIdentityMtx()) {}

static inline bool RowDiffers(const math::Vec3& a, const math::Vec3& b) {
    return a.get_x() != b.get_x() || a.get_y() != b.get_y() || a.get_z() != b.get_z();
}

static inline float32x4x4_t Multiply4x3(float32x4x4_t a, float32x4x4_t b) {
    float32x4x4_t r;
    for (s32 i = 0; i < 3; i++) {
        float32x4_t v = vmulq_laneq_f32(b.val[0], a.val[i], 0);
        v = vfmaq_laneq_f32(v, b.val[1], a.val[i], 1);
        v = vfmaq_laneq_f32(v, b.val[2], a.val[i], 2);
        r.val[i] = v;
    }
    float32x4_t v = vmulq_laneq_f32(b.val[0], a.val[3], 0);
    v = vfmaq_laneq_f32(v, b.val[1], a.val[3], 1);
    v = vfmaq_laneq_f32(v, b.val[2], a.val[3], 2);
    r.val[3] = vaddq_f32(b.val[3], v);
    return r;
}

// 0x71003d7af0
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
            m_Fixed = true;
            m_Matrix = next;
            return true;
        }
    }
    return false;
}

// 0x71003d7d48
__attribute__((noinline)) void SyncBones::Bone::calc() {
    if (m_Parent != nullptr) {
        return;
    }
    if (m_Fixed) {
        m_Fixed = false;
        f32 det;
        m_PrevMatrix._m = nn::util::neon::MatrixInverse4x3(&det, m_Matrix._m);
    }
    m_PrevInvMatrix = m_PrevMatrix;
}

// 0x71003d7ec4
void SyncBones::setup(const void* source, gfx::ModelObj* model) {
    if (m_Setup) {
        for (size_t i = 0; i < m_Bones.size(); i++) {
            delete m_Bones[i];
        }
    }
    m_Bones.clear();
    m_Setup = true;
    if (source == nullptr) {
        return;
    }

    const u8* const* root = *reinterpret_cast<const u8* const* const*>(source);
    if (root == nullptr) {
        return;
    }
    const u8* table = root[1];
    u32 count = *reinterpret_cast<const u32*>(table + 0x2f8);
    if (count == 0) {
        return;
    }

    u8* bodies = *reinterpret_cast<u8* const*>(table + 0x308);
    gfx::models::DefaultObj* defaultObj = static_cast<gfx::models::DefaultObj*>(model);
    for (u32 i = 0; i < count; i++) {
        Body* body = reinterpret_cast<Body*>(bodies + i * 0x1d0);
        s32 syncIdx = GetSyncIndex(body->getName());
        s32 boneIdx = -1;
        if (syncIdx != -1) {
            nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
            const nn::g3d::ResSkeleton* skeleton = g3dModel->GetResource()->GetSkeleton();
            s32 boneCount = skeleton->GetBoneCount();
            for (s32 j = 0; j < boneCount; j++) {
                const char* boneName = skeleton->GetBone(j)->GetName();
                if (boneName != nullptr && GetSyncIndex(boneName) == syncIdx) {
                    boneIdx = j;
                    break;
                }
            }
        }

        Bone* bone = new Bone();
        m_Bones.push_back(bone);
        bone->m_Body = body;
        if (boneIdx != -1) {
            bone->m_Locator = defaultObj->m_Locators->add(boneIdx);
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

// 0x71003d83b8
void SyncBones::update(const void* matrices, bool sleep, bool force) {
    bool newFrame = m_Frame != static_cast<s32>(sys::g_Counter);
    m_Frame = static_cast<s32>(sys::g_Counter);
    bool reset = force || newFrame;
    for (size_t i = 0; i < m_Bones.size(); i++) {
        Bone* bone = m_Bones[i];
        Body* body = bone->m_Body;
        bool wasActive = bone->m_WasActive;
        u32 flags = body->m_Flags;
        bone->m_WasActive = flags != 0;
        bool awake = sleep ? true : (static_cast<u32>(body->m_State) >> 31) != 0;
        bool settled = bone->m_Settled;
        if (reset) {
            bone->m_Settled = false;
        }
        if (flags != 0 || !awake) {
            body->m_Velocity = 0;
        }
        bool forceUpdate = (wasActive && flags == 0) || force;
        if (bone->m_Mode != 0) {
            continue;
        }
        if (Bone* parent = bone->m_Parent) {
            if (!parent->m_Settled) {
                body->m_Velocity = reinterpret_cast<u64>(
                    reinterpret_cast<CMeshWiiU*>(parent->m_Body)->GetWork());
                continue;
            }
            reinterpret_cast<CMeshWiiU*>(body)->SetMatrix(parent->m_Matrix);
            body->m_Velocity = reinterpret_cast<u64>(
                reinterpret_cast<CMeshWiiU*>(parent->m_Body)->GetWork());
            bone->m_Settled = true;
            continue;
        }
        bool moved = forceUpdate;
        if (flags == 0) {
            moved |= bone->setMatrix(static_cast<const math::Mtx43*>(matrices), forceUpdate);
        }
        if (awake) {
            if (forceUpdate) {
                bone->calc();
            }
            bool recalc = false;
            if (flags != 0) {
                recalc = true;
            } else if (reset && (settled || moved)) {
                Bone* root = bone;
                while (root->m_Parent != nullptr) {
                    root = root->m_Parent;
                }
                bone->m_MtxE0._m = Multiply4x3(bone->m_PrevInvMatrix._m, root->m_Matrix._m);
                static const math::Mtx43 s_Identity(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
                if (RowDiffers(bone->m_MtxE0.get_axis_x(), s_Identity.get_axis_x()) ||
                    RowDiffers(bone->m_MtxE0.get_axis_y(), s_Identity.get_axis_y()) ||
                    RowDiffers(bone->m_MtxE0.get_axis_z(), s_Identity.get_axis_z()) ||
                    RowDiffers(bone->m_MtxE0.get_axis_w(), s_Identity.get_axis_w())) {
                    recalc = true;
                }
            }
            if (recalc) {
                body->m_Velocity = 0;
                if (reset && !forceUpdate) {
                    bone->calc();
                }
            }
        }
        if (moved) {
            Bone* root = bone;
            while (root->m_Parent != nullptr) {
                root = root->m_Parent;
            }
            reinterpret_cast<CMeshWiiU*>(body)->SetMatrix(root->m_Matrix);
            bone->m_Settled = true;
        }
    }
}

// 0x71003d87a8
void SyncBones::updateVisible(const void* chrState, bool hidden) {
    const ChrState* state = static_cast<const ChrState*>(chrState);
    u8 mode = 1;
    bool hide = true;
    if (!hidden) {
        hide = (state->m_StatusFlags & 0x80110000) != 0;
        if (hide) {
            mode = 2;
        }
        if (!hide && (state->m_StyleFlags & 3) == 1) {
            // By bone: each body is shown as its bone is.
            m_VisibleMode = 0;
            for (size_t i = 0; i < m_Bones.size(); i++) {
                Bone* bone = m_Bones[i];
                if (bone->m_Body == nullptr) {
                    continue;
                }
                u32 bit = 0;
                if (bone->m_Locator != nullptr &&
                    !bone->m_Locator->m_Manager->isBoneVisible(bone->m_Locator->m_BoneIndex, true)) {
                    bit = 2;
                }
                bone->m_Body->m_Flags = (bone->m_Body->m_Flags & ~2u) | bit;
            }
            return;
        }
    } else {
        mode = 2;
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

// 0x71003d8d60
// TODO: _GLOBAL__sub_I_sync_bones.cpp, 7.4 KB: the file's static tables. It builds a vector of
// 11 pairs of names (two std::string and a u64 each, 0x38 bytes), vectors of names, of int
// pairs ((2, 3), (3, 3), (1, 4) ... (3, 10)), of Color4f (1, 1, 1, 1) and of float vectors, the
// 0x68-byte array destroyed by 0x71003d8b50 and two vectors of 0x38-byte polymorphic entries
// (0x71003dad74). Not written.
static std::vector<std::vector<f32>> s_FloatVectors;

}  // namespace chr
}  // namespace wld

namespace wld {
namespace fld {
namespace player {
namespace state {

// The util::Property slots of PlaneMode::Params, emitted in this file.
// 0x71003dae18
const char* PlaneMode::Params::GetName() const { return ""; }

// 0x71003dae24
const char* PlaneMode::Params::GetGroup() const { return ""; }

}  // namespace state
}  // namespace player
}  // namespace fld
}  // namespace wld
