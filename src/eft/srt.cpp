#include "eft/srt.h"

#include <math.h>
#include <string.h>

#include "eft/effect.h"
#include "eft/emitter.h"
#include "nn/g3d/g3d_SkeletonObj.h"
#include "wld/base/model.h"
#include "wld/chr/chr.h"

namespace eft {

Srt::Srt() : m_Bind(nullptr), m_Translate(nullptr), m_Scale(nullptr), m_Rotate(nullptr),
        m_Matrix(nullptr) {
    m_BindWork = operator new(WORK_SIZE);
    m_WorldMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    u8* work = static_cast<u8*>(m_BindWork) + ORDERS_OFFSET;
    m_Scale = createSrtOrder_MulScaleVec3(work);
    m_Scale->m_Name = "スケール（１）";
    work += (m_Scale->m_PlacementSize + 0xfu) & ~0xfu;
    m_Rotate = createSrtOrder_MulRotateVec3(0, work);
    m_Rotate->m_Name = "回転（１）";
    work += (m_Rotate->m_PlacementSize + 0xfu) & ~0xfu;
    m_Translate = createSrtOrder_MulTranslateVec3(work);
    m_Translate->m_Name = "座標（１）";
}

Srt::~Srt() {
    clearOrders();
    operator delete(m_BindWork);
}

void Srt::bind(const wld::chr::ChrHandle& chr, const char* bone, u8 flags) {
    createBind();
    m_Bind->bind(chr, bone);
    m_Bind->m_BindFlags = flags;
}

void SrtBind::bind(const wld::chr::ChrHandle& chr, const char* bone) {
    m_IsBound = true;
    m_FollowsChr = true;
    m_Chr = chr;
    if (bone != nullptr) {
        strcpy(m_BoneName, bone);
        m_BoneIndex = -1;
        if (m_Chr.get() != nullptr) {
            gfx::models::DefaultObj* obj = m_Chr->m_ModelLoads.m_Model->getCurrentObj();
            if (obj != nullptr) {
                m_BoneIndex = obj->m_Locators->findBoneIndex(m_BoneName);
            }
        }
    } else {
        m_BoneName[0] = 0;
        m_BoneIndex = -1;
    }
}

// Makes an order follow the bone `bone` of a model. A function of its own with internal linkage:
// as an inline member it is imported by the units that call eft::Srt::bind and stops being inlined
// here.
static void BindModel(SrtBind* bind, const gfx::Handle<gfx::models::DefaultObj>& model,
                      const char* bone) {
    bind->m_FollowsChr = false;
    bind->m_IsBound = true;
    bind->m_Model.set(model.get());
    gfx::models::DefaultObj* obj = static_cast<gfx::models::DefaultObj*>(model.get());
    bind->m_BoneIndex =
        obj != nullptr && bone != nullptr ? obj->m_Locators->findBoneIndex(bone) : -1;
}

void Srt::bind(const gfx::Handle<gfx::models::DefaultObj>& model, const char* bone, u8 flags) {
    createBind();
    BindModel(m_Bind, model, bone);
    m_Bind->m_BindFlags = flags;
}

bool SrtBind::update() {
    if (!m_IsBound || m_IsUpdated) {
        return false;
    }
    if (m_HasMatrix && m_KeepsMatrix) {
        return true;
    }
    gfx::models::DefaultObj* obj;
    if (m_FollowsChr) {
        wld::chr::Chr* chr = m_Chr.get();
        if (chr == nullptr) {
            return lose();
        }
        obj = chr->m_ModelLoads.m_Model->getCurrentObj();
        gfx::Handle<gfx::ModelObj> old;
        old = m_Model;
        m_Model.set(obj);
        if (m_BoneIndex >= 0 && old.get() != m_Model.get()) {
            s32 index;
            if (m_BoneName[0] == 0 ||
                (index = obj->m_Locators->findBoneIndex(m_BoneName)) < 0) {
                m_Model.m_Index = util::HANDLE_INDEX_NONE;
                m_Model.m_Type = util::HANDLE_TYPE_NONE;
                m_IsUpdated = true;
                m_Model.m_Serial = 0;
                m_Model.m_Object = nullptr;
                m_BoneIndex = -1;
                return false;
            }
            if (m_BoneIndex >=
                static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton()->GetBoneCount()) {
                m_BoneIndex = index;
            }
        }
        Emitter* emitter = static_cast<Emitter*>(m_Srt);
        if (emitter->m_Effect != nullptr) {
            bool visible = chr->isActive();
            emitter = static_cast<Emitter*>(m_Srt);
            if (visible) {
                visible = emitter->m_Effect->isShown();
            }
            emitter->m_IsFinished = visible;
        }
    } else {
        obj = static_cast<gfx::models::DefaultObj*>(m_Model.get());
        if (obj == nullptr) {
            return lose();
        }
        Emitter* emitter = static_cast<Emitter*>(m_Srt);
        Effect* effect = emitter->m_Effect;
        if (effect != nullptr) {
            bool visible = false;
            if (!obj->isHidden() && effect->isShown()) {
                if (m_BoneIndex < 0) {
                    visible = true;
                } else {
                    visible = obj->m_Locators->isBoneVisible(m_BoneIndex, true);
                    emitter = static_cast<Emitter*>(m_Srt);
                }
            }
            emitter->m_IsFinished = visible;
        }
    }
    if (m_BoneIndex < 0) {
        m_BoneMatrix = obj->m_Srt->m_WorldMatrix;
    } else {
        const nn::g3d::SkeletonObj* skeleton =
            static_cast<nn::g3d::ModelObj*>(obj->getG3dModel())->GetSkeleton();
        memmove(&m_BoneMatrix, &skeleton->GetWorldMtxArray()[m_BoneIndex], sizeof(m_BoneMatrix));
    }
    m_HasMatrix = true;
    return true;
}

namespace {

// The length of a matrix row (the scale along that axis).
inline f32 RowLength(float32x4_t row) {
    return sqrtf(row[0] * row[0] + row[1] * row[1] + row[2] * row[2]);
}

// A row scaled to unit length; a zero row stays zero.
inline float32x4_t RowNormalize(float32x4_t row) {
    f32 lengthSquared = row[0] * row[0] + row[1] * row[1] + row[2] * row[2];
    f32 inverse = lengthSquared == 0.0f ? 0.0f : 1.0f / sqrtf(lengthSquared);
    return float32x4_t{row[0] * inverse, row[1] * inverse, row[2] * inverse, 0.0f};
}

}  // namespace

// Multiplies the owner's world matrix by the parts of the bone matrix m_BindFlags picks: bit 0
// the translation, bit 1 the rotation, bit 2 the scale.
// 0x7100931da8
void SrtBind::apply() {
    if (!m_IsBound) {
        return;
    }
    u32 flags = m_BindFlags;
    *m_OwnerDirty = true;
    if ((m_BindFlags & 7) == 0) {
        return;
    }
    const float32x4x4_t& bone = m_BoneMatrix._m;
    float32x4x4_t bind;
    if ((flags & 7) == 7) {
        bind = bone;
    } else {
        float32x4_t zero = vdupq_n_f32(0.0f);
        switch (flags & 7) {
        case 1:  // translation
            bind.val[0] = float32x4_t{1.0f, 0.0f, 0.0f, 0.0f};
            bind.val[1] = float32x4_t{0.0f, 1.0f, 0.0f, 0.0f};
            bind.val[2] = float32x4_t{0.0f, 0.0f, 1.0f, 0.0f};
            bind.val[3] = bone.val[3];
            break;
        case 2:  // rotation
            bind.val[0] = RowNormalize(bone.val[0]);
            bind.val[1] = RowNormalize(bone.val[1]);
            bind.val[2] = RowNormalize(bone.val[2]);
            bind.val[3] = zero;
            break;
        case 3:  // rotation and translation
            bind.val[0] = RowNormalize(bone.val[0]);
            bind.val[1] = RowNormalize(bone.val[1]);
            bind.val[2] = RowNormalize(bone.val[2]);
            bind.val[3] = bone.val[3];
            break;
        case 4:  // scale
            bind.val[0] = float32x4_t{RowLength(bone.val[0]), 0.0f, 0.0f, 0.0f};
            bind.val[1] = float32x4_t{0.0f, RowLength(bone.val[1]), 0.0f, 0.0f};
            bind.val[2] = float32x4_t{0.0f, 0.0f, RowLength(bone.val[2]), 0.0f};
            bind.val[3] = zero;
            break;
        case 5:  // scale and translation
            bind.val[0] = float32x4_t{RowLength(bone.val[0]), 0.0f, 0.0f, 0.0f};
            bind.val[1] = float32x4_t{0.0f, RowLength(bone.val[1]), 0.0f, 0.0f};
            bind.val[2] = float32x4_t{0.0f, 0.0f, RowLength(bone.val[2]), 0.0f};
            bind.val[3] = bone.val[3];
            break;
        default:  // 6: scale and rotation
            bind.val[0] = bone.val[0];
            bind.val[1] = bone.val[1];
            bind.val[2] = bone.val[2];
            bind.val[3] = zero;
            break;
        }
    }
    m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(m_Matrix->_m, bind);
}

SrtBind::~SrtBind() {}

void SrtBind::finalize() {}

}  // namespace eft
