// wld::chr::SyncBones: the bodies of an attached resource that follow the "Sync_<n>" bones of a
// character's model (Chr + 0x6f0), and the static tables of the file.

#include "wld/chr/sync_bones.h"

#include <stdio.h>
#include <string.h>
#include <iterator>

#include "gfx/lct/locator.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "global/c_collision_scene.h"
#include "global/c_mesh_wii_u.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/util/util_Color.h"
#include "sys/system.h"
#include "wld/fld/player/state.h"
#include "wld/fld/player/plane_mode_statics.h"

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
            math::Mtx43 set = *mtx;
            m_Fixed = true;
            m_Matrix = set;
            return true;
        }
    }
    return false;
}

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
    // FAKE: FAKE_VALUE_FP (docs/FAKES.md): rank r0 after r1_zxyw so Reassociate keeps r1_zxyw * r0.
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
    // FAKE: FAKE_VALUE_FP (docs/FAKES.md): keep c0's product ahead of t1_zxyw's vcombine so c0 allocates v20 and row0 allocates v18.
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

// 0x71003d7d48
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

// The collision scene whose meshes are the bodies: the second pointer of the object `source` points to.
static inline const CCollisionScene* GetScene(const void* source) {
    return static_cast<const CCollisionScene* const*>(*static_cast<const void* const*>(source))[1];
}

// The name of bone `index` of `model`'s skeleton, or null without a name table.
static inline const char* GetBoneName(gfx::ModelObj* model, s32 index) {
    const nn::g3d::ResSkeleton* skeleton =
        static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetSkeleton()->GetResource();
    const nn::g3d::ResDic* dic = skeleton->GetBoneDic();
    return dic != nullptr ? dic->GetKeyString(index) : nullptr;
}

// The bone of `model` named with the sync index of `mesh`, or -1. External: main inlines it only
// at the link, after the body's own GetSyncIndex (the three index slots' order).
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

// 0x71003d7ec4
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

// Moves a body to a matrix: the position from its last row, then the rest.
static inline void SetBodyMatrix(SyncBones::Body* body, const math::Mtx43& matrix) {
    math::Mtx43 mtx = matrix;
    CMeshWiiU* mesh = reinterpret_cast<CMeshWiiU*>(body);
    mesh->m_Origin = mtx.get_axis_w();
    mesh->SetMatrix(mtx);
}

// A body takes the work matrix of the body it follows.
static inline void CopyWork(SyncBones::Body* from, SyncBones::Body* body) {
    body->m_Work = static_cast<const math::Mtx43*>(reinterpret_cast<CMeshWiiU*>(from)->GetWork());
}

// 0x71003d83b8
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

// 0x71003d87a8
void SyncBones::updateVisible(const void* chrState, bool hidden) {
    const ChrState* state = static_cast<const ChrState*>(chrState);
    bool hide;
    u8 mode = 1;
    if (hidden) {
        mode = 2;
        hide = true;
    } else {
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

// The file's static tables (0x71003d8d60, _GLOBAL__sub_I_sync_bones.cpp): a debug curve editor's
// lists. Nothing in main reads them.

namespace {

// FAKE: FAKE_BARRIER (docs/FAKES.md): keep s_CurveTypes copy and destructor loops rolled.
#define FAKE_BARRIER_5() FAKE_BARRIER(); FAKE_BARRIER(); FAKE_BARRIER(); FAKE_BARRIER(); FAKE_BARRIER()
#define FAKE_BARRIER_25() FAKE_BARRIER_5(); FAKE_BARRIER_5(); FAKE_BARRIER_5(); FAKE_BARRIER_5(); FAKE_BARRIER_5()

template <typename T, int NBarriers>
struct RolledIter {
    using iterator_category = std::random_access_iterator_tag;
    using value_type = T;
    using difference_type = ptrdiff_t;
    using pointer = const T*;
    using reference = const T&;

    const T* ptr;
    RolledIter(const T* p) : ptr(p) {}
    const T& operator*() const { return *ptr; }
    __attribute__((always_inline)) RolledIter& operator++() {
#pragma clang loop unroll(full)
        for (int i = 0; i < NBarriers; i++) {
            FAKE_BARRIER();
        }
        ++ptr;
        return *this;
    }
    bool operator!=(const RolledIter& o) const { return ptr != o.ptr; }
    bool operator==(const RolledIter& o) const { return ptr == o.ptr; }
    ptrdiff_t operator-(const RolledIter& o) const { return ptr - o.ptr; }
};

// A curve type of the editor's list (0x38 bytes): the Japanese and English names, the number of
// control points and of extra parameters.
struct BonePair {
    BonePair(const std::string& label, const std::string& name, s32 pointCount, s32 paramCount) {
        m_Label = label;
        m_Name = name;
        m_PointCount = pointCount;
        m_ParamCount = paramCount;
    }
    BonePair(const BonePair& other)
        : m_Label(other.m_Label), m_Name(other.m_Name),
          m_PointCount(other.m_PointCount), m_ParamCount(other.m_ParamCount) {
        FAKE_BARRIER_25();
    }
    ~BonePair() {
        FAKE_BARRIER_25();
    }

    std::string m_Label;  // 0x00
    std::string m_Name;   // 0x18
    s32 m_PointCount;     // 0x30
    s32 m_ParamCount;     // 0x34
};

// A curve and easing type pair of the editor (0x18 bytes).
struct BoneMap {
    BoneMap(s32 curveType, s32 easeType) {
        m_Values = nullptr;
        m_ValueCount = 0;
        m_CurveType = curveType;
        m_EaseType = easeType;
    }

    s32 m_CurveType;      // 0x00: math::bezier CurveType_*
    s32 m_EaseType;       // 0x04: math::bezier EaseType_*, -1 for none
    const f32* m_Values;  // 0x08
    s32 m_ValueCount;     // 0x10
};

// An entry of the editor's two (always empty) target lists (0x38 bytes, polymorphic).
struct EditTarget {
    virtual ~EditTarget();

    u8 pad_8[0x38 - 8];
};

}  // namespace

static const std::string s_Tag = "KP";  // 0x7102546348

// The curve types (0x7102546360), in CurveType_* order.
static const std::vector<BonePair> s_CurveTypes = {
    BonePair("\xe7\x9b\xb4\xe7\xb7\x9a", "Linear", 2, 0),                     // 直線
    BonePair("\xe4\xba\x8c\xe6\xac\xa1\xe6\x9b\xb2\xe7\xb7\x9a", "Quadratic", 3, 0),  // 二次曲線
    BonePair("\xe4\xb8\x89\xe6\xac\xa1\xe6\x9b\xb2\xe7\xb7\x9a", "Cubic", 4, 0),      // 三次曲線
    BonePair("\xe5\x9b\x9b\xe6\xac\xa1\xe6\x9b\xb2\xe7\xb7\x9a", "Quartic", 5, 0),    // 四次曲線
    BonePair("\xe4\xba\x94\xe6\xac\xa1\xe6\x9b\xb2\xe7\xb7\x9a", "Quintic", 6, 0),    // 五次曲線
    BonePair("\xe6\xad\xa3\xe5\xbc\xa6\xe6\x9b\xb2\xe7\xb7\x9a", "Sine", 3, 0),       // 正弦曲線
    BonePair("\xe6\x8c\x87\xe6\x95\xb0\xe6\x9b\xb2\xe7\xb7\x9a", "Exponential", 3, 0),  // 指数曲線
    BonePair("\xe5\x86\x86\xe6\x9b\xb2\xe7\xb7\x9a", "Circular", 3, 0),               // 円曲線
    BonePair("\xe6\x88\xbb\xe3\x82\x8b\xe6\x9b\xb2\xe7\xb7\x9a", "Back", 3, 1),       // 戻る曲線
    BonePair("\xe5\xbc\xbe\xe6\x80\xa7\xe6\x9b\xb2\xe7\xb7\x9a", "Elastic", 3, 2),    // 弾性曲線
    BonePair("\xe8\xb7\xb3\xe3\x81\xad\xe8\xbf\x94\xe3\x82\x8a", "Bounce", 3, 3),     // 跳ね返り
};

// The easing types (0x7102546378), in EaseType_* order.
static __attribute__((always_inline)) const std::vector<std::string> MakeEaseTypes() {
    std::string tmp[4] = {"Custom", "Ease In", "Ease Out", "Ease In Out"};
    return std::vector<std::string>(RolledIter<std::string, 80>(tmp), RolledIter<std::string, 80>(tmp + 4));
}
static const std::vector<std::string> s_EaseTypes = MakeEaseTypes();

// Every curve with every easing (0x7102546390) and their count (0x71025463a8).
static const std::vector<BoneMap> s_CurveEasings = {
    {0, -1}, {0, -1}, {0, -1}, {5, 1}, {5, 2}, {5, 3}, {1, 1}, {1, 2}, {1, 3}, {2, 1}, {2, 2},
    {2, 3},  {3, 1},  {3, 2},  {3, 3}, {4, 1}, {4, 2}, {4, 3}, {6, 1}, {6, 2}, {6, 3}, {7, 1},
    {7, 2},  {7, 3},  {8, 1},  {8, 2}, {8, 3}, {9, 1}, {9, 2}, {9, 3}, {10, 1}, {10, 2}, {10, 3},
};
static const s32 s_CurveEasingCount = static_cast<s32>(s_CurveEasings.size());

// Default control values (0x71025463b0, 0x71025463c8).
static __attribute__((always_inline)) const std::vector<std::vector<f32>> MakeDefaultValues() {
    std::vector<f32> tmp[4] = {
        {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
        {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
    };
    return std::vector<std::vector<f32>>(RolledIter<std::vector<f32>, 80>(tmp), RolledIter<std::vector<f32>, 80>(tmp + 4));
}
static const std::vector<std::vector<f32>> s_DefaultValues = MakeDefaultValues();
static const std::vector<std::vector<f32>> s_DefaultValues2 = MakeDefaultValues();

static const std::vector<nn::util::Color4f> s_CurveColors = {{{1.0f, 1.0f, 1.0f, 1.0f}}};  // 0x71025463e0
static const std::vector<nn::util::Color4f> s_PointColors = {{{1.0f, 1.0f, 1.0f, 1.0f}}};  // 0x71025463f8

// Sizes (0x7102546410).
static __attribute__((always_inline)) const std::vector<std::vector<f32>> MakeSizes() {
    std::vector<f32> tmp[11] = {
        {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f},
        {2.0f, 2.0f, 2.0f, 2.0f}, {4.0f, 4.0f, 4.0f, 4.0f}, {4.0f, 4.0f, 4.0f, 4.0f},
    };
    return std::vector<std::vector<f32>>(RolledIter<std::vector<f32>, 30>(tmp), RolledIter<std::vector<f32>, 30>(tmp + 11));
}
static const std::vector<std::vector<f32>> s_Sizes = MakeSizes();

static const std::vector<nn::util::Color4f> s_BackColors = {{{0.0f, 0.0f, 0.0f, 0.0f}}};  // 0x7102546428

// The editor's modes (0x7102546440): 無効, 通常モード, 組立モード.
static __attribute__((always_inline)) const std::vector<std::string> MakeModes() {
    std::string tmp[3] = {
        "\xe7\x84\xa1\xe5\x8a\xb9",
        "\xe9\x80\x9a\xe5\xb8\xb8\xe3\x83\xa2\xe3\x83\xbc\xe3\x83\x89",
        "\xe7\xb5\x84\xe7\xab\x8b\xe3\x83\xa2\xe3\x83\xbc\xe3\x83\x89",
    };
    return std::vector<std::string>(RolledIter<std::string, 110>(tmp), RolledIter<std::string, 110>(tmp + 3));
}
static const std::vector<std::string> s_Modes = MakeModes();

// The editor's menus (0x7102546458): カーブ選択, メインメニュー.
static __attribute__((always_inline)) const std::vector<std::string> MakeMenus() {
    std::string tmp[2] = {
        "\xe3\x82\xab\xe3\x83\xbc\xe3\x83\x96\xe9\x81\xb8\xe6\x8a\x9e",
        "\xe3\x83\xa1\xe3\x82\xa4\xe3\x83\xb3\xe3\x83\xa1\xe3\x83\x8b\xe3\x83\xa5\xe3\x83\xbc",
    };
    return std::vector<std::string>(RolledIter<std::string, 160>(tmp), RolledIter<std::string, 160>(tmp + 2));
}
static const std::vector<std::string> s_Menus = MakeMenus();

// One curve being edited (0x68 bytes).
struct CurveSlot {
    CurveSlot() : m_Curve(-1), m_Values(6) {
        // FAKE: FAKE_BARRIER (docs/FAKES.md): push CurveSlot() loop-unroll cost over the threshold so s_Slots[10] stays rolled.
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        FAKE_BARRIER();
        // FAKE: unroll(disable) (docs/FAKES.md): main keeps the 6-element zeroing loop rolled.
#pragma clang loop unroll(disable)
        for (s32 i = 0; i < 6; i++) {
            m_In[i] = 0.0f;
            m_Out[i] = 0.0f;
            m_Values[i] = 0.0f;
        }
        m_ScaleX = 1.0f;
        m_ScaleY = 1.0f;
        m_Flags = 0;
        m_Ease = 0;
        m_Count = 1;
    }

    s32 m_Curve;               // 0x00
    s32 m_Ease;                // 0x04
    s32 m_Count;               // 0x08
    f32 m_In[6];               // 0x0c
    f32 m_Out[6];              // 0x24
    std::vector<f32> m_Values; // 0x40
    f32 m_ScaleX;              // 0x58
    f32 m_ScaleY;              // 0x5c
    s32 m_Flags;               // 0x60
};

static CurveSlot s_Slots[10];  // 0x7102546470 (destroyed by 0x71003d8b50)

static std::vector<EditTarget> s_Targets;      // 0x7102546880
static std::vector<EditTarget> s_TargetsPrev;  // 0x7102546898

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
