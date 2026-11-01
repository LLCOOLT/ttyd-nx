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

// Stores the x, y and z of a vector: an 8-byte store of x and y, then z.
inline void VectorStore(Float3* pOutValue, const Vector3fType& vector) {
    vst1_f32(&pOutValue->x, vget_low_f32(vector._v));
    vst1q_lane_f32(&pOutValue->z, vector._v, 2);
}

}  // namespace util
}  // namespace nn
