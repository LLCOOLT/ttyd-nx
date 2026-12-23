// gfx::Srt and its orders. Each factory defines its order class locally (the RTTI names them
// `gfx::Srt::createSrtOrder_MulScaleVec3(void*)::SrtOrderMulScaleVec3`, ...).

#include "gfx/srt.h"

#include <cmath>
#include <new>

#include "gfx/cam/viewproj.h"
#include "nn/util/util_MathEst.h"
#include "fake.h"

namespace gfx {

namespace {

/** The matrix that translates by `v`. */
inline nn::util::MatrixRowMajor4x3fType MakeTranslate(float32x4_t v) {
    nn::util::MatrixRowMajor4x3fType m = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    m._m.val[3] = v;
    return m;
}

/**
 * The matrix that rotates by `degree` about the X, Y or Z axis (the sine and cosine of the SDK's estimate),
 * applied after `matrix`; nothing for 0.
 */
template <s32 Axis>
inline void MulRotate(SrtOrder* order, f32 degree) {
    if (degree != 0.0f) {
        // FAKE: barrier stops clang from hoisting order->m_Matrix above if (degree != 0.0f).
        FAKE_BARRIER();
        f32 s;
        f32 c;
        nn::util::SinCosEst(&s, &c, degree * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180));
        float32x4x4_t r;
        if (Axis == 0) {
            float32x2_t zc = {0.0f, c};
            float32x2_t zns = {0.0f, -s};
            float32x2_t s0 = {s, 0.0f};
            float32x2_t c0 = {c, 0.0f};
            r.val[0] = nn::util::neon::VectorSet(1.0f, 0.0f, 0.0f);
            r.val[2] = vcombine_f32(zns, c0);
            r.val[1] = vcombine_f32(zc, s0);
        } else if (Axis == 1) {
            float32x2_t c0 = {c, 0.0f};
            float32x2_t s0 = {s, 0.0f};
            float32x2_t ns0 = {-s, 0.0f};
            r.val[2] = vcombine_f32(s0, c0);
            r.val[1] = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
            r.val[0] = vcombine_f32(c0, ns0);
        } else {
            r.val[0] = nn::util::neon::VectorSet(c, s, 0.0f);
            r.val[1] = nn::util::neon::VectorSet(-s, c, 0.0f);
            r.val[2] = nn::util::neon::VectorSet(0.0f, 0.0f, 1.0f);
        }
        r.val[3] = vdupq_n_f32(0.0f);
        order->m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(order->m_Matrix->_m, r);
    }
}

/** Builds an order of type T for `owner`, in `buffer` if there is one. */
template <class T, class... Args>
T* NewOrder(void* buffer, Srt* owner, Args... args) {
    T* order;
    if (buffer != nullptr) {
        order = new (buffer) T(owner, args...);
        order->m_PlacementSize = sizeof(T);
    } else {
        order = new T(owner, args...);
    }
    owner->m_Orders.push_back(*order);
    return order;
}

}  // namespace

/** m_KeepMatrix cleared after m_IsDirty is set. */
Srt::Srt() {
    m_IsDirty = true;
    m_KeepMatrix = false;
    m_IsMatrixSet = false;
    m_Billboard = nullptr;
    m_BillboardType = 0;
    m_WorldMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    m_IsIdentity = true;
}

Srt::~Srt() { clearOrders(); }

/** Factories: each order is appended to the list. With a buffer, the order is built in it. */
SrtOrderVec3* Srt::createSrtOrder_SetTranslateVec3() {
    class SrtOrderSetTranslateVec3 : public SrtOrderVec3 {
    public:
        SrtOrderSetTranslateVec3(Srt* owner)
            : SrtOrderVec3(owner) {
            m_Name = "SetTranslateVec3";
            m_Vec = vdupq_n_f32(0.0f);
        }
        void apply() override { m_Matrix->_m.val[3] = m_Vec; }
    };
    return NewOrder<SrtOrderSetTranslateVec3>(nullptr, this);
}

/** Adds a step to the transform that moves it by a vector. */
SrtOrderVec3* Srt::createSrtOrder_MulTranslateVec3(void* buffer) {
    class SrtOrderMulTranslateVec3 : public SrtOrderVec3 {
    public:
        SrtOrderMulTranslateVec3(Srt* owner)
            : SrtOrderVec3(owner) {
            m_Name = "MulTranslateVec3";
            m_Vec = vdupq_n_f32(0.0f);
        }
        void apply() override {
            m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(m_Matrix->_m, MakeTranslate(m_Vec)._m);
        }
    };
    return NewOrder<SrtOrderMulTranslateVec3>(buffer, this);
}

/** Adds a step that undoes the move of the step `translate`, for turning about a point. */
SrtOrder* Srt::createSrtOrder_MulTranslateVec3Inverse(const SrtOrderVec3* translate) {
    class SrtOrderMulTranslateVec3Inverse : public SrtOrderVec3Ref {
    public:
        SrtOrderMulTranslateVec3Inverse(Srt* owner, const SrtOrderVec3* ref)
            : SrtOrderVec3Ref(owner, ref) { m_Name = "MulTranslateVec3Inverse"; }
        void apply() override {
            nn::util::MatrixRowMajor4x3fType m = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
            float32x4_t v = vdupq_n_f32(0.0f);
            v = vsetq_lane_f32(-m_Ref->m_Vec[0], v, 0);
            v = vsetq_lane_f32(-m_Ref->m_Vec[1], v, 1);
            v = vsetq_lane_f32(-m_Ref->m_Vec[2], v, 2);
            m._m.val[3] = v;
            m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(m_Matrix->_m, m._m);
        }
    };
    return NewOrder<SrtOrderMulTranslateVec3Inverse>(nullptr, this, translate);
}

/** Adds a step that replaces the transform by a matrix. */
SrtOrderMtx43* Srt::createSrtOrder_SetMtx43() {
    class SrtOrderSetMtx43 : public SrtOrderMtx43 {
    public:
        SrtOrderSetMtx43(Srt* owner) : SrtOrderMtx43(owner) {
            m_Name = "SetMtx43";
            m_Mtx = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
        }
        void apply() override { *m_Matrix = m_Mtx; }
    };
    return NewOrder<SrtOrderSetMtx43>(nullptr, this);
}

/** Adds a step that multiplies the transform by a matrix. */
SrtOrderMtx43* Srt::createSrtOrder_MulMtx43(void* buffer) {
    class SrtOrderMulMtx43 : public SrtOrderMtx43 {
    public:
        SrtOrderMulMtx43(Srt* owner) : SrtOrderMtx43(owner) {
            m_Name = "MulMtx43";
            m_Mtx = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
        }
        void apply() override { m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(m_Mtx._m, m_Matrix->_m); }
    };
    return NewOrder<SrtOrderMulMtx43>(buffer, this);
}

/** Adds a step that scales the transform by a vector. */
SrtOrderVec3* Srt::createSrtOrder_MulScaleVec3(void* buffer) {
    class SrtOrderMulScaleVec3 : public SrtOrderVec3 {
    public:
        SrtOrderMulScaleVec3(Srt* owner)
            : SrtOrderVec3(owner) {
            m_Name = "MulScaleVec3";
            m_Vec = float32x4_t{1.0f, 1.0f, 1.0f, 0.0f};
        }
        void apply() override {
            if (m_Vec[0] == 1.0f && m_Vec[1] == 1.0f && m_Vec[2] == 1.0f) {
                return;
            }
            const uint32x4_t maskX = {0xffffffff, 0, 0, 0};
            const uint32x4_t maskY = {0, 0xffffffff, 0, 0};
            const uint32x4_t maskZ = {0, 0, 0xffffffff, 0};
            float32x4x4_t scale;
            scale.val[0] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(m_Vec), maskX));
            scale.val[1] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(m_Vec), maskY));
            scale.val[2] = vreinterpretq_f32_u32(vandq_u32(vreinterpretq_u32_f32(m_Vec), maskZ));
            scale.val[3] = nn::util::MatrixRowMajor4x3f::ConstantIdentity._m.val[3];
            m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(scale, m_Matrix->_m);
        }
    };
    return NewOrder<SrtOrderMulScaleVec3>(buffer, this);
}

/**
 * Adds a step that turns the transform by angles in degrees. `axisOrder` says in which order the axes are
 * turned about.
 */
SrtOrderRotateVec3* Srt::createSrtOrder_MulRotateVec3(s32 axisOrder, void* buffer) {
    class SrtOrderMulRotateVec3 : public SrtOrderRotateVec3 {
    public:
        SrtOrderMulRotateVec3(Srt* owner, s32 axisOrder)
            : SrtOrderRotateVec3(owner, axisOrder) {
            m_Name = "MulRotateVec3";
            m_Vec = vdupq_n_f32(0.0f);
        }
        // The rotation in degrees about each axis, in the order m_AxisOrder picks.
        void apply() override {
            float32x4_t vec;
            switch (m_AxisOrder) {
            case 0:
                MulRotate<0>(this, m_Vec[0]);
                vec = m_Vec;
                if (vec[1] != 0.0f) {
                    MulRotate<1>(this, vec[1]);
                    // FAKE: keep case 0's MatrixMultiply4x3 epilogue separate from case 2's before rotate_z.
                    FAKE_CLOBBER();
                    vec = m_Vec;
                }
                goto rotate_z;
            case 1:
                MulRotate<2>(this, m_Vec[2]);
                MulRotate<1>(this, m_Vec[1]);
                MulRotate<0>(this, m_Vec[0]);
                break;
            case 2:
                MulRotate<1>(this, m_Vec[1]);
                vec = m_Vec;
                if (vec[0] != 0.0f) {
                    MulRotate<0>(this, vec[0]);
                    vec = m_Vec;
                }
            rotate_z:
                MulRotate<2>(this, vec[2]);
                break;
            case 3:
                MulRotate<2>(this, m_Vec[2]);
                MulRotate<0>(this, m_Vec[0]);
                MulRotate<1>(this, m_Vec[1]);
                break;
            default:
                break;
            }
        }
    };
    return NewOrder<SrtOrderMulRotateVec3>(buffer, this, axisOrder);
}

/** The rotation about Y that turns a billboard towards the camera's view direction on the XZ plane. */
static inline float32x4x4_t BillboardY(const cam::Viewproj* camera) {
    f32 vx = camera->m_ViewMtx._m.val[0][0];
    f32 vz = camera->m_ViewMtx._m.val[2][0];
    f32 length = std::sqrt(vx * vx + vz * vz);
    if (length != 0.0f) {
        length = 1.0f / length;
    }
    f32 c = vx * length;
    f32 s = -vz * length;
    float32x4x4_t r;
    r.val[0] = nn::util::neon::VectorSet(c, 0.0f, -s);
    r.val[1] = nn::util::neon::VectorSet(0.0f, 1.0f, 0.0f);
    r.val[2] = nn::util::neon::VectorSet(s, 0.0f, c);
    r.val[3] = vdupq_n_f32(0.0f);
    return r;
}

/** (x, y, z, 0) from a row's first three lanes. */
static inline float32x4_t LoadVector3(float32x4_t v) {
    f32 z = v[2];
    u32 bits;
    __builtin_memcpy(&bits, &z, 4);
    return vcombine_f32(vget_low_f32(v), vcreate_f32(bits));
}

/** The rows of `m` read as 3-vectors (w 0); its first three rows turned by those of `rotate`. */
static inline void RotateRows(float32x4x4_t* out, float32x4x4_t m, f32 z, float32x4x4_t rotate) {
    float32x4x4_t rows;
    for (int i = 0; i < 3; i++) {
        rows.val[i] = LoadVector3(m.val[i]);
    }
    float32x4_t axis0 = LoadVector3(rotate.val[0]);
    float32x4_t axis1 = LoadVector3(rotate.val[1]);
    float32x4_t axis2 = LoadVector3(rotate.val[2]);
    out->val[0] = nn::util::neon::VectorTransformNormal(axis0, rows);
    out->val[1] = nn::util::neon::VectorTransformNormal(axis1, rows);
    out->val[2] = nn::util::neon::VectorTransformNormal(axis2, rows);
    float32x2_t z0 = vset_lane_f32(z, vdup_n_f32(0.0f), 0);
    out->val[3] = vcombine_f32(vget_low_f32(m.val[3]), z0);
}

/** Rebuilds the world matrix if an order changed; true when it did. */
bool Srt::update() {
    if (!m_IsDirty) {
        return false;
    }
    m_IsDirty = false;
    if (m_IsMatrixSet) {
        if (!m_KeepMatrix) {
            m_IsMatrixSet = false;
        }
        m_IsDirty = g_SrtAlwaysDirty;
        return true;
    }
    m_WorldMatrix = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    for (SrtOrder& order : m_Orders) {
        order.apply();
    }
    if (m_Billboard != nullptr && m_BillboardType != 0) {
        bool billboarded = false;
        const cam::Viewproj* camera = static_cast<const cam::Viewproj*>(m_Billboard);
        if (m_BillboardType == 1) {
            // Turn about Y only, towards the camera's view direction on the XZ plane.
            RotateRows(&m_WorldMatrix._m, m_WorldMatrix._m, m_WorldMatrix._m.val[3][2], BillboardY(camera));
            billboarded = true;
        } else if (m_BillboardType == 2) {
            // Face the camera: the rotation of its inverse view before the orders' (the
            // translation is kept).
            RotateRows(&m_WorldMatrix._m, m_WorldMatrix._m, m_WorldMatrix._m.val[3][2], camera->m_InvViewMtx._m);
            billboarded = true;
        }
        // A billboard follows the camera: the matrix is rebuilt every frame.
        m_IsDirty |= billboarded;
    }
    m_IsIdentity = isIdentity();
    return true;
}

/** Sets the world matrix directly; update() then keeps it (once, or for good with m_KeepMatrix). */
void Srt::setWorldMatrix(const nn::util::MatrixRowMajor4x3fType& matrix) {
    m_IsDirty = true;
    m_IsMatrixSet = true;
    // FAKE: the matrix copied as 8-byte words, two loads then two stores per group (high halves of rows 2/3,
    // of rows 0/1, then the low halves of rows 0/1 and 2/3). A struct copy or memcpy is paired into ldp/stp;
    // the original has these unpaired ldr x/str x in this order.
    const u64* src = reinterpret_cast<const u64*>(&matrix);
    u64* dst = reinterpret_cast<u64*>(&m_WorldMatrix);
    u64 first;
    u64 second;
    first = src[7]; second = src[5]; dst[5] = second; dst[7] = first;
    first = src[3]; second = src[1]; dst[1] = second; dst[3] = first;
    first = src[0]; second = src[2]; dst[0] = first; dst[2] = second;
    first = src[4]; second = src[6]; dst[6] = second; dst[4] = first;
    m_IsIdentity = isIdentity();
}

SrtOrderModelObjBind::~SrtOrderModelObjBind() {}

}  // namespace gfx
