#pragma once

// Stand-ins for the parts of the graphics library (namespace gfx) that the effect code builds
// on. The graphics area has no headers yet; replace each declaration here with the graphics
// area's own once it exists. Class names come from the RTTI; member names are invented
// (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include <vector>

#include "nn/g3d/g3d_AnimObj.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace gfx {

class Srt;

// One step in rebuilding a transform's world matrix (set a translation, multiply by a matrix,
// follow a model bone, ...). The owning Srt destroys its orders; an order with m_IsStatic set
// lives inside another object and is only destructed, not freed.
class SrtOrder : public nn::util::IntrusiveListBaseNode<SrtOrder> {
public:
    virtual ~SrtOrder() {}
    virtual void apply() = 0;

    Srt* m_Owner;          // 0x18
    float32x4_t* m_Matrix;  // 0x20: the owner's world matrix
    bool* m_OwnerDirty;    // 0x28: the owner's m_IsDirty
    const char* m_Name;    // 0x30
    s32 m_IsStatic;        // 0x38
    u8 pad_3c[4];
};

// An order with one vector operand (a translation, a scale).
class SrtOrderVec3 : public SrtOrder {
public:
    void setX(f32 x) {
        if (m_Vec[0] != x) {
            m_Vec[0] = x;
            *m_OwnerDirty = true;
        }
    }
    void setY(f32 y) {
        if (m_Vec[1] != y) {
            m_Vec[1] = y;
            *m_OwnerDirty = true;
        }
    }
    void setZ(f32 z) {
        if (m_Vec[2] != z) {
            float32x4_t v = m_Vec;
            v[2] = z;
            v[3] = 0.0f;
            m_Vec = v;
            *m_OwnerDirty = true;
        }
    }

    float32x4_t m_Vec;  // 0x40
};

typedef nn::util::IntrusiveList<SrtOrder, nn::util::IntrusiveListBaseNodeTraits<SrtOrder> >
    SrtOrderList;

// A transform: a world matrix rebuilt from its parent and its orders.
class Srt {
public:
    virtual ~Srt() { clearOrders(); }
    virtual bool update();  // 0x710024d6bc

    void clearOrders() {
        while (!m_Orders.empty()) {
            SrtOrder& order = m_Orders.back();
            m_Orders.erase(order);
            if (order.m_IsStatic == 0) {
                delete &order;
            } else {
                order.~SrtOrder();
            }
        }
    }

    SrtOrderList m_Orders;         // 0x08
    u8 pad_18[0x20 - 0x18];
    float32x4_t m_WorldMatrix[4];  // 0x20: row-major 4x3, the last row is the translation
    bool m_IsDirty;                // 0x60
    u8 pad_61[0x78 - 0x61];
};

// An order that follows a bone of a model object.
class SrtOrderModelObjBind : public SrtOrder {
public:
    // FAKE: the empty statement keeps the vtable store that the out-of-line destructor of the
    // graphics library (0x710024eeb8) has, once inlined.
    ~SrtOrderModelObjBind() override { ; }

    // Forgets the model and bone this order follows.
    void unbind() {
        m_IsBound = false;
        m_IsUpdated = false;
        m_Bone = nullptr;
        m_BoneIndex = -1;
        m_BindCount = 0;
        m_Model = ModelHandle();
    }

    // A reference to a model object by slot of the graphics handle table.
    class ModelHandle {
    public:
        ModelHandle() : m_Ptr(nullptr), m_Index(0x4000), m_Type(5) {}
        virtual ~ModelHandle() {}

        void* m_Ptr;
        u32 m_Index;
        u32 m_Type;
    };

    ModelHandle m_Model;  // 0x40
    void* m_Bone;       // 0x58
    s32 m_BoneIndex;    // 0x60: -1 follows the model's root
    u8 pad_64[0x69 - 0x64];
    bool m_IsBound;     // 0x69
    bool m_IsUpdated;   // 0x6a
    u8 pad_6b[0x150 - 0x6b];
    f32 m_BonePosition[3];  // 0x150: the bone's world position
    u8 pad_15c[0x160 - 0x15c];
    u16 m_BindCount;    // 0x160
};

// The frame controller of one model animation; m_PlayPolicy is a g3d play policy function.
struct AnimFrameCtrl {
    u8 pad_00[0x10];
    f32 (*m_PlayPolicy)(f32 frame, f32 start, f32 end, void* userData);  // 0x10
};

// One animation bound to a model.
struct ModelAnim {
    u8 pad_000[0x2f0];
    AnimFrameCtrl* m_FrameCtrl;  // 0x2f0
    u8 pad_2f8[0x300 - 0x2f8];
    bool m_IsPaused;  // 0x300
};

// The animations of a model object.
struct ModelAnimSet {
    u8 pad_00[0x18];
    std::vector<ModelAnim*> m_Anims;  // 0x18
};

namespace models {

// The model object an eft::ModelEmitter shows (RTTI gfx::models::EffectModelObj). Only the first
// virtual slots are declared.
class EffectModelObj {
public:
    virtual ~EffectModelObj();
    virtual void onHandleRelease();  // slot 2, gfx::HandlePtr's
    virtual void destroy();          // slot 3, gfx::ModelObj's (0x7100264778)

    u8 pad_008[0x7a0 - 0x8];
    ModelAnimSet* m_AnimSet;  // 0x7a0
    u8 pad_7a8[0x938 - 0x7a8];
    void* m_Emitter;  // 0x938: the eft::ModelEmitter showing it
};

}  // namespace models

}  // namespace gfx
