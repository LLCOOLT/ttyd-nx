#pragma once

// gfx::Srt, a transform whose world matrix is rebuilt from a list of orders (set a translation,
// multiply by a matrix, follow a model bone, ...), and the orders. Class names come from the RTTI
// (the order classes local to Srt's factory functions included); member names are invented
// (NAME_PROVENANCE.md).

#include <arm_neon.h>

#include "gfx/handle.h"
#include "nn/util/util_Vector.h"
#include "nn/util/util_IntrusiveList.h"
#include "types.h"

namespace gfx {

class ModelObj;
class Srt;

// Keeps every transform dirty after a set world matrix (0x7102504ec8; a debug switch, the name is
// invented).
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) bool g_SrtAlwaysDirty;

// One step in rebuilding a transform's world matrix. An order either comes from the heap (and
// the owning Srt deletes it) or is built in a buffer of its creator's; m_PlacementSize holds its
// size then, and the Srt only destructs it.
class SrtOrder : public nn::util::IntrusiveListBaseNode<SrtOrder> {
public:
    explicit SrtOrder(Srt* owner);
    // An order that names itself before the owner is marked dirty.
    SrtOrder(Srt* owner, const char* name);
    virtual ~SrtOrder() {}
    // Applies the order to the owner's world matrix.
    virtual void apply() = 0;

    Srt* m_Owner;                              // 0x18
    nn::util::MatrixRowMajor4x3fType* m_Matrix;  // 0x20: the owner's world matrix
    bool* m_OwnerDirty;                        // 0x28: the owner's m_IsDirty
    const char* m_Name;                        // 0x30
    s32 m_PlacementSize;                       // 0x38: 0 for an order from the heap
    u8 pad_3c[4];
};
static_assert(offsetof(SrtOrder, m_Owner) == 0x18, "SrtOrder layout");
static_assert(offsetof(SrtOrder, m_PlacementSize) == 0x38, "SrtOrder layout");

// An order with one vector operand (a translation, a scale).
class SrtOrderVec3 : public SrtOrder {
public:
    SrtOrderVec3(Srt* owner, float32x4_t vec)
        : SrtOrder(owner), m_Vec(vec) {}
    // Leaves the vector to the order's own constructor, which sets it after its name.
    explicit SrtOrderVec3(Srt* owner) : SrtOrder(owner) {}

    // Set one component; the owner is marked dirty only when the value changes.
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
    // Sets the three components one by one (each compared with the vector read anew).
    // FAKE: always_inline: main inlines it into every caller (e.g. Balloon::updatePosition).
    __attribute__((always_inline)) void set(const nn::util::Vector3fType& value) {
        if (m_Vec[0] != value._v[0]) {
            m_Vec[0] = value._v[0];
            *m_OwnerDirty = true;
        }
        if (m_Vec[1] != value._v[1]) {
            m_Vec[1] = value._v[1];
            *m_OwnerDirty = true;
        }
        if (m_Vec[2] != value._v[2]) {
            float32x4_t v = m_Vec;
            v[2] = value._v[2];
            v[3] = 0.0f;
            m_Vec = v;
            *m_OwnerDirty = true;
        }
    }

    float32x4_t m_Vec;  // 0x40
};
static_assert(sizeof(SrtOrderVec3) == 0x50, "SrtOrderVec3 layout");
static_assert(offsetof(SrtOrderVec3, m_Vec) == 0x40, "SrtOrderVec3 layout");

// An order with a rotation (m_Vec, angles in degrees) and the axis order it is applied in.
class SrtOrderRotateVec3 : public SrtOrderVec3 {
public:
    SrtOrderRotateVec3(Srt* owner, s32 axisOrder) : SrtOrderVec3(owner), m_AxisOrder(axisOrder) {}

    s32 m_AxisOrder;  // 0x50
    u8 pad_54[0x60 - 0x54];
};
static_assert(sizeof(SrtOrderRotateVec3) == 0x60, "SrtOrderRotateVec3 layout");
static_assert(offsetof(SrtOrderRotateVec3, m_AxisOrder) == 0x50, "SrtOrderRotateVec3 layout");

// An order that uses the vector of another order.
class SrtOrderVec3Ref : public SrtOrder {
public:
    SrtOrderVec3Ref(Srt* owner, const SrtOrderVec3* ref)
        : SrtOrder(owner), m_Ref(ref) {}

    const SrtOrderVec3* m_Ref;  // 0x40 (0x48 bytes in all: wld::base::Srt allocates 0x48)
};
static_assert(sizeof(SrtOrderVec3Ref) == 0x48, "SrtOrderVec3Ref layout");
static_assert(offsetof(SrtOrderVec3Ref, m_Ref) == 0x40, "SrtOrderVec3Ref layout");

// An order with a matrix operand.
class SrtOrderMtx43 : public SrtOrder {
public:
    // The matrix is left to the order's own constructor, which sets it after its name.
    explicit SrtOrderMtx43(Srt* owner) : SrtOrder(owner) {}

    nn::util::MatrixRowMajor4x3fType m_Mtx;  // 0x40
};
static_assert(sizeof(SrtOrderMtx43) == 0x80, "SrtOrderMtx43 layout");
static_assert(offsetof(SrtOrderMtx43, m_Mtx) == 0x40, "SrtOrderMtx43 layout");

// An order that follows a bone of a model object. Only eft::SrtBind derives from it; its
// construction (0x710093158c) puts a wld::chr::ChrHandle at 0x70, so this class ends there.
class SrtOrderModelObjBind : public SrtOrder {
public:
    // Inlined where eft::Srt builds its bind order (0x710093158c, 0x7100931814).
    // The rest is set by the derived class's constructor.
    explicit SrtOrderModelObjBind(Srt* owner) : SrtOrder(owner) { m_BindFlags = 7; }
    ~SrtOrderModelObjBind() override;  // 0x710024eeb8

    Handle<ModelObj> m_Model;  // 0x40
    s32 m_BoneIndex;           // 0x60: -1 follows the model's root
    u8 pad_64[0x68 - 0x64];
    u8 m_BindFlags : 3;        // 0x68: set by eft::Srt's bind (0x710093158c)
    bool m_IsBound;            // 0x69
    bool m_IsUpdated;          // 0x6a
    bool m_FollowsChr;         // 0x6b: the model is the one a character shows (eft::SrtBind)
    u8 pad_6c[0x70 - 0x6c];
};
static_assert(offsetof(SrtOrderModelObjBind, m_Model) == 0x40, "SrtOrderModelObjBind layout");
static_assert(offsetof(SrtOrderModelObjBind, m_FollowsChr) == 0x6b, "SrtOrderModelObjBind layout");

typedef nn::util::IntrusiveList<SrtOrder, nn::util::IntrusiveListBaseNodeTraits<SrtOrder> >
    SrtOrderList;

// A transform: a world matrix rebuilt from its orders.
class Srt {
public:
    // Inlined into the derived classes' constructors (eft::EffectEmitter's, 0x710092eb68).
    // FAKE: out of line in src/gfx/srt.cpp (LTO inlines it): inline in the header, it gives
    // wld::base::Srt's unit an available_externally copy of the vtable, which then loses dso_local
    // and ~Srt reaches it through the GOT instead of directly.
    Srt();
    virtual ~Srt();  // 0x710024d1b8
    // Rebuilds the world matrix if an order changed; true when it did.
    virtual bool update();  // 0x710024d6bc

    // Factories: each order is appended to the list. With a buffer, the order is built in it.
    SrtOrderVec3* createSrtOrder_SetTranslateVec3();
    SrtOrderVec3* createSrtOrder_MulTranslateVec3(void* buffer);  // 0x710024d2f4
    SrtOrder* createSrtOrder_MulTranslateVec3Inverse(const SrtOrderVec3* translate);
    SrtOrderMtx43* createSrtOrder_SetMtx43();
    SrtOrderMtx43* createSrtOrder_MulMtx43(void* buffer);
    SrtOrderVec3* createSrtOrder_MulScaleVec3(void* buffer);  // 0x710024d3e0
    SrtOrderRotateVec3* createSrtOrder_MulRotateVec3(s32 axisOrder, void* buffer);  // 0x710024d4dc

    // Sets the world matrix directly; update() then keeps it (once, or for good with
    // m_KeepMatrix).
    void setWorldMatrix(const nn::util::MatrixRowMajor4x3fType& matrix);  // 0x710024d5d4

    // Destroys every order.
    void clearOrders() {
        while (!m_Orders.empty()) {
            SrtOrder& order = m_Orders.back();
            m_Orders.erase(order);
            if (order.m_PlacementSize == 0) {
                delete &order;
            } else {
                order.~SrtOrder();
            }
        }
    }

    // Billboard the transform towards `camera` (null for none), with billboard type `type`; the
    // matrix is rebuilt only when they change.
    void setBillboard(const void* camera) {
        if (m_Billboard != camera) {
            m_Billboard = camera;
            m_IsDirty = true;
        }
    }
    void setBillboardType(s32 type) {
        if (m_BillboardType != type) {
            m_BillboardType = type;
            m_IsDirty = true;
        }
    }

    bool isIdentity() const {
        float32x4_t r0 = vld1q_f32(reinterpret_cast<const float*>(&m_WorldMatrix._m.val[0]));
        float32x4_t r1 = vld1q_f32(reinterpret_cast<const float*>(&m_WorldMatrix._m.val[1]));
        float32x4_t r2 = vld1q_f32(reinterpret_cast<const float*>(&m_WorldMatrix._m.val[2]));
        float32x4_t r3 = vld1q_f32(reinterpret_cast<const float*>(&m_WorldMatrix._m.val[3]));
        // FAKE: the assumption (a 4x3 matrix keeps w at 0) sits between the row loads and the
        // lane tests, so the link's VectorCombine keeps row 0 as one q load (ldr q; mov s, v.s[i])
        // instead of three scalar loads, as main does in update() and setWorldMatrix().
        __builtin_assume(r0[3] == 0.0f);
        // Row 2's z is read before its y: main's inlined copies test them as one pair, z lane first.
        bool z2 = r2[2] == 1.0f;
        bool y2 = r2[1] == 0.0f;
        return r0[0] == 1.0f && r0[1] == 0.0f && r0[2] == 0.0f &&
               r1[0] == 0.0f && r1[1] == 1.0f && r1[2] == 0.0f &&
               r2[0] == 0.0f && y2 && z2 &&
               r3[0] == 0.0f && r3[1] == 0.0f && r3[2] == 0.0f;
    }

    SrtOrderList m_Orders;  // 0x08
    nn::util::MatrixRowMajor4x3fType m_WorldMatrix;  // 0x20
    bool m_IsDirty;      // 0x60
    bool m_IsMatrixSet;  // 0x61: setWorldMatrix was called
    bool m_KeepMatrix;   // 0x62
    bool m_IsIdentity;   // 0x63
    u8 pad_64[0x68 - 0x64];
    const void* m_Billboard;  // 0x68
    s32 m_BillboardType;      // 0x70
    u8 pad_74[0x78 - 0x74];
};
static_assert(sizeof(Srt) == 0x80, "Srt layout");
static_assert(offsetof(Srt, m_BillboardType) == 0x70, "Srt layout");

inline SrtOrder::SrtOrder(Srt* owner)
    : m_Owner(owner), m_Matrix(&owner->m_WorldMatrix), m_OwnerDirty(&owner->m_IsDirty),
      m_PlacementSize(0) {
    *m_OwnerDirty = true;
}

inline SrtOrder::SrtOrder(Srt* owner, const char* name)
    : m_Owner(owner), m_Matrix(&owner->m_WorldMatrix), m_OwnerDirty(&owner->m_IsDirty), m_Name(name),
      m_PlacementSize(0) {
    *m_OwnerDirty = true;
}

}  // namespace gfx
