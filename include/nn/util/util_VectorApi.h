#pragma once

// The NintendoSDK's public nn::util vector and matrix functions,
// NEON build. They are inline in the SDK and work through pointers to the vector types; each body
// here is the neon helper of util_Vector.h that rebuilds the same inlined code.

#include <arm_neon.h>

#include "nn/util/util_Vector.h"

namespace nn {
namespace util {

// The SDK's default matrix layouts are the row-major ones.
typedef MatrixRowMajor4x3fType Matrix4x3fType;
typedef MatrixRowMajor4x4fType Matrix4x4fType;

// (x, y, z), w cleared.
inline Vector3fType MakeVector3fType(float x, float y, float z) {
    Vector3fType v;
    v._v = neon::VectorSet(x, y, z);
    return v;
}

inline void VectorSet(Vector2fType* pOutValue, float x, float y) {
    float32x2_t v = {x, y};
    pOutValue->_v = v;
}
inline void VectorSet(Vector3fType* pOutValue, float x, float y, float z) {
    pOutValue->_v = neon::VectorSet(x, y, z);
}
inline void VectorSet(Vector4fType* pOutValue, float x, float y, float z, float w) {
    pOutValue->_v = neon::VectorSet(x, y, z, w);
}

inline void VectorZero(Vector3fType* pOutValue) { pOutValue->_v = neon::VectorZero(); }
inline void VectorZero(Vector4fType* pOutValue) { pOutValue->_v = neon::VectorZero(); }

inline float VectorGetX(const Vector2fType& vector) { return vget_lane_f32(vector._v, 0); }
inline float VectorGetY(const Vector2fType& vector) { return vget_lane_f32(vector._v, 1); }
inline void VectorSetX(Vector2fType* pOutValue, float value) { pOutValue->_v = vset_lane_f32(value, pOutValue->_v, 0); }
inline void VectorSetY(Vector2fType* pOutValue, float value) { pOutValue->_v = vset_lane_f32(value, pOutValue->_v, 1); }
inline float VectorGetX(const Vector3fType& vector) { return vgetq_lane_f32(vector._v, 0); }
inline float VectorGetY(const Vector3fType& vector) { return vgetq_lane_f32(vector._v, 1); }
inline float VectorGetZ(const Vector3fType& vector) { return vgetq_lane_f32(vector._v, 2); }
inline float VectorGetX(const Vector4fType& vector) { return vgetq_lane_f32(vector._v, 0); }
inline float VectorGetY(const Vector4fType& vector) { return vgetq_lane_f32(vector._v, 1); }
inline float VectorGetZ(const Vector4fType& vector) { return vgetq_lane_f32(vector._v, 2); }
inline float VectorGetW(const Vector4fType& vector) { return vgetq_lane_f32(vector._v, 3); }

// `vector` times `factor`.
inline void VectorMultiply(Vector3fType* pOutValue, const Vector3fType& vector, float factor) {
    pOutValue->_v = vmulq_n_f32(vector._v, factor);
}

inline float VectorLengthSquared(const Vector3fType& vector) { return neon::VectorLengthSquared(vector._v); }
inline float VectorLength(const Vector3fType& vector) { return neon::VectorLength(vector._v); }

// `vector` scaled to length 1 (a zero vector stays zero); returns its squared length.
inline float VectorNormalize(Vector3fType* pOutValue, const Vector3fType& vector) {
    float lengthSquared;
    pOutValue->_v = neon::VectorNormalize(&lengthSquared, vector._v);
    return lengthSquared;
}

// The point `vector` through `matrix`, and the direction (without the translation).
inline void VectorTransform(Vector3fType* pOutValue, const Vector3fType& vector, const MatrixRowMajor4x3fType& matrix) {
    pOutValue->_v = neon::VectorTransform(vector._v, matrix._m);
}
inline void VectorTransformNormal(Vector3fType* pOutValue, const Vector3fType& vector,
                                  const MatrixRowMajor4x3fType& matrix) {
    pOutValue->_v = neon::VectorTransformNormal(vector._v, matrix._m);
}

// The fourth row of a 4x3 matrix: its translation.
inline void MatrixGetAxisW(Vector3fType* pOutValue, const MatrixRowMajor4x3fType& matrix) {
    pOutValue->_v = matrix._m.val[3];
}

}  // namespace util
}  // namespace nn
