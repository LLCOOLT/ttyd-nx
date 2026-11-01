#pragma once

// eft::Srt, the transform under every emitter, and eft::SrtBind, the order that binds it to a
// model bone. Class names come from the RTTI; member names are invented (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include "gfx/model_obj.h"
#include "gfx/srt.h"
#include "types.h"
#include "wld/chr/handle.h"

namespace eft {

class SrtBind : public gfx::SrtOrderModelObjBind {
public:
    ~SrtBind() override;  // 0x710093261c
    void apply() override;  // 0x7100931da8
    virtual void finalize();  // 0x7100932618

    // Forgets the model and bone this order follows.
    void unbind() {
        m_IsBound = m_IsUpdated = false;
        m_Model = gfx::Handle<gfx::ModelObj>();
        m_BoneIndex = -1;
        m_BindCount = 0;
    }

    wld::chr::ChrHandle m_Chr;  // 0x70: the character whose model is followed
    u8 pad_90[0x150 - 0x90];
    f32 m_BonePosition[3];  // 0x150: the bone's world position
    u8 pad_15c[0x160 - 0x15c];
    u16 m_BindCount;  // 0x160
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
    ~Srt() override;  // 0x7100931304
    virtual void updateBind() {}  // 0x7100931588

    void* m_BindWork;  // 0x78: memory the bind order is built in
    SrtBind* m_Bind;   // 0x80
    gfx::SrtOrderVec3* m_Translate;  // 0x88
    u8 pad_90[0xa8 - 0x90];
};

}  // namespace eft
