// gfx::Srt and its orders. Each factory defines its order class locally (the RTTI names them
// `gfx::Srt::createSrtOrder_MulScaleVec3(void*)::SrtOrderMulScaleVec3`, ...).

#include "gfx/srt.h"

#include <new>

namespace gfx {

namespace {

// The matrix that translates by `v`.
inline nn::util::MatrixRowMajor4x3fType MakeTranslate(float32x4_t v) {
    nn::util::MatrixRowMajor4x3fType m = nn::util::MatrixRowMajor4x3f::ConstantIdentity;
    m._m.val[3] = v;
    return m;
}

// Builds an order of type T for `owner`, in `buffer` if there is one.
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

Srt::~Srt() { clearOrders(); }

SrtOrderVec3* Srt::createSrtOrder_SetTranslateVec3() {
    class SrtOrderSetTranslateVec3 : public SrtOrderVec3 {
    public:
        SrtOrderSetTranslateVec3(Srt* owner)
            : SrtOrderVec3(owner, vdupq_n_f32(0.0f)) { m_Name = "SetTranslateVec3"; }
        void apply() override { m_Matrix->_m.val[3] = m_Vec; }
    };
    return NewOrder<SrtOrderSetTranslateVec3>(nullptr, this);
}

SrtOrderVec3* Srt::createSrtOrder_MulTranslateVec3(void* buffer) {
    class SrtOrderMulTranslateVec3 : public SrtOrderVec3 {
    public:
        SrtOrderMulTranslateVec3(Srt* owner)
            : SrtOrderVec3(owner, vdupq_n_f32(0.0f)) { m_Name = "MulTranslateVec3"; }
        void apply() override {
            m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(m_Matrix->_m, MakeTranslate(m_Vec)._m);
        }
    };
    return NewOrder<SrtOrderMulTranslateVec3>(buffer, this);
}

SrtOrder* Srt::createSrtOrder_MulTranslateVec3Inverse(const SrtOrderVec3* translate) {
    class SrtOrderMulTranslateVec3Inverse : public SrtOrderVec3Ref {
    public:
        SrtOrderMulTranslateVec3Inverse(Srt* owner, const SrtOrderVec3* ref)
            : SrtOrderVec3Ref(owner, ref) { m_Name = "MulTranslateVec3Inverse"; }
        void apply() override {
            float32x4_t v = vdupq_n_f32(0.0f);
            v = vsetq_lane_f32(-m_Ref->m_Vec[0], v, 0);
            v = vsetq_lane_f32(-m_Ref->m_Vec[1], v, 1);
            v = vsetq_lane_f32(-m_Ref->m_Vec[2], v, 2);
            m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(m_Matrix->_m, MakeTranslate(v)._m);
        }
    };
    return NewOrder<SrtOrderMulTranslateVec3Inverse>(nullptr, this, translate);
}

SrtOrderMtx43* Srt::createSrtOrder_SetMtx43() {
    class SrtOrderSetMtx43 : public SrtOrderMtx43 {
    public:
        SrtOrderSetMtx43(Srt* owner) : SrtOrderMtx43(owner) { m_Name = "SetMtx43"; }
        void apply() override { *m_Matrix = m_Mtx; }
    };
    return NewOrder<SrtOrderSetMtx43>(nullptr, this);
}

SrtOrderMtx43* Srt::createSrtOrder_MulMtx43(void* buffer) {
    class SrtOrderMulMtx43 : public SrtOrderMtx43 {
    public:
        SrtOrderMulMtx43(Srt* owner) : SrtOrderMtx43(owner) { m_Name = "MulMtx43"; }
        void apply() override { m_Matrix->_m = nn::util::neon::MatrixMultiply4x3(m_Mtx._m, m_Matrix->_m); }
    };
    return NewOrder<SrtOrderMulMtx43>(buffer, this);
}

SrtOrderVec3* Srt::createSrtOrder_MulScaleVec3(void* buffer) {
    class SrtOrderMulScaleVec3 : public SrtOrderVec3 {
    public:
        SrtOrderMulScaleVec3(Srt* owner)
            : SrtOrderVec3(owner, float32x4_t{1.0f, 1.0f, 1.0f, 0.0f}) { m_Name = "MulScaleVec3"; }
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

void Srt::setWorldMatrix(const nn::util::MatrixRowMajor4x3fType& matrix) {
    m_IsDirty = true;
    m_IsMatrixSet = true;
    m_WorldMatrix = matrix;
    m_IsIdentity = isIdentity();
}

SrtOrderModelObjBind::~SrtOrderModelObjBind() {}

}  // namespace gfx
