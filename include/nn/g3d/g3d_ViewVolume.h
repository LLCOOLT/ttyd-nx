#pragma once

// NintendoWare g3d's view volume (statically linked into main): the frustum or box a camera sees,
// for culling. 0xf0 bytes; its members are not mapped. The setters take the view-to-world
// matrix last (the inverse view matrix).

#include "nn/util/util_Vector.h"
#include "types.h"

namespace nn {
namespace g3d {

class ViewVolume {
public:
    // A frustum from the vertical field of view (radians) and the aspect ratio (0x71001f2d0c).
    void SetPerspective(float fovy, float aspect, float zNear, float zFar,
                        const nn::util::MatrixRowMajor4x3fType& viewToWorld);
    // A box (0x71001f33f4).
    void SetOrtho(float top, float bottom, float left, float right, float zNear, float zFar,
                  const nn::util::MatrixRowMajor4x3fType& viewToWorld);
    // A frustum from its sides at the near plane (0x71001f2d9c).
    void SetFrustum(float top, float bottom, float left, float right, float zNear, float zFar,
                    const nn::util::MatrixRowMajor4x3fType& viewToWorld);

private:
    u8 pad_0[0xf0];
};

}  // namespace g3d
}  // namespace nn
