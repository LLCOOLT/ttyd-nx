#pragma once

// eft::Srt, the transform under every emitter, and eft::SrtBind, the order that binds it to a
// model bone. Class names come from the RTTI; member names are invented (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include <new>

#include "gfx/lct/locator.h"
#include "gfx/model_obj.h"
#include "gfx/models/default_obj.h"
#include "gfx/srt.h"
#include "types.h"
#include "wld/chr/handle.h"

namespace eft {

class Srt;

class SrtBind : public gfx::SrtOrderModelObjBind {
public:
    // Inlined into eft::Srt's bind functions.
    explicit SrtBind(Srt* owner);
    ~SrtBind() override;  // 0x710093261c
    void apply() override;  // 0x7100931da8
    // Follows the bound model or character; false once it is gone (0x7100931a14).
    bool update();
    virtual void finalize();  // 0x7100932618

    // Follows the bone `bone` of the model a character shows (0x7100931690).
    void bind(const wld::chr::ChrHandle& chr, const char* bone);

    // The model or character is gone: the order follows nothing from now on.
    bool lose() {
        m_IsUpdated = true;
        m_Model.m_Index = util::HANDLE_INDEX_NONE;
        m_Model.m_Type = util::HANDLE_TYPE_NONE;
        m_Model.m_Serial = 0;
        m_Model.m_Object = nullptr;
        m_BoneIndex = -1;
        return false;
    }

    // Forgets the model and bone this order follows.
    void unbind() {
        m_IsBound = m_IsUpdated = false;
        m_Model = gfx::Handle<gfx::ModelObj>();
        m_BoneIndex = -1;
        m_HasMatrix = false;
        m_KeepsMatrix = false;
    }

    wld::chr::ChrHandle m_Chr;  // 0x70: the character whose model is followed
    char m_BoneName[0x80];  // 0x90: the bone followed on a character's model
    Srt* m_Srt;  // 0x110: the emitter this order belongs to
    u8 pad_118[0x120 - 0x118];
    // The world matrix of the bone (of the model, without a bone), as of the last update.
    nn::util::MatrixRowMajor4x3fType m_BoneMatrix;  // 0x120
    bool m_HasMatrix;  // 0x160
    // The matrix is read once and kept (EffectData::m_KeepsBindMatrix).
    bool m_KeepsMatrix;  // 0x161
    u8 pad_162[0x170 - 0x162];
};

// Set one component of an order's vector (a translation, a scale); the owner is marked dirty only
// when the value changes.
inline void SetOrderX(gfx::SrtOrderVec3* order, f32 x) {
    if (order->m_Vec[0] != x) {
        order->m_Vec[0] = x;
        *order->m_OwnerDirty = true;
    }
}

inline void SetOrderY(gfx::SrtOrderVec3* order, f32 y) {
    if (order->m_Vec[1] != y) {
        order->m_Vec[1] = y;
        *order->m_OwnerDirty = true;
    }
}

inline void SetOrderZ(gfx::SrtOrderVec3* order, f32 z) {
    if (order->m_Vec[2] != z) {
        float32x4_t v = order->m_Vec;
        v[2] = z;
        v[3] = 0.0f;
        order->m_Vec = v;
        *order->m_OwnerDirty = true;
    }
}

class Srt : public gfx::Srt {
public:
    // The orders are built in m_BindWork: the bind order first, then the matrix order, then the
    // scale, rotation and translation the constructor makes.
    static const size_t WORK_SIZE = 0x400;
    static const size_t BIND_OFFSET = 0;
    static const size_t MATRIX_OFFSET = BIND_OFFSET + sizeof(SrtBind);
    static const size_t ORDERS_OFFSET = MATRIX_OFFSET + sizeof(gfx::SrtOrderMtx43);

    // Inlined into the emitter constructors (0x710092eb68, 0x710092f698).
    Srt() : m_Bind(nullptr), m_Translate(nullptr), m_Scale(nullptr), m_Rotate(nullptr),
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
    ~Srt() override;  // 0x7100931304
    // Sets the translation, rotation (degrees) and scale, through a matrix order made on first
    // use; nothing is made for the identity (0x7100930b34).
    void setTransform(const nn::util::Vector3fType& translate,
                      const nn::util::Vector3fType& rotate, const nn::util::Vector3fType& scale);
    virtual void updateBind() {}  // 0x7100931588
    // Makes the transform follow a bone of a character's model (0x710093158c) or of a model
    // (0x7100931814); `flags` are the bind order's.
    void bind(const wld::chr::ChrHandle& chr, const char* bone, u8 flags);
    void bind(const gfx::Handle<gfx::models::DefaultObj>& model, const char* bone, u8 flags);

    // Builds the bind order in m_BindWork the first time the transform is bound.
    void createBind() {
        if (m_Bind == nullptr) {
            m_Bind = new (m_BindWork) SrtBind(this);
            m_Bind->m_Name = "追従";
            m_Bind->m_PlacementSize = sizeof(SrtBind);
            m_Orders.push_back(*m_Bind);
        }
    }

    void* m_BindWork;  // 0x78: memory the orders are built in
    SrtBind* m_Bind;   // 0x80
    gfx::SrtOrderVec3* m_Translate;  // 0x88: 座標（１）
    gfx::SrtOrderVec3* m_Scale;      // 0x90: スケール（１）
    gfx::SrtOrderRotateVec3* m_Rotate;  // 0x98: 回転（１）
    gfx::SrtOrderMtx43* m_Matrix;    // 0xa0: MulMtx43, made when the transform first needs it
};

inline SrtBind::SrtBind(Srt* owner) : gfx::SrtOrderModelObjBind(owner), m_Srt(owner) {
    m_IsBound = false;
    m_IsUpdated = false;
    m_HasMatrix = false;
    m_KeepsMatrix = false;
    m_Model.reset();
    m_BoneIndex = -1;
}

}  // namespace eft
