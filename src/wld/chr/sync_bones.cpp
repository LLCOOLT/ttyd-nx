// wld::chr::SyncBones: the bodies of an attached resource that follow the "Sync_<n>" bones of a
// character's model (Chr + 0x6f0), and the static tables of the file.

#include "wld/chr/sync_bones.h"

#include <stdio.h>
#include <string.h>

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
            math::Mtx43 set = *mtx;
            m_Fixed = true;
            m_Matrix = set;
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

// The file's static tables (0x71003d8d60, _GLOBAL__sub_I_sync_bones.cpp): a debug curve editor's
// lists. Nothing in main reads them.

namespace {

// A curve type of the editor's list (0x38 bytes): the Japanese and English names, the number of
// control points and of extra parameters.
struct BonePair {
    BonePair(const std::string& label, const std::string& name, s32 pointCount, s32 paramCount) {
        m_Label = label;
        m_Name = name;
        m_PointCount = pointCount;
        m_ParamCount = paramCount;
    }

    std::string m_Label;  // 0x00
    std::string m_Name;   // 0x18
    s32 m_PointCount;     // 0x30
    s32 m_ParamCount;     // 0x34
};

// A curve and easing type pair of the editor (0x18 bytes).
struct BoneMap {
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
static const std::vector<std::string> s_EaseTypes = {"Custom", "Ease In", "Ease Out", "Ease In Out"};

// Every curve with every easing (0x7102546390) and their count (0x71025463a8).
static const std::vector<BoneMap> s_CurveEasings = {
    {0, -1}, {0, -1}, {0, -1}, {5, 1}, {5, 2}, {5, 3}, {1, 1}, {1, 2}, {1, 3}, {2, 1}, {2, 2},
    {2, 3},  {3, 1},  {3, 2},  {3, 3}, {4, 1}, {4, 2}, {4, 3}, {6, 1}, {6, 2}, {6, 3}, {7, 1},
    {7, 2},  {7, 3},  {8, 1},  {8, 2}, {8, 3}, {9, 1}, {9, 2}, {9, 3}, {10, 1}, {10, 2}, {10, 3},
};
static const s32 s_CurveEasingCount = static_cast<s32>(s_CurveEasings.size());

// Default control values (0x71025463b0, 0x71025463c8).
static const std::vector<std::vector<f32>> s_DefaultValues = {
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
};
static const std::vector<std::vector<f32>> s_DefaultValues2 = {
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
    {0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f},
};

static const std::vector<nn::util::Color4f> s_CurveColors = {{{1.0f, 1.0f, 1.0f, 1.0f}}};  // 0x71025463e0
static const std::vector<nn::util::Color4f> s_PointColors = {{{1.0f, 1.0f, 1.0f, 1.0f}}};  // 0x71025463f8

// Sizes (0x7102546410).
static const std::vector<std::vector<f32>> s_Sizes = {
    {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f},
    {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f}, {0.0f, 0.0f, 0.0f, 0.0f},
    {2.0f, 2.0f, 2.0f, 2.0f}, {4.0f, 4.0f, 4.0f, 4.0f}, {4.0f, 4.0f, 4.0f, 4.0f},
};

static const std::vector<nn::util::Color4f> s_BackColors = {{{0.0f, 0.0f, 0.0f, 0.0f}}};  // 0x7102546428

// The editor's modes (0x7102546440): 無効, 通常モード, 組立モード.
static const std::vector<std::string> s_Modes = {
    "\xe7\x84\xa1\xe5\x8a\xb9",
    "\xe9\x80\x9a\xe5\xb8\xb8\xe3\x83\xa2\xe3\x83\xbc\xe3\x83\x89",
    "\xe7\xb5\x84\xe7\xab\x8b\xe3\x83\xa2\xe3\x83\xbc\xe3\x83\x89",
};

// The editor's menus (0x7102546458): カーブ選択, メインメニュー.
static const std::vector<std::string> s_Menus = {
    "\xe3\x82\xab\xe3\x83\xbc\xe3\x83\x96\xe9\x81\xb8\xe6\x8a\x9e",
    "\xe3\x83\xa1\xe3\x82\xa4\xe3\x83\xb3\xe3\x83\xa1\xe3\x83\x8b\xe3\x83\xa5\xe3\x83\xbc",
};

// One curve being edited (0x68 bytes).
struct CurveSlot {
    CurveSlot() : m_Curve(-1), m_Values(6) {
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
