#pragma once

// The perspective projection of the NintendoSDK's nn::util matrix math, NEON build. The SDK's
// version is inline and forced (NN_FORCEINLINE): the game inlines it in every caller, including
// math::Mtx44::PerspectiveFieldOfViewRightHanded and VirtualScene::calc. The name is ours (see
// NAME_PROVENANCE.md).

#include <arm_neon.h>
#include "nn/util/util_MathEst.h"

namespace nn {
namespace util {
namespace neon {

// A right-handed perspective projection (row vectors, z in [-1, 0] of w) in `*pOut`.
// FAKE: always_inline (docs/FAKES.md): stands for the SDK's NN_FORCEINLINE; a plain `inline` is
// over the inliner's threshold and stays a call in VirtualScene::calc.
__attribute__((always_inline)) inline void MatrixPerspectiveFieldOfViewRightHanded(float32x4x4_t* pOut, float fovy,
                                                                                  float aspect, float nearZ,
                                                                                  float farZ) {
    float height = 1.0f / TanEst(fovy * 0.5f);
    float rcpDepth = -1.0f / (farZ - nearZ);
    float32x4x4_t m = {{{height / aspect, 0.0f, 0.0f, 0.0f},
                        {0.0f, height, 0.0f, 0.0f},
                        {0.0f, 0.0f, rcpDepth * farZ, -1.0f},
                        {0.0f, 0.0f, nearZ * farZ * rcpDepth, 0.0f}}};
    *pOut = m;
}

}  // namespace neon
}  // namespace util
}  // namespace nn
