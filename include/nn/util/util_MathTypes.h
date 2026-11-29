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

// A 4x3 matrix stored as three columns of four floats.
struct FloatColumnMajor4x3 {
    float m[3][4];
};

// Stores the transpose of a row-major 4x3 matrix: each column of the source becomes one row of
// four floats.
inline void MatrixStore(FloatColumnMajor4x3* pOutValue, const MatrixRowMajor4x3fType& source) {
    float32x4x2_t xz = vzipq_f32(source._m.val[0], source._m.val[2]);
    float32x4x2_t yw = vzipq_f32(source._m.val[1], source._m.val[3]);
    float32x2x2_t column0 = {{vget_low_f32(xz.val[0]), vget_low_f32(yw.val[0])}};
    float32x2x2_t column1 = {{vget_high_f32(xz.val[0]), vget_high_f32(yw.val[0])}};
    float32x2x2_t column2 = {{vget_low_f32(xz.val[1]), vget_low_f32(yw.val[1])}};
    vst2_f32(pOutValue->m[0], column0);
    vst2_f32(pOutValue->m[1], column1);
    vst2_f32(pOutValue->m[2], column2);
}

// A 4x4 matrix stored as four rows of four floats.
struct FloatRowMajor4x4 {
    float m[4][4];
};

inline void MatrixStore(FloatRowMajor4x4* pOutValue, const MatrixRowMajor4x4fType& source) {
    vst1q_f32(pOutValue->m[0], source._m.val[0]);
    vst1q_f32(pOutValue->m[1], source._m.val[1]);
    vst1q_f32(pOutValue->m[2], source._m.val[2]);
    vst1q_f32(pOutValue->m[3], source._m.val[3]);
}

// A 4x4 matrix stored as four columns of four floats.
struct FloatColumnMajor4x4 {
    float m[4][4];
};

// Stores the transpose of a row-major 4x4 matrix (one `st4`).
inline void MatrixStore(FloatColumnMajor4x4* pOutValue, const MatrixRowMajor4x4fType& source) {
    vst4q_f32(pOutValue->m[0], source._m);
}

// The identity: rows x, y and z, and a zero translation.
inline void MatrixIdentity(MatrixRowMajor4x3fType* pOutValue) {
    const float32x4_t x = {1.0f, 0.0f, 0.0f, 0.0f};
    const float32x4_t y = {0.0f, 1.0f, 0.0f, 0.0f};
    const float32x4_t z = {0.0f, 0.0f, 1.0f, 0.0f};
    pOutValue->_m.val[0] = x;
    pOutValue->_m.val[1] = y;
    pOutValue->_m.val[2] = z;
    pOutValue->_m.val[3] = vdupq_n_f32(0.0f);
}

inline void MatrixIdentity(MatrixRowMajor4x4fType* pOutValue) {
    const float32x4_t x = {1.0f, 0.0f, 0.0f, 0.0f};
    const float32x4_t y = {0.0f, 1.0f, 0.0f, 0.0f};
    const float32x4_t z = {0.0f, 0.0f, 1.0f, 0.0f};
    const float32x4_t w = {0.0f, 0.0f, 0.0f, 1.0f};
    pOutValue->_m.val[0] = x;
    pOutValue->_m.val[1] = y;
    pOutValue->_m.val[2] = z;
    pOutValue->_m.val[3] = w;
}

}  // namespace util
}  // namespace nn
