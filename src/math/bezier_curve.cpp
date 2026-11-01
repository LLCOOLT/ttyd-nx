// The easing curves of math::bezier (Curve, Vec2Curve, Vec3Curve and their array versions,
// 0x71002789a0 onward; not decompiled yet) and their defaults.

#include "math/bezier.h"

namespace math {
namespace bezier {

const f32 DefaultBackRatio = 2.0f;
const f32 DefaultElasticRatio = 4.0f;
const s32 DefaultBounceNum = 4;

}  // namespace bezier
}  // namespace math
