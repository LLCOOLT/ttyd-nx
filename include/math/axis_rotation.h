#pragma once

#include "math/matrix.h"
#include "types.h"

namespace math {

// Sets the axes of `m` to a rotation by `degree` degrees round `axis` (made a unit vector first)
// and its position to 0. Defined in matrix.cpp: the game's callers inline it only at link time.
void SetRotateAxisAngle(Mtx43& m, const Vec3& axis, f32 degree);

}  // namespace math
