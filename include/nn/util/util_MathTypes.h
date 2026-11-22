#pragma once

// Packed float vectors of the SDK (nn::util::Float2, Float3) and their stores from the NEON
// vector types. Only what game code uses is here.

#include <arm_neon.h>

#include "nn/util/util_Vector.h"

namespace nn {
namespace util {

struct Float2 {
    float x;
    float y;
};

struct Float3 {
    float x;
    float y;
    float z;
};

struct Float4 {
    float x;
    float y;
    float z;
    float w;
};

// Loads x, y and z lane by lane into a zeroed vector.
inline void VectorLoad(Vector3fType* pOutValue, const Float3& value) {
    float32x4_t v = vdupq_n_f32(0.0f);
    v = vld1q_lane_f32(&value.x, v, 0);
    v = vld1q_lane_f32(&value.y, v, 1);
    v = vld1q_lane_f32(&value.z, v, 2);
    pOutValue->_v = v;
}

inline void VectorLoad(Vector4fType* pOutValue, const Float4& value) {
    float32x4_t v = vdupq_n_f32(0.0f);
    v = vld1q_lane_f32(&value.x, v, 0);
    v = vld1q_lane_f32(&value.y, v, 1);
    v = vld1q_lane_f32(&value.z, v, 2);
    v = vld1q_lane_f32(&value.w, v, 3);
    pOutValue->_v = v;
}

inline void VectorStore(Float4* pOutValue, const Vector4fType& vector) { vst1q_f32(&pOutValue->x, vector._v); }

// Stores the x, y and z of a vector: an 8-byte store of x and y, then z.
inline void VectorStore(Float3* pOutValue, const Vector3fType& vector) {
    vst1_f32(&pOutValue->x, vget_low_f32(vector._v));
    vst1q_lane_f32(&pOutValue->z, vector._v, 2);
}

}  // namespace util
}  // namespace nn
