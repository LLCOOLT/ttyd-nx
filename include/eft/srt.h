#pragma once

// eft::Srt, the transform under every emitter, and eft::SrtBind, the order that binds it to a model bone.
// Class names come from the RTTI; member names are invented.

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

/** The step of an emitter's transform that follows a bone of a model or of a character. */
class SrtBind : public gfx::SrtOrderModelObjBind {
public:
    /** A step of `owner` that follows nothing yet. */
    explicit SrtBind(Srt* owner);
    ~SrtBind() override;
    void apply() override;
    /**
     * Reads the matrix of the bone once a frame and shows or hides the emitter with the model; false once the
     * model or character is gone.
     */
    bool update();
    virtual void finalize();

    /** Follows the bone `bone` of the model a character shows. */
    void bind(const wld::chr::ChrHandle& chr, const char* bone);

    /** The model or character is gone: the order follows nothing from now on. */
    bool lose() {
        m_IsUpdated = true;
        m_Model.m_Index = util::HANDLE_INDEX_NONE;
        m_Model.m_Type = util::HANDLE_TYPE_NONE;
        m_Model.m_Serial = 0;
        m_Model.m_Object = nullptr;
        m_BoneIndex = -1;
        return false;
    }

    /** Forgets the model and bone this order follows. */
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
static_assert(sizeof(SrtBind) == 0x170, "SrtBind layout");
static_assert(offsetof(SrtBind, m_Chr) == 0x70, "SrtBind layout");
static_assert(offsetof(SrtBind, m_KeepsMatrix) == 0x161, "SrtBind layout");

/**
 * Sets the x of a translation or scale step; the transform counts as changed only when the value is another.
 */
inline void SetOrderX(gfx::SrtOrderVec3* order, f32 x) {
    if (order->m_Vec[0] != x) {
        order->m_Vec[0] = x;
        *order->m_OwnerDirty = true;
    }
}

/**
 * Sets the y of a translation or scale step; the transform counts as changed only when the value is another.
 */
inline void SetOrderY(gfx::SrtOrderVec3* order, f32 y) {
    if (order->m_Vec[1] != y) {
        order->m_Vec[1] = y;
        *order->m_OwnerDirty = true;
    }
}

/**
 * Sets the z of a translation or scale step; the transform counts as changed only when the value is another.
 */
inline void SetOrderZ(gfx::SrtOrderVec3* order, f32 z) {
    if (order->m_Vec[2] != z) {
        float32x4_t v = order->m_Vec;
        v[2] = z;
        v[3] = 0.0f;
        order->m_Vec = v;
        *order->m_OwnerDirty = true;
    }
}

/** The transform of an emitter: a scale, a rotation, a translation, a matrix and a bone to follow. */
class Srt : public gfx::Srt {
public:
    // The orders are built in m_BindWork: the bind order first, then the matrix order, then the
    // scale, rotation and translation the constructor makes.
    static const size_t WORK_SIZE = 0x400;
    static const size_t BIND_OFFSET = 0;
    static const size_t MATRIX_OFFSET = BIND_OFFSET + sizeof(SrtBind);
    static const size_t ORDERS_OFFSET = MATRIX_OFFSET + sizeof(gfx::SrtOrderMtx43);

    /** A transform with a scale, a rotation and a translation order, made in m_BindWork. */
    Srt();
    ~Srt() override;
    /**
     * Sets the translation, rotation (degrees) and scale, through a matrix order made on first use; nothing
     * is made for the identity.
     */
    void setTransform(const nn::util::Vector3fType& translate,
                      const nn::util::Vector3fType& rotate, const nn::util::Vector3fType& scale);
    virtual void updateBind() {}
    /**
     * Makes the transform follow a bone of a character's model or of a model; `flags` tells which parts it
     * takes: bit 0 the translation, bit 1 the rotation, bit 2 the scale.
     */
    void bind(const wld::chr::ChrHandle& chr, const char* bone, u8 flags);
    void bind(const gfx::Handle<gfx::models::DefaultObj>& model, const char* bone, u8 flags);

    /** Builds the bind order in m_BindWork the first time the transform is bound. */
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
static_assert(sizeof(Srt) == 0xb0, "Srt layout");
static_assert(offsetof(Srt, m_BindWork) == 0x78, "Srt layout");
static_assert(offsetof(Srt, m_Matrix) == 0xa0, "Srt layout");

inline SrtBind::SrtBind(Srt* owner) : gfx::SrtOrderModelObjBind(owner), m_Srt(owner) {
    m_IsBound = false;
    m_IsUpdated = false;
    m_HasMatrix = false;
    m_KeepsMatrix = false;
    m_Model.reset();
    m_BoneIndex = -1;
}

}  // namespace eft
