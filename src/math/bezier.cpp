// The script namespaces math::bezier and math::interp, math::intplGetValue and the value type
// math::RoundedNonuniformSpline: their natives and registration.

#include "math/bezier.h"

#include <algorithm>
#include <new>

#include "as/register.h"
#include "math/interp.h"
#include "math/rounded_nonuniform_spline.h"

/** Natives of math::RoundedNonuniformSpline (asCALL_CDECL_OBJLAST: the object comes last). */
static void ConstructRoundedNonuniformSpline(math::RoundedNonuniformSpline* self) {
    new (self) math::RoundedNonuniformSpline();
}

/** The destructor for the scripts. */
static void DestructRoundedNonuniformSpline(math::RoundedNonuniformSpline* self) {
    self->~RoundedNonuniformSpline();
}

/**
 * Script `addNode(const array<math::Vec3>& node_array, as_s32 pos = 0, as_s32 n = -1)`: the `n`
 * nodes from `pos` on (all the rest when `n` is negative).
 */
static void AddNodeArray(const CScriptArray& nodeArray, s32 pos, s32 n, math::RoundedNonuniformSpline* self) {
    if (n == 0) {
        return;
    }
    s32 size = static_cast<s32>(nodeArray.GetSize());
    if (size < 1) {
        return;
    }
    s32 start = std::max(pos, 0);
    s32 end = n > 0 ? std::min(start + n, size) : size;
    for (s32 i = start; i < end; i++) {
        self->addNode(*static_cast<const math::Vec3*>(nodeArray.At(i)));
    }
}

namespace math {

namespace {

/** The straight line from `value1` to `value2`. */
inline f32 LinearValue(f32 value1, f32 value2, f32 time, f32 time_s) {
    if (time_s == 0.0f || time_s <= time) {
        return value2;
    }
    return (value2 - value1) * time / time_s + value1;
}

}  // namespace

/** Value between `value1` and `value2` at `time` of `time_s` along the curve `type` (a MOVE_TYPE_*). */
f32 intplGetValue(s32 type, f32 value1, f32 value2, f32 time, f32 time_s) {
    return ::intplGetValue(type, value1, value2, time, time_s);
}

/** Blends the curve with a straight line: `pow` 1 is the pure curve, 0 the pure line. */
f32 intplGetValue(s32 type, f32 value1, f32 value2, f32 time, f32 time_s, f32 pow) {
    if (pow <= 0.0f) {
        return LinearValue(value1, value2, time, time_s);
    }
    f32 value = ::intplGetValue(type, value1, value2, time, time_s);
    if (pow >= 1.0f) {
        return value;
    }
    return value * pow + LinearValue(value1, value2, time, time_s) * (1.0f - pow);
}

namespace interp {

/** From 0 to 1 along a straight line. */
f32 Linear(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_LINEAR, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, starting slowly (the square of the time). `pow` blends the curve with a straight
 * line (1: only the curve).
 */
f32 Accel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_ACCEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, starting slowly (the third power of the time). `pow` blends the curve with a
 * straight line (1: only the curve).
 */
f32 DoubleAccel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_DOUBLE_ACCEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, starting slowly (the fourth power of the time). `pow` blends the curve with a
 * straight line (1: only the curve).
 */
f32 TripleAccel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_TRIPLE_ACCEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, ending slowly (a square curve). `pow` blends the curve with a straight line (1:
 * only the curve).
 */
f32 Decel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, ending slowly (a cubic curve). `pow` blends the curve with a straight line (1: only
 * the curve).
 */
f32 DoubleDecel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_DOUBLE_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, ending slowly (the fourth power). `pow` blends the curve with a straight line (1:
 * only the curve).
 */
f32 TripleDecel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_TRIPLE_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, swinging twice round the end value, less and less. `pow` blends the curve with a
 * straight line (1: only the curve).
 */
f32 Gemini(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_GEMINI, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, trembling round the end value faster and faster, less and less. `pow` blends the
 * curve with a straight line (1: only the curve).
 */
f32 Bururun(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_BURURUN, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, trembling round the end value faster and faster, more and more. `pow` blends the
 * curve with a straight line (1: only the curve).
 */
f32 BururunDece(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_BURURUN_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, bouncing back from the end value, less and less. `pow` blends the curve with a
 * straight line (1: only the curve).
 */
f32 Bound(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_BOUND, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, half a cosine wave: starting and ending slowly. `pow` blends the curve with a
 * straight line (1: only the curve).
 */
f32 Sin(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_SIN, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, the cosine wave applied twice: starting and ending more slowly. `pow` blends the
 * curve with a straight line (1: only the curve).
 */
f32 DoubleSin(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_DOUBLE_SIN, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, the cosine wave applied three times: starting and ending very slowly. `pow` blends
 * the curve with a straight line (1: only the curve).
 */
f32 TripleSin(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_TRIPLE_SIN, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, a quarter of a sine wave: starting fast and ending slowly. `pow` blends the curve
 * with a straight line (1: only the curve).
 */
f32 SinAccel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_SIN_ACCEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, a quarter of a cosine wave: starting slowly and ending fast. `pow` blends the curve
 * with a straight line (1: only the curve).
 */
f32 SinDecel(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_SIN_DECEL, 0.0f, 1.0f, time, time_s, pow);
}
/**
 * From 0 to 1, half a cosine wave: starting and ending slowly. `pow` blends the curve with a
 * straight line (1: only the curve).
 */
f32 EaseInOut(f32 time, f32 time_s, f32 pow) {
    return intplGetValue(MOVE_TYPE_EASE_IN_OUT, 0.0f, 1.0f, time, time_s, pow);
}

}  // namespace interp
}  // namespace math

using namespace math;
using namespace math::bezier;

namespace math {
namespace bezier {

/** The script assignment: copies the control values into a list of its own. */
EasingParam& EasingParam::operator=(const EasingParam& other) {
    if (other.m_Storage == STORAGE_VECTOR) {
        switch (other.m_Dimension) {
        case 1:
            AssignVector<f32>(other, 1);
            break;
        case 2:
            AssignVector<Vec2>(other, 2);
            break;
        case 3:
            AssignVector<Vec3>(other, 3);
            break;
        default:
            return *this;
        }
    } else {
        AssignScriptArray(other);
    }
    return *this;
}

/**
 * Recomputes m_Length from the first two control values: their difference, or the distance between them;
 * 1 with fewer than two.
 */
void EasingParam::UpdateLength() {
    f32 length = 1.0f;
    if (m_Values != nullptr) {
        u32 count;
        if (m_Storage == STORAGE_SCRIPT_ARRAY) {
            count = static_cast<const CScriptArray*>(m_Values)->GetSize();
        } else if (m_Storage == STORAGE_VECTOR) {
            switch (m_Dimension) {
            case 1:
                count = static_cast<const std::vector<f32>*>(m_Values)->size();
                break;
            case 2:
                count = static_cast<const std::vector<Vec2>*>(m_Values)->size();
                break;
            case 3:
                count = static_cast<const std::vector<Vec3>*>(m_Values)->size();
                break;
            default:
                m_Length = length;
                return;
            }
        } else {
            m_Length = length;
            return;
        }
        if (count >= 2) {
            if (m_Storage == STORAGE_SCRIPT_ARRAY) {
                switch (m_Dimension) {
                case 1: {
                    f32 first = *static_cast<const f32*>(static_cast<const CScriptArray*>(m_Values)->At(0));
                    f32 second = *static_cast<const f32*>(static_cast<const CScriptArray*>(m_Values)->At(1));
                    length = second - first;
                    break;
                }
                case 2: {
                    Vec2 first = *static_cast<const Vec2*>(static_cast<const CScriptArray*>(m_Values)->At(0));
                    Vec2 second = *static_cast<const Vec2*>(static_cast<const CScriptArray*>(m_Values)->At(1));
                    length = (second - first).Length();
                    break;
                }
                case 3: {
                    Vec3 first = *static_cast<const Vec3*>(static_cast<const CScriptArray*>(m_Values)->At(0));
                    Vec3 second = *static_cast<const Vec3*>(static_cast<const CScriptArray*>(m_Values)->At(1));
                    length = (second - first).Length();
                    break;
                }
                }
            } else if (m_Storage == STORAGE_VECTOR) {
                switch (m_Dimension) {
                case 1: {
                    const std::vector<f32>* vec = static_cast<const std::vector<f32>*>(m_Values);
                    f32 first = vec->at(0);
                    f32 second = vec->at(1);
                    length = second - first;
                    break;
                }
                case 2: {
                    const std::vector<Vec2>* vec = static_cast<const std::vector<Vec2>*>(m_Values);
                    Vec2 first = vec->at(0);
                    Vec2 second = vec->at(1);
                    length = (second - first).Length();
                    break;
                }
                case 3: {
                    const std::vector<Vec3>* vec = static_cast<const std::vector<Vec3>*>(m_Values);
                    Vec3 first = vec->at(0);
                    Vec3 second = vec->at(1);
                    length = (second - first).Length();
                    break;
                }
                }
            }
        }
    }
    m_Length = length;
}

/** Drops the control values: releases the script array or frees the vector. */
void EasingParam::Clear() {
    if (m_Values == nullptr) {
        return;
    }
    if (m_Storage == STORAGE_SCRIPT_ARRAY) {
        static_cast<const CScriptArray*>(m_Values)->Release();
    } else if (m_Storage == STORAGE_VECTOR) {
        if (m_Dimension == 1) {
            DeleteVector<f32>();
        } else if (m_Dimension == 2) {
            DeleteVector<Vec2>();
        } else if (m_Dimension == 3) {
            DeleteVector<Vec3>();
        } else {
            return;
        }
    } else {
        return;
    }
    m_Values = nullptr;
    m_Storage = STORAGE_NONE;
}

/** Script SetParam: the float, Vec2 and Vec3 versions of the script types. */
void EasingParam::SetParam(s32 curveType, s32 easingType) {
    Reset(curveType, easingType, nullptr, 0, 0.0f, false);
}

/** Makes this a curve through the numbers in `values`. */
void EasingParam::SetParam(s32 curveType, s32 easingType, const CScriptArray* values) {
    Reset(curveType, easingType, values, 1, 0.0f, false);
}

/**
 * Makes this a curve through the numbers in `values`, which takes the time from their distance and
 * `timeRate`.
 */
void EasingParam::SetParam(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values) {
    Reset(curveType, easingType, values, 1, 0.0f, false);
    EnableTimeRate(timeRate);
}

/**
 * Makes this a curve through the numbers in `values`; `extParam` is the extra value of the Back,
 * Elastic and Bounce curves.
 */
void EasingParam::SetParam(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam) {
    Reset(curveType, easingType, values, 1, extParam, true);
}

/**
 * Makes this a curve through the numbers in `values`, which takes the time from their distance and
 * `timeRate`; `extParam` is the extra value of the Back, Elastic and Bounce curves.
 */
void EasingParam::SetParam(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values, f32 extParam) {
    Reset(curveType, easingType, values, 1, extParam, true);
    EnableTimeRate(timeRate);
}

/** Makes this a curve through the 2D points in `values`. */
void EasingParam::SetVec2Param(s32 curveType, s32 easingType, const CScriptArray* values) {
    Reset(curveType, easingType, values, 2, 0.0f, false);
}

/**
 * Makes this a curve through the 2D points in `values`, which takes the time from their distance
 * and `timeRate`.
 */
void EasingParam::SetVec2Param(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values) {
    Reset(curveType, easingType, values, 2, 0.0f, false);
    EnableTimeRate(timeRate);
}

/**
 * Makes this a curve through the 2D points in `values`; `extParam` is the extra value of the Back,
 * Elastic and Bounce curves.
 */
void EasingParam::SetVec2Param(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam) {
    Reset(curveType, easingType, values, 2, extParam, true);
}

/**
 * Makes this a curve through the 2D points in `values`, which takes the time from their distance
 * and `timeRate`; `extParam` is the extra value of the Back, Elastic and Bounce curves.
 */
void EasingParam::SetVec2Param(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values,
                               f32 extParam) {
    Reset(curveType, easingType, values, 2, extParam, true);
    EnableTimeRate(timeRate);
}

/** Makes this a curve through the 3D points in `values`. */
void EasingParam::SetVec3Param(s32 curveType, s32 easingType, const CScriptArray* values) {
    Reset(curveType, easingType, values, 3, 0.0f, false);
}

/**
 * Makes this a curve through the 3D points in `values`, which takes the time from their distance
 * and `timeRate`.
 */
void EasingParam::SetVec3Param(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values) {
    Reset(curveType, easingType, values, 3, 0.0f, false);
    EnableTimeRate(timeRate);
}

/**
 * Makes this a curve through the 3D points in `values`; `extParam` is the extra value of the Back,
 * Elastic and Bounce curves.
 */
void EasingParam::SetVec3Param(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam) {
    Reset(curveType, easingType, values, 3, extParam, true);
}

/**
 * Makes this a curve through the 3D points in `values`, which takes the time from their distance
 * and `timeRate`; `extParam` is the extra value of the Back, Elastic and Bounce curves.
 */
void EasingParam::SetVec3Param(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values,
                               f32 extParam) {
    Reset(curveType, easingType, values, 3, extParam, true);
    EnableTimeRate(timeRate);
}

}  // namespace bezier
}  // namespace math

/**
 * Natives of the script constructors and destructors (asCALL_CDECL_OBJLAST: the object comes last).
 * The Vec2EasingParam and Vec3EasingParam ones differ only in the dimension they pass.
 */
static void ConstructEasingParam(EasingParam* self) {
    new (self) EasingParam();
}

/** The script's constructor of EasingParam without values. */
static void ConstructEasingParamCurve(s32 curveType, s32 easingType, EasingParam* self) {
    new (self) EasingParam(curveType, easingType);
}

/** The script's constructor of EasingParam with its values. */
static void ConstructEasingParamValues(s32 curveType, s32 easingType, const CScriptArray* values, EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, 1);
}

/** The script's constructor of EasingParam with its values and a time rate. */
static void ConstructEasingParamTimeRate(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values,
                                         EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, 1);
    self->EnableTimeRate(timeRate);
}

/** The script's constructor of EasingParam with its values and the curve's extra value. */
static void ConstructEasingParamExt(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam,
                                    EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, extParam, 1);
}

/** The script's constructor of EasingParam with its values, a time rate and the curve's extra value. */
static void ConstructEasingParamTimeRateExt(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values,
                                            f32 extParam, EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, extParam, 1);
    self->EnableTimeRate(timeRate);
}

/** The script destructor. */
static void DestructEasingParam(EasingParam* self) {
    self->~EasingParam();
}

/** The script constructor without a curve. */
static void ConstructVec2EasingParam(EasingParam* self) {
    new (self) EasingParam();
}

/** The script's constructor of Vec2EasingParam without values. */
static void ConstructVec2EasingParamCurve(s32 curveType, s32 easingType, EasingParam* self) {
    new (self) EasingParam(curveType, easingType);
}

/** The script's constructor of Vec2EasingParam with its values. */
static void ConstructVec2EasingParamValues(s32 curveType, s32 easingType, const CScriptArray* values,
                                           EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, 2);
}

/** The Vec2 versions ignore the time rate. */
static void ConstructVec2EasingParamTimeRate(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values,
                                             EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, 2);
}

/** The script's constructor of Vec2EasingParam with its values and the curve's extra value. */
static void ConstructVec2EasingParamExt(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam,
                                        EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, extParam, 2);
}

/** The Vec2 versions ignore the time rate. */
static void ConstructVec2EasingParamTimeRateExt(s32 curveType, s32 easingType, f32 timeRate,
                                                const CScriptArray* values, f32 extParam, EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, extParam, 2);
}

/** The script destructor. */
static void DestructVec2EasingParam(EasingParam* self) {
    self->~EasingParam();
}

/** The script constructor without a curve. */
static void ConstructVec3EasingParam(EasingParam* self) {
    new (self) EasingParam();
}

/** The script's constructor of Vec3EasingParam without values. */
static void ConstructVec3EasingParamCurve(s32 curveType, s32 easingType, EasingParam* self) {
    new (self) EasingParam(curveType, easingType);
}

/** The script's constructor of Vec3EasingParam with its values. */
static void ConstructVec3EasingParamValues(s32 curveType, s32 easingType, const CScriptArray* values,
                                           EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, 3);
}

/** The Vec3 versions ignore the time rate. */
static void ConstructVec3EasingParamTimeRate(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values,
                                             EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, 3);
}

/** The script's constructor of Vec3EasingParam with its values and the curve's extra value. */
static void ConstructVec3EasingParamExt(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam,
                                        EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, extParam, 3);
}

/** The Vec3 versions ignore the time rate. */
static void ConstructVec3EasingParamTimeRateExt(s32 curveType, s32 easingType, f32 timeRate,
                                                const CScriptArray* values, f32 extParam, EasingParam* self) {
    new (self) EasingParam(curveType, easingType, values, extParam, 3);
}

/** The script destructor. */
static void DestructVec3EasingParam(EasingParam* self) {
    self->~EasingParam();
}

/**
 * Script `Curve`, `CurveLoop`, `CurveLength` and `CurveLoopLength`, for one curve or an array of
 * them. The Vec2 and Vec3 length natives are registered as returning a vector but return the
 * float.
 */
static f32 Curve(f32 time, f32 time_s, const EasingParam& p) {
    return bezier::Curve(time, time_s, p);
}
/** The value at `time` of `time_s` on the curves of `list`, one after the other. */
static f32 Curve(f32 time, f32 time_s, const CScriptArray& list) {
    return bezier::Curve(time, time_s, list);
}
/** The curve played forward over the first half of the loop and back over the second. */
static f32 CurveLoop(f32 time, f32 time_s, const EasingParam& p) {
    return bezier::CurveLoop(time, time_s, p);
}
/** The value at `time` of `time_s` on the curves of `list`, one after the other, there and back. */
static f32 CurveLoop(f32 time, f32 time_s, const CScriptArray& list) {
    return bezier::CurveLoop(time, time_s, list);
}
/** The length of the curve. */
static f32 CurveLength(const EasingParam& p) {
    return p.GetLength();
}

/** The length of the curves of `list` one after the other. */
static f32 CurveLength(const CScriptArray& list) {
    f32 length = 0.0f;
    u32 count = list.GetSize();
    for (u32 i = 0; i < count; i++) {
        length += static_cast<const EasingParam*>(list.At(i))->GetLength();
    }
    return length;
}

/** The length of the curve, there and back. */
static f32 CurveLoopLength(const EasingParam& p) {
    return p.GetLength() * 2.0f;
}

/** The length of the curves of `list` one after the other: only one way, unlike the length of a single curve. */
static f32 CurveLoopLength(const CScriptArray& list) {
    f32 length = 0.0f;
    u32 count = list.GetSize();
    for (u32 i = 0; i < count; i++) {
        length += static_cast<const EasingParam*>(list.At(i))->GetLength();
    }
    return length;
}

/** The 2D point at `time` of `time_s` on the curve `p`. */
static Vec2 Vec2Curve(f32 time, f32 time_s, const EasingParam& p) {
    return bezier::Vec2Curve(time, time_s, p);
}
/** The 2D point at `time` of `time_s` on the curves of `list`, one after the other. */
static Vec2 Vec2Curve(f32 time, f32 time_s, const CScriptArray& list) {
    return bezier::Vec2Curve(time, time_s, list);
}
/** The 2D point at `time` of `time_s` on the curve `p`, there and back. */
static Vec2 Vec2CurveLoop(f32 time, f32 time_s, const EasingParam& p) {
    return bezier::Vec2CurveLoop(time, time_s, p);
}

/** The 2D point at `time` of `time_s` on the curves of `list`, one after the other, there and back. */
static Vec2 Vec2CurveLoop(f32 time, f32 time_s, const CScriptArray& list) {
    return bezier::Vec2CurveLoop(time, time_s, list);
}

/** The length of the curve. */
static f32 Vec2CurveLength(const EasingParam& p) {
    return p.GetLength();
}

/** The length of the curves of `list` one after the other. */
static f32 Vec2CurveLength(const CScriptArray& list) {
    f32 length = 0.0f;
    u32 count = list.GetSize();
    for (u32 i = 0; i < count; i++) {
        length += static_cast<const EasingParam*>(list.At(i))->GetLength();
    }
    return length;
}

/** The length of the curve, there and back. */
static f32 Vec2CurveLoopLength(const EasingParam& p) {
    return p.GetLength() * 2.0f;
}

/** The length of the curves of `list` one after the other: only one way, unlike the length of a single curve. */
static f32 Vec2CurveLoopLength(const CScriptArray& list) {
    f32 length = 0.0f;
    u32 count = list.GetSize();
    for (u32 i = 0; i < count; i++) {
        length += static_cast<const EasingParam*>(list.At(i))->GetLength();
    }
    return length;
}

/** The 3D point at `time` of `time_s` on the curve `p`. */
static Vec3 Vec3Curve(f32 time, f32 time_s, const EasingParam& p) {
    return bezier::Vec3Curve(time, time_s, p);
}
/** The 3D point at `time` of `time_s` on the curves of `list`, one after the other. */
static Vec3 Vec3Curve(f32 time, f32 time_s, const CScriptArray& list) {
    return bezier::Vec3Curve(time, time_s, list);
}
/** The 3D point at `time` of `time_s` on the curve `p`, there and back. */
static Vec3 Vec3CurveLoop(f32 time, f32 time_s, const EasingParam& p) {
    return bezier::Vec3CurveLoop(time, time_s, p);
}

/** The 3D point at `time` of `time_s` on the curves of `list`, one after the other, there and back. */
static Vec3 Vec3CurveLoop(f32 time, f32 time_s, const CScriptArray& list) {
    return bezier::Vec3CurveLoop(time, time_s, list);
}

/** The length of the curve. */
static f32 Vec3CurveLength(const EasingParam& p) {
    return p.GetLength();
}

/** The length of the curves of `list` one after the other. */
static f32 Vec3CurveLength(const CScriptArray& list) {
    f32 length = 0.0f;
    u32 count = list.GetSize();
    for (u32 i = 0; i < count; i++) {
        length += static_cast<const EasingParam*>(list.At(i))->GetLength();
    }
    return length;
}

/** The length of the curve, there and back. */
static f32 Vec3CurveLoopLength(const EasingParam& p) {
    return p.GetLength() * 2.0f;
}

/** The length of the curves of `list` one after the other: only one way, unlike the length of a single curve. */
static f32 Vec3CurveLoopLength(const CScriptArray& list) {
    f32 length = 0.0f;
    u32 count = list.GetSize();
    for (u32 i = 0; i < count; i++) {
        length += static_cast<const EasingParam*>(list.At(i))->GetLength();
    }
    return length;
}

// Natives of the named curves: one EasingParam over the control values in `arg`.

/** The value at `time` of `time_s` seconds between those of `arg`, along a straight line. */
static f32 Linear(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Linear, EaseType_Custom, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a straight line, there and back. */
static f32 LoopLinear(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Linear, EaseType_Custom, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve. */
static f32 Quadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_Custom, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, starting slowly. */
static f32 EaseInQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseIn, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, ending slowly. */
static f32 EaseOutQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, starting and ending slowly. */
static f32 EaseInOutQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, there and back. */
static f32 EaseInOutLoopQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve. */
static f32 Cubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_Custom, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, starting slowly. */
static f32 EaseInCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseIn, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, ending slowly. */
static f32 EaseOutCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, starting and ending slowly. */
static f32 EaseInOutCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, there and back. */
static f32 EaseInOutLoopCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power. */
static f32 Quartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_Custom, &arg, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, starting slowly.
 */
static f32 EaseInQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseIn, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, ending slowly. */
static f32 EaseOutQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseOut, &arg, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, starting and
 * ending slowly.
 */
static f32 EaseInOutQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseInOut, &arg, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, there and back.
 */
static f32 EaseInOutLoopQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power. */
static f32 Quintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_Custom, &arg, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, starting slowly.
 */
static f32 EaseInQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseIn, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, ending slowly. */
static f32 EaseOutQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseOut, &arg, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, starting and
 * ending slowly.
 */
static f32 EaseInOutQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, there and back. */
static f32 EaseInOutLoopQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve. */
static f32 Sine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_Custom, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, starting slowly. */
static f32 EaseInSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseIn, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, ending slowly. */
static f32 EaseOutSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, starting and ending slowly. */
static f32 EaseInOutSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, there and back. */
static f32 EaseInOutLoopSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve. */
static f32 Exponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_Custom, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, starting slowly. */
static f32 EaseInExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseIn, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, ending slowly. */
static f32 EaseOutExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseOut, &arg, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, starting and ending
 * slowly.
 */
static f32 EaseInOutExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, there and back. */
static f32 EaseInOutLoopExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle. */
static f32 Circular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_Custom, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, starting slowly. */
static f32 EaseInCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseIn, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, ending slowly. */
static f32 EaseOutCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseOut, &arg, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, starting and ending
 * slowly.
 */
static f32 EaseInOutCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseInOut, &arg, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, there and back. */
static f32 EaseInOutLoopCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseInOut, &arg, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots.
 */
static f32 Back(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Back, EaseType_Custom, &arg, back_ratio, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, starting slowly. */
static f32 EaseInBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseIn, &arg, back_ratio, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, ending slowly. */
static f32 EaseOutBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseOut, &arg, back_ratio, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, starting and ending
 * slowly.
 */
static f32 EaseInOutBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseInOut, &arg, back_ratio, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, there and back. */
static f32 EaseInOutLoopBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Back, EaseType_EaseInOut, &arg, back_ratio, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a
 * spring.
 */
static f32 Elastic(f32 time, f32 time_s, const CScriptArray& arg, f32 elastic_ratio) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_Custom, &arg, elastic_ratio, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, starting
 * slowly.
 */
static f32 EaseInElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 elastic_ratio) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseIn, &arg, elastic_ratio, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, ending
 * slowly.
 */
static f32 EaseOutElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 elastic_ratio) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseOut, &arg, elastic_ratio, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, starting
 * and ending slowly.
 */
static f32 EaseInOutElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 elastic_ratio) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseInOut, &arg, elastic_ratio, 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, there and
 * back.
 */
static f32 EaseInOutLoopElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 elastic_ratio) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseInOut, &arg, elastic_ratio, 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces. */
static f32 Bounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_Custom, &arg, static_cast<f32>(bounce_num), 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, starting slowly. */
static f32 EaseInBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseIn, &arg, static_cast<f32>(bounce_num), 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, ending slowly. */
static f32 EaseOutBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseOut, &arg, static_cast<f32>(bounce_num), 1));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, starting and ending
 * slowly.
 */
static f32 EaseInOutBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseInOut, &arg, static_cast<f32>(bounce_num), 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, there and back. */
static f32 EaseInOutLoopBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::CurveLoop(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseInOut, &arg, static_cast<f32>(bounce_num), 1));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a straight line. */
static Vec2 Vec2Linear(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Linear, EaseType_Custom, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a straight line, there and back. */
static Vec2 Vec2LoopLinear(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Linear, EaseType_Custom, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve. */
static Vec2 Vec2Quadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_Custom, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, starting slowly. */
static Vec2 Vec2EaseInQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseIn, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, ending slowly. */
static Vec2 Vec2EaseOutQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, starting and ending slowly. */
static Vec2 Vec2EaseInOutQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, there and back. */
static Vec2 Vec2EaseInOutLoopQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve. */
static Vec2 Vec2Cubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_Custom, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, starting slowly. */
static Vec2 Vec2EaseInCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseIn, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, ending slowly. */
static Vec2 Vec2EaseOutCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, starting and ending slowly. */
static Vec2 Vec2EaseInOutCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, there and back. */
static Vec2 Vec2EaseInOutLoopCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power. */
static Vec2 Vec2Quartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_Custom, &arg, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, starting slowly.
 */
static Vec2 Vec2EaseInQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseIn, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, ending slowly. */
static Vec2 Vec2EaseOutQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseOut, &arg, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, starting and
 * ending slowly.
 */
static Vec2 Vec2EaseInOutQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseInOut, &arg, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, there and back.
 */
static Vec2 Vec2EaseInOutLoopQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power. */
static Vec2 Vec2Quintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_Custom, &arg, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, starting slowly.
 */
static Vec2 Vec2EaseInQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseIn, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, ending slowly. */
static Vec2 Vec2EaseOutQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseOut, &arg, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, starting and
 * ending slowly.
 */
static Vec2 Vec2EaseInOutQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, there and back. */
static Vec2 Vec2EaseInOutLoopQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve. */
static Vec2 Vec2Sine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_Custom, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, starting slowly. */
static Vec2 Vec2EaseInSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseIn, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, ending slowly. */
static Vec2 Vec2EaseOutSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, starting and ending slowly. */
static Vec2 Vec2EaseInOutSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, there and back. */
static Vec2 Vec2EaseInOutLoopSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve. */
static Vec2 Vec2Exponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_Custom, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, starting slowly. */
static Vec2 Vec2EaseInExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseIn, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, ending slowly. */
static Vec2 Vec2EaseOutExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseOut, &arg, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, starting and ending
 * slowly.
 */
static Vec2 Vec2EaseInOutExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, there and back. */
static Vec2 Vec2EaseInOutLoopExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle. */
static Vec2 Vec2Circular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_Custom, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, starting slowly. */
static Vec2 Vec2EaseInCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseIn, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, ending slowly. */
static Vec2 Vec2EaseOutCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseOut, &arg, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, starting and ending
 * slowly.
 */
static Vec2 Vec2EaseInOutCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, there and back. */
static Vec2 Vec2EaseInOutLoopCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseInOut, &arg, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots. */
static Vec2 Vec2Back(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Back, EaseType_Custom, &arg, back_ratio, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, starting slowly. */
static Vec2 Vec2EaseInBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseIn, &arg, back_ratio, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, ending slowly. */
static Vec2 Vec2EaseOutBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseOut, &arg, back_ratio, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, starting and ending
 * slowly.
 */
static Vec2 Vec2EaseInOutBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseInOut, &arg, back_ratio, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, there and back. */
static Vec2 Vec2EaseInOutLoopBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Back, EaseType_EaseInOut, &arg, back_ratio, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring. */
static Vec2 Vec2Elastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_Custom, &arg, back_ratio, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, starting
 * slowly.
 */
static Vec2 Vec2EaseInElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseIn, &arg, back_ratio, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, ending
 * slowly.
 */
static Vec2 Vec2EaseOutElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseOut, &arg, back_ratio, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, starting
 * and ending slowly.
 */
static Vec2 Vec2EaseInOutElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseInOut, &arg, back_ratio, 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, there and
 * back.
 */
static Vec2 Vec2EaseInOutLoopElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseInOut, &arg, back_ratio, 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces. */
static Vec2 Vec2Bounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_Custom, &arg, static_cast<f32>(bounce_num), 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, starting slowly. */
static Vec2 Vec2EaseInBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseIn, &arg, static_cast<f32>(bounce_num), 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, ending slowly. */
static Vec2 Vec2EaseOutBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseOut, &arg, static_cast<f32>(bounce_num), 2));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, starting and ending
 * slowly.
 */
static Vec2 Vec2EaseInOutBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec2Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseInOut, &arg, static_cast<f32>(bounce_num), 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, there and back. */
static Vec2 Vec2EaseInOutLoopBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec2CurveLoop(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseInOut, &arg, static_cast<f32>(bounce_num), 2));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a straight line. */
static Vec3 Vec3Linear(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Linear, EaseType_Custom, &arg, 3));
}

/** Unlike LoopLinear and Vec2LoopLinear, with EaseType_EaseInOut. */
static Vec3 Vec3LoopLinear(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Linear, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve. */
static Vec3 Vec3Quadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_Custom, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, starting slowly. */
static Vec3 Vec3EaseInQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseIn, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, ending slowly. */
static Vec3 Vec3EaseOutQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, starting and ending slowly. */
static Vec3 Vec3EaseInOutQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a square curve, there and back. */
static Vec3 Vec3EaseInOutLoopQuadratic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Quadratic, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve. */
static Vec3 Vec3Cubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_Custom, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, starting slowly. */
static Vec3 Vec3EaseInCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseIn, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, ending slowly. */
static Vec3 Vec3EaseOutCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, starting and ending slowly. */
static Vec3 Vec3EaseInOutCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a cubic curve, there and back. */
static Vec3 Vec3EaseInOutLoopCubic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Cubic, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power. */
static Vec3 Vec3Quartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_Custom, &arg, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, starting slowly.
 */
static Vec3 Vec3EaseInQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseIn, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, ending slowly. */
static Vec3 Vec3EaseOutQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseOut, &arg, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, starting and
 * ending slowly.
 */
static Vec3 Vec3EaseInOutQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseInOut, &arg, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fourth power, there and back.
 */
static Vec3 Vec3EaseInOutLoopQuartic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Quartic, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power. */
static Vec3 Vec3Quintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_Custom, &arg, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, starting slowly.
 */
static Vec3 Vec3EaseInQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseIn, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, ending slowly. */
static Vec3 Vec3EaseOutQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseOut, &arg, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, starting and
 * ending slowly.
 */
static Vec3 Vec3EaseInOutQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve of the fifth power, there and back. */
static Vec3 Vec3EaseInOutLoopQuintic(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Quintic, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve. */
static Vec3 Vec3Sine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_Custom, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, starting slowly. */
static Vec3 Vec3EaseInSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseIn, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, ending slowly. */
static Vec3 Vec3EaseOutSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, starting and ending slowly. */
static Vec3 Vec3EaseInOutSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a sine curve, there and back. */
static Vec3 Vec3EaseInOutLoopSine(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Sine, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve. */
static Vec3 Vec3Exponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_Custom, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, starting slowly. */
static Vec3 Vec3EaseInExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseIn, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, ending slowly. */
static Vec3 Vec3EaseOutExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseOut, &arg, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, starting and ending
 * slowly.
 */
static Vec3 Vec3EaseInOutExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an exponential curve, there and back. */
static Vec3 Vec3EaseInOutLoopExponential(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Exponential, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle. */
static Vec3 Vec3Circular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_Custom, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, starting slowly. */
static Vec3 Vec3EaseInCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseIn, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, ending slowly. */
static Vec3 Vec3EaseOutCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseOut, &arg, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, starting and ending
 * slowly.
 */
static Vec3 Vec3EaseInOutCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along an arc of a circle, there and back. */
static Vec3 Vec3EaseInOutLoopCircular(f32 time, f32 time_s, const CScriptArray& arg) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Circular, EaseType_EaseInOut, &arg, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots. */
static Vec3 Vec3Back(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Back, EaseType_Custom, &arg, back_ratio, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, starting slowly. */
static Vec3 Vec3EaseInBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseIn, &arg, back_ratio, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, ending slowly. */
static Vec3 Vec3EaseOutBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseOut, &arg, back_ratio, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, starting and ending
 * slowly.
 */
static Vec3 Vec3EaseInOutBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Back, EaseType_EaseInOut, &arg, back_ratio, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that overshoots, there and back. */
static Vec3 Vec3EaseInOutLoopBack(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Back, EaseType_EaseInOut, &arg, back_ratio, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring. */
static Vec3 Vec3Elastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_Custom, &arg, back_ratio, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, starting
 * slowly.
 */
static Vec3 Vec3EaseInElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseIn, &arg, back_ratio, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, ending
 * slowly.
 */
static Vec3 Vec3EaseOutElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseOut, &arg, back_ratio, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, starting
 * and ending slowly.
 */
static Vec3 Vec3EaseInOutElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseInOut, &arg, back_ratio, 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that swings like a spring, there and
 * back.
 */
static Vec3 Vec3EaseInOutLoopElastic(f32 time, f32 time_s, const CScriptArray& arg, f32 back_ratio) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Elastic, EaseType_EaseInOut, &arg, back_ratio, 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces. */
static Vec3 Vec3Bounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_Custom, &arg, static_cast<f32>(bounce_num), 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, starting slowly. */
static Vec3 Vec3EaseInBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseIn, &arg, static_cast<f32>(bounce_num), 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, ending slowly. */
static Vec3 Vec3EaseOutBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseOut, &arg, static_cast<f32>(bounce_num), 3));
}

/**
 * The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, starting and ending
 * slowly.
 */
static Vec3 Vec3EaseInOutBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec3Curve(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseInOut, &arg, static_cast<f32>(bounce_num), 3));
}

/** The value at `time` of `time_s` seconds between those of `arg`, along a curve that bounces, there and back. */
static Vec3 Vec3EaseInOutLoopBounce(f32 time, f32 time_s, const CScriptArray& arg, s32 bounce_num) {
    return bezier::Vec3CurveLoop(time, time_s, EasingParam(CurveType_Bounce, EaseType_EaseInOut, &arg, static_cast<f32>(bounce_num), 3));
}

using math::RoundedNonuniformSpline;

/** The script API. */
static as::RegisterObjectType s_TypeRoundedNonuniformSpline("math", "RoundedNonuniformSpline", sizeof(RoundedNonuniformSpline), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_RoundedNonuniformSplineConstruct("math", "RoundedNonuniformSpline", asFUNCTION(ConstructRoundedNonuniformSpline), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_RoundedNonuniformSplineDestruct("math", "RoundedNonuniformSpline", asFUNCTION(DestructRoundedNonuniformSpline), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_RoundedNonuniformSpline_opAssign("math", "RoundedNonuniformSpline", asMETHODPR(RoundedNonuniformSpline, operator=, (const RoundedNonuniformSpline&), RoundedNonuniformSpline&), "RoundedNonuniformSpline &opAssign(const RoundedNonuniformSpline &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_RoundedNonuniformSpline_addNode("math", "RoundedNonuniformSpline", asMETHODPR(RoundedNonuniformSpline, addNode, (const Vec3&), void), "void addNode(const Vec3& pos)", asCALL_THISCALL);
static as::RegisterObjectMethod s_RoundedNonuniformSpline_build("math", "RoundedNonuniformSpline", asMETHODPR(RoundedNonuniformSpline, build, (), void), "void build(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_RoundedNonuniformSpline_getPosition("math", "RoundedNonuniformSpline", asMETHODPR(RoundedNonuniformSpline, getPosition, (f32), Vec3), "Vec3 getPosition(as_f32 time)", asCALL_THISCALL);
static as::RegisterObjectMethod s_RoundedNonuniformSpline_getAcceleration("math", "RoundedNonuniformSpline", asMETHODPR(RoundedNonuniformSpline, getAcceleration, (f32), Vec3), "Vec3 getAcceleration(as_f32 time)", asCALL_THISCALL);
static as::RegisterObjectMethod s_RoundedNonuniformSpline_getVelocity("math", "RoundedNonuniformSpline", asMETHODPR(RoundedNonuniformSpline, getVelocity, (f32), Vec3), "Vec3 getVelocity(as_f32 time)", asCALL_THISCALL);
static as::RegisterObjectMethod s_RoundedNonuniformSpline_getDistance("math", "RoundedNonuniformSpline", asMETHODPR(RoundedNonuniformSpline, getDistance, (), f32), "f32 getDistance(void)", asCALL_THISCALL);
static as::RegisterObjectMethod s_RoundedNonuniformSpline_addNode2("math", "RoundedNonuniformSpline", asFUNCTION(AddNodeArray), "void addNode(const array<math::Vec3>& node_array, as_s32 pos = 0, as_s32 n = -1)", asCALL_CDECL_OBJLAST);
static as::RegisterGlobalProperty s_MOVE_TYPE_LINEAR("math", "const as_s32 MOVE_TYPE_LINEAR", &math::MOVE_TYPE_LINEAR);
static as::RegisterGlobalProperty s_MOVE_TYPE_ACCEL("math", "const as_s32 MOVE_TYPE_ACCEL", &math::MOVE_TYPE_ACCEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_DOUBLE_ACCEL("math", "const as_s32 MOVE_TYPE_DOUBLE_ACCEL", &math::MOVE_TYPE_DOUBLE_ACCEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_TRIPLE_ACCEL("math", "const as_s32 MOVE_TYPE_TRIPLE_ACCEL", &math::MOVE_TYPE_TRIPLE_ACCEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_DECEL("math", "const as_s32 MOVE_TYPE_DECEL", &math::MOVE_TYPE_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_DOUBLE_DECEL("math", "const as_s32 MOVE_TYPE_DOUBLE_DECEL", &math::MOVE_TYPE_DOUBLE_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_TRIPLE_DECEL("math", "const as_s32 MOVE_TYPE_TRIPLE_DECEL", &math::MOVE_TYPE_TRIPLE_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_GEMINI("math", "const as_s32 MOVE_TYPE_GEMINI", &math::MOVE_TYPE_GEMINI);
static as::RegisterGlobalProperty s_MOVE_TYPE_BURURUN("math", "const as_s32 MOVE_TYPE_BURURUN", &math::MOVE_TYPE_BURURUN);
static as::RegisterGlobalProperty s_MOVE_TYPE_BURURUN_DECEL("math", "const as_s32 MOVE_TYPE_BURURUN_DECEL", &math::MOVE_TYPE_BURURUN_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_BOUND("math", "const as_s32 MOVE_TYPE_BOUND", &math::MOVE_TYPE_BOUND);
static as::RegisterGlobalProperty s_MOVE_TYPE_SIN("math", "const as_s32 MOVE_TYPE_SIN", &math::MOVE_TYPE_SIN);
static as::RegisterGlobalProperty s_MOVE_TYPE_DOUBLE_SIN("math", "const as_s32 MOVE_TYPE_DOUBLE_SIN", &math::MOVE_TYPE_DOUBLE_SIN);
static as::RegisterGlobalProperty s_MOVE_TYPE_TRIPLE_SIN("math", "const as_s32 MOVE_TYPE_TRIPLE_SIN", &math::MOVE_TYPE_TRIPLE_SIN);
static as::RegisterGlobalProperty s_MOVE_TYPE_SIN_ACCEL("math", "const as_s32 MOVE_TYPE_SIN_ACCEL", &math::MOVE_TYPE_SIN_ACCEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_SIN_DECEL("math", "const as_s32 MOVE_TYPE_SIN_DECEL", &math::MOVE_TYPE_SIN_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_EASE_IN_OUT("math", "const as_s32 MOVE_TYPE_EASE_IN_OUT", &math::MOVE_TYPE_EASE_IN_OUT);
static as::RegisterGlobalProperty s_MOVE_TYPEMAX("math", "const as_s32 MOVE_TYPEMAX", &math::MOVE_TYPEMAX);
static as::RegisterGlobalFunction s_intplGetValue("math", asFUNCTIONPR(math::intplGetValue, (s32, f32, f32, f32, f32), f32), "as_f32 intplGetValue(as_s32 type, as_f32 value1, as_f32 value2, as_f32 time, as_f32 time_s)");
static as::RegisterGlobalFunction s_intplGetValue2("math", asFUNCTIONPR(math::intplGetValue, (s32, f32, f32, f32, f32, f32), f32), "as_f32 intplGetValue(as_s32 type, as_f32 value1, as_f32 value2, as_f32 time, as_f32 time_s, as_f32 pow)");
static as::RegisterGlobalFunction s_Linear("math::interp", asFUNCTIONPR(interp::Linear, (f32, f32, f32), f32), "as_f32 Linear(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_Accel("math::interp", asFUNCTIONPR(interp::Accel, (f32, f32, f32), f32), "as_f32 Accel(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_DoubleAccel("math::interp", asFUNCTIONPR(interp::DoubleAccel, (f32, f32, f32), f32), "as_f32 DoubleAccel(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_TripleAccel("math::interp", asFUNCTIONPR(interp::TripleAccel, (f32, f32, f32), f32), "as_f32 TripleAccel(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_Decel("math::interp", asFUNCTIONPR(interp::Decel, (f32, f32, f32), f32), "as_f32 Decel(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_DoubleDecel("math::interp", asFUNCTIONPR(interp::DoubleDecel, (f32, f32, f32), f32), "as_f32 DoubleDecel(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_TripleDecel("math::interp", asFUNCTIONPR(interp::TripleDecel, (f32, f32, f32), f32), "as_f32 TripleDecel(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_Gemini("math::interp", asFUNCTIONPR(interp::Gemini, (f32, f32, f32), f32), "as_f32 Gemini(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_Bururun("math::interp", asFUNCTIONPR(interp::Bururun, (f32, f32, f32), f32), "as_f32 Bururun(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_BururunDece("math::interp", asFUNCTIONPR(interp::BururunDece, (f32, f32, f32), f32), "as_f32 BururunDece(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_Bound("math::interp", asFUNCTIONPR(interp::Bound, (f32, f32, f32), f32), "as_f32 Bound(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_Sin("math::interp", asFUNCTIONPR(interp::Sin, (f32, f32, f32), f32), "as_f32 Sin(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_DoubleSin("math::interp", asFUNCTIONPR(interp::DoubleSin, (f32, f32, f32), f32), "as_f32 DoubleSin(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_TripleSin("math::interp", asFUNCTIONPR(interp::TripleSin, (f32, f32, f32), f32), "as_f32 TripleSin(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_SinAccel("math::interp", asFUNCTIONPR(interp::SinAccel, (f32, f32, f32), f32), "as_f32 SinAccel(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_SinDecel("math::interp", asFUNCTIONPR(interp::SinDecel, (f32, f32, f32), f32), "as_f32 SinDecel(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalFunction s_EaseInOut("math::interp", asFUNCTIONPR(interp::EaseInOut, (f32, f32, f32), f32), "as_f32 EaseInOut(as_f32 time, as_f32 time_s, as_f32 pow=1.0f)");
static as::RegisterGlobalProperty s_CurveType_Linear("math::bezier", "const as_s32 CurveType_Linear", &math::bezier::CurveType_Linear);
static as::RegisterGlobalProperty s_CurveType_Sine("math::bezier", "const as_s32 CurveType_Sine", &math::bezier::CurveType_Sine);
static as::RegisterGlobalProperty s_CurveType_Quadratic("math::bezier", "const as_s32 CurveType_Quadratic", &math::bezier::CurveType_Quadratic);
static as::RegisterGlobalProperty s_CurveType_Cubic("math::bezier", "const as_s32 CurveType_Cubic", &math::bezier::CurveType_Cubic);
static as::RegisterGlobalProperty s_CurveType_Quartic("math::bezier", "const as_s32 CurveType_Quartic", &math::bezier::CurveType_Quartic);
static as::RegisterGlobalProperty s_CurveType_Quintic("math::bezier", "const as_s32 CurveType_Quintic", &math::bezier::CurveType_Quintic);
static as::RegisterGlobalProperty s_CurveType_Exponential("math::bezier", "const as_s32 CurveType_Exponential", &math::bezier::CurveType_Exponential);
static as::RegisterGlobalProperty s_CurveType_Circular("math::bezier", "const as_s32 CurveType_Circular", &math::bezier::CurveType_Circular);
static as::RegisterGlobalProperty s_CurveType_Back("math::bezier", "const as_s32 CurveType_Back", &math::bezier::CurveType_Back);
static as::RegisterGlobalProperty s_CurveType_Elastic("math::bezier", "const as_s32 CurveType_Elastic", &math::bezier::CurveType_Elastic);
static as::RegisterGlobalProperty s_CurveType_Bounce("math::bezier", "const as_s32 CurveType_Bounce", &math::bezier::CurveType_Bounce);
static as::RegisterGlobalProperty s_EaseType_Custom("math::bezier", "const as_s32 EaseType_Custom", &math::bezier::EaseType_Custom);
static as::RegisterGlobalProperty s_EaseType_EaseIn("math::bezier", "const as_s32 EaseType_EaseIn", &math::bezier::EaseType_EaseIn);
static as::RegisterGlobalProperty s_EaseType_EaseOut("math::bezier", "const as_s32 EaseType_EaseOut", &math::bezier::EaseType_EaseOut);
static as::RegisterGlobalProperty s_EaseType_EaseInOut("math::bezier", "const as_s32 EaseType_EaseInOut", &math::bezier::EaseType_EaseInOut);
static as::RegisterGlobalProperty s_DefaultBackRatio("math::bezier", "float DefaultBackRatio", &math::bezier::DefaultBackRatio);
static as::RegisterGlobalProperty s_DefaultElasticRatio("math::bezier", "float DefaultElasticRatio", &math::bezier::DefaultElasticRatio);
static as::RegisterGlobalProperty s_DefaultBounceNum("math::bezier", "int DefaultBounceNum", &math::bezier::DefaultBounceNum);
static as::RegisterObjectType s_TypeEasingParam("math::bezier", "EasingParam", sizeof(EasingParam), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_EasingParamConstruct("math::bezier", "EasingParam", asFUNCTION(ConstructEasingParam), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EasingParamConstruct2("math::bezier", "EasingParam", asFUNCTION(ConstructEasingParamCurve), "void f(int curve_type, int easing_type)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EasingParamConstruct3("math::bezier", "EasingParam", asFUNCTION(ConstructEasingParamValues), "void f(int curve_type, int easing_type, const array<as_f32>& easing_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EasingParamConstruct4("math::bezier", "EasingParam", asFUNCTION(ConstructEasingParamTimeRate), "void f(int curve_type, int easing_type, as_f32 time_rate, const array<as_f32>& easing_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EasingParamConstruct5("math::bezier", "EasingParam", asFUNCTION(ConstructEasingParamExt), "void f(int curve_type, int easing_type, const array<as_f32>& easing_param, as_f32 ext_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EasingParamConstruct6("math::bezier", "EasingParam", asFUNCTION(ConstructEasingParamTimeRateExt), "void f(int curve_type, int easing_type, as_f32 time_rate, const array<as_f32>& easing_param, as_f32 ext_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_EasingParamDestruct("math::bezier", "EasingParam", asFUNCTION(DestructEasingParam), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_EasingParam_opAssign("math::bezier", "EasingParam", asMETHODPR(EasingParam, operator=, (const EasingParam&), EasingParam&), "EasingParam &opAssign(const EasingParam &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_SetParam("math::bezier", "EasingParam", asMETHODPR(EasingParam, SetParam, (s32, s32), void), "void SetParam(int curve_type, int easing_type)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_SetParam2("math::bezier", "EasingParam", asMETHODPR(EasingParam, SetParam, (s32, s32, const CScriptArray*), void), "void SetParam(int curve_type, int easing_type, const array<as_f32>& easing_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_SetParam3("math::bezier", "EasingParam", asMETHODPR(EasingParam, SetParam, (s32, s32, f32, const CScriptArray*), void), "void SetParam(int curve_type, int easing_type, as_f32 time_rate, const array<as_f32>& easing_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_SetParam4("math::bezier", "EasingParam", asMETHODPR(EasingParam, SetParam, (s32, s32, const CScriptArray*, f32), void), "void SetParam(int curve_type, int easing_type, const array<as_f32>& easing_param, as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_SetParam5("math::bezier", "EasingParam", asMETHODPR(EasingParam, SetParam, (s32, s32, f32, const CScriptArray*, f32), void), "void SetParam(int curve_type, int easing_type, as_f32 time_rate, const array<as_f32>& easing_param, as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_SetExtParam("math::bezier", "EasingParam", asMETHODPR(EasingParam, SetExtParam, (f32), void), "void SetExtParam(as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_ClearExtParam("math::bezier", "EasingParam", asMETHODPR(EasingParam, ClearExtParam, (), void), "void ClearExtParam()", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_GetLength("math::bezier", "EasingParam", asMETHODPR(EasingParam, GetLength, () const, f32), "as_f32 GetLength() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_EnableTimeRate("math::bezier", "EasingParam", asMETHODPR(EasingParam, EnableTimeRate, (f32), void), "void EnableTimeRate(as_f32 time_rate)", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_DisableTimeRate("math::bezier", "EasingParam", asMETHODPR(EasingParam, DisableTimeRate, (), void), "void DisableTimeRate()", asCALL_THISCALL);
static as::RegisterObjectMethod s_EasingParam_GetTimeRate("math::bezier", "EasingParam", asMETHODPR(EasingParam, GetTimeRate, () const, f32), "as_f32 GetTimeRate() const", asCALL_THISCALL);
static as::RegisterObjectType s_TypeVec2EasingParam("math::bezier", "Vec2EasingParam", sizeof(EasingParam), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_Vec2EasingParamConstruct("math::bezier", "Vec2EasingParam", asFUNCTION(ConstructVec2EasingParam), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2EasingParamConstruct2("math::bezier", "Vec2EasingParam", asFUNCTION(ConstructVec2EasingParamCurve), "void f(int curve_type, int easing_type)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2EasingParamConstruct3("math::bezier", "Vec2EasingParam", asFUNCTION(ConstructVec2EasingParamValues), "void f(int curve_type, int easing_type, array<math::Vec2>& easing_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2EasingParamConstruct4("math::bezier", "Vec2EasingParam", asFUNCTION(ConstructVec2EasingParamTimeRate), "void f(int curve_type, int easing_type, as_f32 time_rate, array<math::Vec2>& easing_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2EasingParamConstruct5("math::bezier", "Vec2EasingParam", asFUNCTION(ConstructVec2EasingParamExt), "void f(int curve_type, int easing_type, array<math::Vec2>& easing_param, as_f32 ext_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2EasingParamConstruct6("math::bezier", "Vec2EasingParam", asFUNCTION(ConstructVec2EasingParamTimeRateExt), "void f(int curve_type, int easing_type, as_f32 time_rate, array<math::Vec2>& easing_param, as_f32 ext_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec2EasingParamDestruct("math::bezier", "Vec2EasingParam", asFUNCTION(DestructVec2EasingParam), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Vec2EasingParam_opAssign("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, operator=, (const EasingParam&), EasingParam&), "Vec2EasingParam &opAssign(const Vec2EasingParam &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_SetParam("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, SetParam, (s32, s32), void), "void SetParam(int curve_type, int easing_type)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_SetParam2("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, SetVec2Param, (s32, s32, const CScriptArray*), void), "void SetParam(int curve_type, int easing_type, const array<math::Vec2>& easing_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_SetParam3("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, SetVec2Param, (s32, s32, f32, const CScriptArray*), void), "void SetParam(int curve_type, int easing_type, as_f32 time_rate, const array<math::Vec2>& easing_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_SetParam4("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, SetVec2Param, (s32, s32, const CScriptArray*, f32), void), "void SetParam(int curve_type, int easing_type, const array<math::Vec2>& easing_param, as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_SetParam5("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, SetVec2Param, (s32, s32, f32, const CScriptArray*, f32), void), "void SetParam(int curve_type, int easing_type, as_f32 time_rate, const array<math::Vec2>& easing_param, as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_SetExtParam("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, SetExtParam, (f32), void), "void SetExtParam(as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_ClearExtParam("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, ClearExtParam, (), void), "void ClearExtParam()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_GetLength("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, GetLength, () const, f32), "as_f32 GetLength() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_EnableTimeRate("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, EnableTimeRate, (f32), void), "void EnableTimeRate(as_f32 time_rate)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_DisableTimeRate("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, DisableTimeRate, (), void), "void DisableTimeRate()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec2EasingParam_GetTimeRate("math::bezier", "Vec2EasingParam", asMETHODPR(EasingParam, GetTimeRate, () const, f32), "as_f32 GetTimeRate() const", asCALL_THISCALL);
static as::RegisterObjectType s_TypeVec3EasingParam("math::bezier", "Vec3EasingParam", sizeof(EasingParam), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_Vec3EasingParamConstruct("math::bezier", "Vec3EasingParam", asFUNCTION(ConstructVec3EasingParam), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3EasingParamConstruct2("math::bezier", "Vec3EasingParam", asFUNCTION(ConstructVec3EasingParamCurve), "void f(int curve_type, int easing_type)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3EasingParamConstruct3("math::bezier", "Vec3EasingParam", asFUNCTION(ConstructVec3EasingParamValues), "void f(int curve_type, int easing_type, array<math::Vec3>& easing_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3EasingParamConstruct4("math::bezier", "Vec3EasingParam", asFUNCTION(ConstructVec3EasingParamTimeRate), "void f(int curve_type, int easing_type, as_f32 time_rate, array<math::Vec3>& easing_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3EasingParamConstruct5("math::bezier", "Vec3EasingParam", asFUNCTION(ConstructVec3EasingParamExt), "void f(int curve_type, int easing_type, array<math::Vec3>& easing_param, as_f32 ext_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3EasingParamConstruct6("math::bezier", "Vec3EasingParam", asFUNCTION(ConstructVec3EasingParamTimeRateExt), "void f(int curve_type, int easing_type, as_f32 time_rate, array<math::Vec3>& easing_param, as_f32 ext_param)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Vec3EasingParamDestruct("math::bezier", "Vec3EasingParam", asFUNCTION(DestructVec3EasingParam), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Vec3EasingParam_opAssign("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, operator=, (const EasingParam&), EasingParam&), "Vec3EasingParam &opAssign(const Vec3EasingParam &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_SetParam("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, SetParam, (s32, s32), void), "void SetParam(int curve_type, int easing_type)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_SetParam2("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, SetVec3Param, (s32, s32, const CScriptArray*), void), "void SetParam(int curve_type, int easing_type, const array<math::Vec3>& easing_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_SetParam3("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, SetVec3Param, (s32, s32, f32, const CScriptArray*), void), "void SetParam(int curve_type, int easing_type, as_f32 time_rate, const array<math::Vec3>& easing_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_SetParam4("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, SetVec3Param, (s32, s32, const CScriptArray*, f32), void), "void SetParam(int curve_type, int easing_type, const array<math::Vec3>& easing_param, as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_SetParam5("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, SetVec3Param, (s32, s32, f32, const CScriptArray*, f32), void), "void SetParam(int curve_type, int easing_type, as_f32 time_rate, const array<math::Vec3>& easing_param, as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_SetExtParam("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, SetExtParam, (f32), void), "void SetExtParam(as_f32 ext_param)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_ClearExtParam("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, ClearExtParam, (), void), "void ClearExtParam()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_GetLength("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, GetLength, () const, f32), "as_f32 GetLength() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_EnableTimeRate("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, EnableTimeRate, (f32), void), "void EnableTimeRate(as_f32 time_rate)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_DisableTimeRate("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, DisableTimeRate, (), void), "void DisableTimeRate()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Vec3EasingParam_GetTimeRate("math::bezier", "Vec3EasingParam", asMETHODPR(EasingParam, GetTimeRate, () const, f32), "as_f32 GetTimeRate() const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_Curve("math::bezier", asFUNCTIONPR(::Curve, (f32, f32, const math::bezier::EasingParam&), f32), "as_f32 Curve(as_f32 time, as_f32 time_s, const math::bezier::EasingParam& p)");
static as::RegisterGlobalFunction s_Curve2("math::bezier", asFUNCTIONPR(::Curve, (f32, f32, const CScriptArray&), f32), "as_f32 Curve(as_f32 time, as_f32 time_s, const array<math::bezier::EasingParam>& p_list)");
static as::RegisterGlobalFunction s_CurveLoop("math::bezier", asFUNCTIONPR(::CurveLoop, (f32, f32, const math::bezier::EasingParam&), f32), "as_f32 CurveLoop(as_f32 time, as_f32 time_s, const math::bezier::EasingParam& p)");
static as::RegisterGlobalFunction s_CurveLoop2("math::bezier", asFUNCTIONPR(::CurveLoop, (f32, f32, const CScriptArray&), f32), "as_f32 CurveLoop(as_f32 time, as_f32 time_s, const array<math::bezier::EasingParam>& p_list)");
static as::RegisterGlobalFunction s_CurveLength("math::bezier", asFUNCTIONPR(::CurveLength, (const math::bezier::EasingParam&), f32), "as_f32 CurveLength(const math::bezier::EasingParam& p)");
static as::RegisterGlobalFunction s_CurveLength2("math::bezier", asFUNCTIONPR(::CurveLength, (const CScriptArray&), f32), "as_f32 CurveLength(const array<math::bezier::EasingParam>& p_list)");
static as::RegisterGlobalFunction s_CurveLoopLength("math::bezier", asFUNCTIONPR(::CurveLoopLength, (const math::bezier::EasingParam&), f32), "as_f32 CurveLoopLength(const math::bezier::EasingParam& p)");
static as::RegisterGlobalFunction s_CurveLoopLength2("math::bezier", asFUNCTIONPR(::CurveLoopLength, (const CScriptArray&), f32), "as_f32 CurveLoopLength(const array<math::bezier::EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Linear2("math::bezier", asFUNCTIONPR(::Linear, (f32, f32, const CScriptArray&), f32), "as_f32 Linear(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_LoopLinear("math::bezier", asFUNCTIONPR(::LoopLinear, (f32, f32, const CScriptArray&), f32), "as_f32 LoopLinear(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_Quadratic("math::bezier", asFUNCTIONPR(::Quadratic, (f32, f32, const CScriptArray&), f32), "as_f32 Quadratic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInQuadratic("math::bezier", asFUNCTIONPR(::EaseInQuadratic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInQuadratic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseOutQuadratic("math::bezier", asFUNCTIONPR(::EaseOutQuadratic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseOutQuadratic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutQuadratic("math::bezier", asFUNCTIONPR(::EaseInOutQuadratic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutQuadratic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutLoopQuadratic("math::bezier", asFUNCTIONPR(::EaseInOutLoopQuadratic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutLoopQuadratic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_Cubic("math::bezier", asFUNCTIONPR(::Cubic, (f32, f32, const CScriptArray&), f32), "as_f32 Cubic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInCubic("math::bezier", asFUNCTIONPR(::EaseInCubic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInCubic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseOutCubic("math::bezier", asFUNCTIONPR(::EaseOutCubic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseOutCubic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutCubic("math::bezier", asFUNCTIONPR(::EaseInOutCubic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutCubic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutLoopCubic("math::bezier", asFUNCTIONPR(::EaseInOutLoopCubic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutLoopCubic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_Quartic("math::bezier", asFUNCTIONPR(::Quartic, (f32, f32, const CScriptArray&), f32), "as_f32 Quartic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInQuartic("math::bezier", asFUNCTIONPR(::EaseInQuartic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInQuartic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseOutQuartic("math::bezier", asFUNCTIONPR(::EaseOutQuartic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseOutQuartic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutQuartic("math::bezier", asFUNCTIONPR(::EaseInOutQuartic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutQuartic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutLoopQuartic("math::bezier", asFUNCTIONPR(::EaseInOutLoopQuartic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutLoopQuartic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_Quintic("math::bezier", asFUNCTIONPR(::Quintic, (f32, f32, const CScriptArray&), f32), "as_f32 Quintic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInQuintic("math::bezier", asFUNCTIONPR(::EaseInQuintic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInQuintic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseOutQuintic("math::bezier", asFUNCTIONPR(::EaseOutQuintic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseOutQuintic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutQuintic("math::bezier", asFUNCTIONPR(::EaseInOutQuintic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutQuintic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutLoopQuintic("math::bezier", asFUNCTIONPR(::EaseInOutLoopQuintic, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutLoopQuintic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_Sine("math::bezier", asFUNCTIONPR(::Sine, (f32, f32, const CScriptArray&), f32), "as_f32 Sine(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInSine("math::bezier", asFUNCTIONPR(::EaseInSine, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInSine(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseOutSine("math::bezier", asFUNCTIONPR(::EaseOutSine, (f32, f32, const CScriptArray&), f32), "as_f32 EaseOutSine(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutSine("math::bezier", asFUNCTIONPR(::EaseInOutSine, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutSine(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutLoopSine("math::bezier", asFUNCTIONPR(::EaseInOutLoopSine, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutLoopSine(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_Exponential("math::bezier", asFUNCTIONPR(::Exponential, (f32, f32, const CScriptArray&), f32), "as_f32 Exponential(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInExponential("math::bezier", asFUNCTIONPR(::EaseInExponential, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInExponential(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseOutExponential("math::bezier", asFUNCTIONPR(::EaseOutExponential, (f32, f32, const CScriptArray&), f32), "as_f32 EaseOutExponential(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutExponential("math::bezier", asFUNCTIONPR(::EaseInOutExponential, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutExponential(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutLoopExponential("math::bezier", asFUNCTIONPR(::EaseInOutLoopExponential, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutLoopExponential(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_Circular("math::bezier", asFUNCTIONPR(::Circular, (f32, f32, const CScriptArray&), f32), "as_f32 Circular(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInCircular("math::bezier", asFUNCTIONPR(::EaseInCircular, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInCircular(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseOutCircular("math::bezier", asFUNCTIONPR(::EaseOutCircular, (f32, f32, const CScriptArray&), f32), "as_f32 EaseOutCircular(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutCircular("math::bezier", asFUNCTIONPR(::EaseInOutCircular, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutCircular(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_EaseInOutLoopCircular("math::bezier", asFUNCTIONPR(::EaseInOutLoopCircular, (f32, f32, const CScriptArray&), f32), "as_f32 EaseInOutLoopCircular(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0))");
static as::RegisterGlobalFunction s_Back("math::bezier", asFUNCTIONPR(::Back, (f32, f32, const CScriptArray&, f32), f32), "as_f32 Back(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_EaseInBack("math::bezier", asFUNCTIONPR(::EaseInBack, (f32, f32, const CScriptArray&, f32), f32), "as_f32 EaseInBack(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_EaseOutBack("math::bezier", asFUNCTIONPR(::EaseOutBack, (f32, f32, const CScriptArray&, f32), f32), "as_f32 EaseOutBack(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_EaseInOutBack("math::bezier", asFUNCTIONPR(::EaseInOutBack, (f32, f32, const CScriptArray&, f32), f32), "as_f32 EaseInOutBack(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_EaseInOutLoopBack("math::bezier", asFUNCTIONPR(::EaseInOutLoopBack, (f32, f32, const CScriptArray&, f32), f32), "as_f32 EaseInOutLoopBack(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Elastic("math::bezier", asFUNCTIONPR(::Elastic, (f32, f32, const CScriptArray&, f32), f32), "as_f32 Elastic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 elastic_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_EaseInElastic("math::bezier", asFUNCTIONPR(::EaseInElastic, (f32, f32, const CScriptArray&, f32), f32), "as_f32 EaseInElastic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 elastic_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_EaseOutElastic("math::bezier", asFUNCTIONPR(::EaseOutElastic, (f32, f32, const CScriptArray&, f32), f32), "as_f32 EaseOutElastic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 elastic_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_EaseInOutElastic("math::bezier", asFUNCTIONPR(::EaseInOutElastic, (f32, f32, const CScriptArray&, f32), f32), "as_f32 EaseInOutElastic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 elastic_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_EaseInOutLoopElastic("math::bezier", asFUNCTIONPR(::EaseInOutLoopElastic, (f32, f32, const CScriptArray&, f32), f32), "as_f32 EaseInOutLoopElastic(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_f32 elastic_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Bounce("math::bezier", asFUNCTIONPR(::Bounce, (f32, f32, const CScriptArray&, s32), f32), "as_f32 Bounce(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_EaseInBounce("math::bezier", asFUNCTIONPR(::EaseInBounce, (f32, f32, const CScriptArray&, s32), f32), "as_f32 EaseInBounce(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_EaseOutBounce("math::bezier", asFUNCTIONPR(::EaseOutBounce, (f32, f32, const CScriptArray&, s32), f32), "as_f32 EaseOutBounce(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_EaseInOutBounce("math::bezier", asFUNCTIONPR(::EaseInOutBounce, (f32, f32, const CScriptArray&, s32), f32), "as_f32 EaseInOutBounce(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_EaseInOutLoopBounce("math::bezier", asFUNCTIONPR(::EaseInOutLoopBounce, (f32, f32, const CScriptArray&, s32), f32), "as_f32 EaseInOutLoopBounce(as_f32 time, as_f32 time_s, const array<as_f32>& arg = array<as_f32>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec2Curve("math::bezier", asFUNCTIONPR(::Vec2Curve, (f32, f32, const math::bezier::EasingParam&), math::Vec2), "math::Vec2 Vec2Curve(as_f32 time, as_f32 time_s, const math::bezier::Vec2EasingParam& p)");
static as::RegisterGlobalFunction s_Vec2Curve2("math::bezier", asFUNCTIONPR(::Vec2Curve, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Curve(as_f32 time, as_f32 time_s, const array<math::bezier::Vec2EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Vec2CurveLoop("math::bezier", asFUNCTIONPR(::Vec2CurveLoop, (f32, f32, const math::bezier::EasingParam&), math::Vec2), "math::Vec2 Vec2CurveLoop(as_f32 time, as_f32 time_s, const math::bezier::Vec2EasingParam& p)");
static as::RegisterGlobalFunction s_Vec2CurveLoop2("math::bezier", asFUNCTIONPR(::Vec2CurveLoop, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2CurveLoop(as_f32 time, as_f32 time_s, const array<math::bezier::Vec2EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Vec2CurveLength("math::bezier", asFUNCTIONPR(::Vec2CurveLength, (const math::bezier::EasingParam&), f32), "math::Vec2 Vec2CurveLength(const math::bezier::Vec2EasingParam& p)");
static as::RegisterGlobalFunction s_Vec2CurveLength2("math::bezier", asFUNCTIONPR(::Vec2CurveLength, (const CScriptArray&), f32), "math::Vec2 Vec2CurveLength(const array<math::bezier::Vec2EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Vec2CurveLoopLength("math::bezier", asFUNCTIONPR(::Vec2CurveLoopLength, (const math::bezier::EasingParam&), f32), "math::Vec2 Vec2CurveLoopLength(const math::bezier::Vec2EasingParam& p)");
static as::RegisterGlobalFunction s_Vec2CurveLoopLength2("math::bezier", asFUNCTIONPR(::Vec2CurveLoopLength, (const CScriptArray&), f32), "math::Vec2 Vec2CurveLoopLength(const array<math::bezier::Vec2EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Vec2Linear("math::bezier", asFUNCTIONPR(::Vec2Linear, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Linear(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2LoopLinear("math::bezier", asFUNCTIONPR(::Vec2LoopLinear, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2LoopLinear(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2Quadratic("math::bezier", asFUNCTIONPR(::Vec2Quadratic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Quadratic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInQuadratic("math::bezier", asFUNCTIONPR(::Vec2EaseInQuadratic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInQuadratic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseOutQuadratic("math::bezier", asFUNCTIONPR(::Vec2EaseOutQuadratic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseOutQuadratic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutQuadratic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutQuadratic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutQuadratic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopQuadratic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopQuadratic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutLoopQuadratic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2Cubic("math::bezier", asFUNCTIONPR(::Vec2Cubic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Cubic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInCubic("math::bezier", asFUNCTIONPR(::Vec2EaseInCubic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInCubic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseOutCubic("math::bezier", asFUNCTIONPR(::Vec2EaseOutCubic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseOutCubic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutCubic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutCubic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutCubic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopCubic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopCubic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutLoopCubic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2Quartic("math::bezier", asFUNCTIONPR(::Vec2Quartic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Quartic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInQuartic("math::bezier", asFUNCTIONPR(::Vec2EaseInQuartic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInQuartic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseOutQuartic("math::bezier", asFUNCTIONPR(::Vec2EaseOutQuartic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseOutQuartic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutQuartic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutQuartic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutQuartic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopQuartic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopQuartic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutLoopQuartic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2Quintic("math::bezier", asFUNCTIONPR(::Vec2Quintic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Quintic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInQuintic("math::bezier", asFUNCTIONPR(::Vec2EaseInQuintic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInQuintic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseOutQuintic("math::bezier", asFUNCTIONPR(::Vec2EaseOutQuintic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseOutQuintic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutQuintic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutQuintic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutQuintic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopQuintic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopQuintic, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutLoopQuintic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2Sine("math::bezier", asFUNCTIONPR(::Vec2Sine, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Sine(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInSine("math::bezier", asFUNCTIONPR(::Vec2EaseInSine, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInSine(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseOutSine("math::bezier", asFUNCTIONPR(::Vec2EaseOutSine, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseOutSine(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutSine("math::bezier", asFUNCTIONPR(::Vec2EaseInOutSine, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutSine(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopSine("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopSine, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutLoopSine(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2Exponential("math::bezier", asFUNCTIONPR(::Vec2Exponential, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Exponential(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInExponential("math::bezier", asFUNCTIONPR(::Vec2EaseInExponential, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInExponential(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseOutExponential("math::bezier", asFUNCTIONPR(::Vec2EaseOutExponential, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseOutExponential(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutExponential("math::bezier", asFUNCTIONPR(::Vec2EaseInOutExponential, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutExponential(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopExponential("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopExponential, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutLoopExponential(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2Circular("math::bezier", asFUNCTIONPR(::Vec2Circular, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2Circular(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInCircular("math::bezier", asFUNCTIONPR(::Vec2EaseInCircular, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInCircular(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseOutCircular("math::bezier", asFUNCTIONPR(::Vec2EaseOutCircular, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseOutCircular(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutCircular("math::bezier", asFUNCTIONPR(::Vec2EaseInOutCircular, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutCircular(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopCircular("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopCircular, (f32, f32, const CScriptArray&), math::Vec2), "math::Vec2 Vec2EaseInOutLoopCircular(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0))");
static as::RegisterGlobalFunction s_Vec2Back("math::bezier", asFUNCTIONPR(::Vec2Back, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2Back(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec2EaseInBack("math::bezier", asFUNCTIONPR(::Vec2EaseInBack, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2EaseInBack(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec2EaseOutBack("math::bezier", asFUNCTIONPR(::Vec2EaseOutBack, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2EaseOutBack(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec2EaseInOutBack("math::bezier", asFUNCTIONPR(::Vec2EaseInOutBack, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2EaseInOutBack(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopBack("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopBack, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2EaseInOutLoopBack(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec2Elastic("math::bezier", asFUNCTIONPR(::Vec2Elastic, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2Elastic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec2EaseInElastic("math::bezier", asFUNCTIONPR(::Vec2EaseInElastic, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2EaseInElastic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec2EaseOutElastic("math::bezier", asFUNCTIONPR(::Vec2EaseOutElastic, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2EaseOutElastic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec2EaseInOutElastic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutElastic, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2EaseInOutElastic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopElastic("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopElastic, (f32, f32, const CScriptArray&, f32), math::Vec2), "math::Vec2 Vec2EaseInOutLoopElastic(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec2Bounce("math::bezier", asFUNCTIONPR(::Vec2Bounce, (f32, f32, const CScriptArray&, s32), math::Vec2), "math::Vec2 Vec2Bounce(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec2EaseInBounce("math::bezier", asFUNCTIONPR(::Vec2EaseInBounce, (f32, f32, const CScriptArray&, s32), math::Vec2), "math::Vec2 Vec2EaseInBounce(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec2EaseOutBounce("math::bezier", asFUNCTIONPR(::Vec2EaseOutBounce, (f32, f32, const CScriptArray&, s32), math::Vec2), "math::Vec2 Vec2EaseOutBounce(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec2EaseInOutBounce("math::bezier", asFUNCTIONPR(::Vec2EaseInOutBounce, (f32, f32, const CScriptArray&, s32), math::Vec2), "math::Vec2 Vec2EaseInOutBounce(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec2EaseInOutLoopBounce("math::bezier", asFUNCTIONPR(::Vec2EaseInOutLoopBounce, (f32, f32, const CScriptArray&, s32), math::Vec2), "math::Vec2 Vec2EaseInOutLoopBounce(as_f32 time, as_f32 time_s, const array<math::Vec2>& arg = array<math::Vec2>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec3Curve("math::bezier", asFUNCTIONPR(::Vec3Curve, (f32, f32, const math::bezier::EasingParam&), math::Vec3), "math::Vec3 Vec3Curve(as_f32 time, as_f32 time_s, const math::bezier::Vec3EasingParam& p)");
static as::RegisterGlobalFunction s_Vec3Curve2("math::bezier", asFUNCTIONPR(::Vec3Curve, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Curve(as_f32 time, as_f32 time_s, const array<math::bezier::Vec3EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Vec3CurveLoop("math::bezier", asFUNCTIONPR(::Vec3CurveLoop, (f32, f32, const math::bezier::EasingParam&), math::Vec3), "math::Vec3 Vec3CurveLoop(as_f32 time, as_f32 time_s, const math::bezier::Vec3EasingParam& p)");
static as::RegisterGlobalFunction s_Vec3CurveLoop2("math::bezier", asFUNCTIONPR(::Vec3CurveLoop, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3CurveLoop(as_f32 time, as_f32 time_s, const array<math::bezier::Vec3EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Vec3CurveLength("math::bezier", asFUNCTIONPR(::Vec3CurveLength, (const math::bezier::EasingParam&), f32), "math::Vec3 Vec3CurveLength(const math::bezier::Vec3EasingParam& p)");
static as::RegisterGlobalFunction s_Vec3CurveLength2("math::bezier", asFUNCTIONPR(::Vec3CurveLength, (const CScriptArray&), f32), "math::Vec3 Vec3CurveLength(const array<math::bezier::Vec3EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Vec3CurveLoopLength("math::bezier", asFUNCTIONPR(::Vec3CurveLoopLength, (const math::bezier::EasingParam&), f32), "math::Vec3 Vec3CurveLoopLength(const math::bezier::Vec3EasingParam& p)");
static as::RegisterGlobalFunction s_Vec3CurveLoopLength2("math::bezier", asFUNCTIONPR(::Vec3CurveLoopLength, (const CScriptArray&), f32), "math::Vec3 Vec3CurveLoopLength(const array<math::bezier::Vec3EasingParam>& p_list)");
static as::RegisterGlobalFunction s_Vec3Linear("math::bezier", asFUNCTIONPR(::Vec3Linear, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Linear(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3LoopLinear("math::bezier", asFUNCTIONPR(::Vec3LoopLinear, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3LoopLinear(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3Quadratic("math::bezier", asFUNCTIONPR(::Vec3Quadratic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Quadratic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInQuadratic("math::bezier", asFUNCTIONPR(::Vec3EaseInQuadratic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInQuadratic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseOutQuadratic("math::bezier", asFUNCTIONPR(::Vec3EaseOutQuadratic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseOutQuadratic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutQuadratic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutQuadratic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutQuadratic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopQuadratic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopQuadratic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutLoopQuadratic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3Cubic("math::bezier", asFUNCTIONPR(::Vec3Cubic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Cubic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInCubic("math::bezier", asFUNCTIONPR(::Vec3EaseInCubic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInCubic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseOutCubic("math::bezier", asFUNCTIONPR(::Vec3EaseOutCubic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseOutCubic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutCubic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutCubic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutCubic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopCubic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopCubic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutLoopCubic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3Quartic("math::bezier", asFUNCTIONPR(::Vec3Quartic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Quartic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInQuartic("math::bezier", asFUNCTIONPR(::Vec3EaseInQuartic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInQuartic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseOutQuartic("math::bezier", asFUNCTIONPR(::Vec3EaseOutQuartic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseOutQuartic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutQuartic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutQuartic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutQuartic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopQuartic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopQuartic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutLoopQuartic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3Quintic("math::bezier", asFUNCTIONPR(::Vec3Quintic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Quintic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInQuintic("math::bezier", asFUNCTIONPR(::Vec3EaseInQuintic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInQuintic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseOutQuintic("math::bezier", asFUNCTIONPR(::Vec3EaseOutQuintic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseOutQuintic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutQuintic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutQuintic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutQuintic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopQuintic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopQuintic, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutLoopQuintic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3Sine("math::bezier", asFUNCTIONPR(::Vec3Sine, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Sine(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInSine("math::bezier", asFUNCTIONPR(::Vec3EaseInSine, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInSine(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseOutSine("math::bezier", asFUNCTIONPR(::Vec3EaseOutSine, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseOutSine(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutSine("math::bezier", asFUNCTIONPR(::Vec3EaseInOutSine, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutSine(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopSine("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopSine, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutLoopSine(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3Exponential("math::bezier", asFUNCTIONPR(::Vec3Exponential, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Exponential(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInExponential("math::bezier", asFUNCTIONPR(::Vec3EaseInExponential, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInExponential(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseOutExponential("math::bezier", asFUNCTIONPR(::Vec3EaseOutExponential, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseOutExponential(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutExponential("math::bezier", asFUNCTIONPR(::Vec3EaseInOutExponential, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutExponential(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopExponential("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopExponential, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutLoopExponential(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3Circular("math::bezier", asFUNCTIONPR(::Vec3Circular, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3Circular(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInCircular("math::bezier", asFUNCTIONPR(::Vec3EaseInCircular, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInCircular(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseOutCircular("math::bezier", asFUNCTIONPR(::Vec3EaseOutCircular, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseOutCircular(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutCircular("math::bezier", asFUNCTIONPR(::Vec3EaseInOutCircular, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutCircular(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopCircular("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopCircular, (f32, f32, const CScriptArray&), math::Vec3), "math::Vec3 Vec3EaseInOutLoopCircular(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0))");
static as::RegisterGlobalFunction s_Vec3Back("math::bezier", asFUNCTIONPR(::Vec3Back, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3Back(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec3EaseInBack("math::bezier", asFUNCTIONPR(::Vec3EaseInBack, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3EaseInBack(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec3EaseOutBack("math::bezier", asFUNCTIONPR(::Vec3EaseOutBack, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3EaseOutBack(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec3EaseInOutBack("math::bezier", asFUNCTIONPR(::Vec3EaseInOutBack, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3EaseInOutBack(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopBack("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopBack, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3EaseInOutLoopBack(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultBackRatio)");
static as::RegisterGlobalFunction s_Vec3Elastic("math::bezier", asFUNCTIONPR(::Vec3Elastic, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3Elastic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec3EaseInElastic("math::bezier", asFUNCTIONPR(::Vec3EaseInElastic, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3EaseInElastic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec3EaseOutElastic("math::bezier", asFUNCTIONPR(::Vec3EaseOutElastic, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3EaseOutElastic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec3EaseInOutElastic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutElastic, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3EaseInOutElastic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopElastic("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopElastic, (f32, f32, const CScriptArray&, f32), math::Vec3), "math::Vec3 Vec3EaseInOutLoopElastic(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_f32 back_ratio = DefaultElasticRatio)");
static as::RegisterGlobalFunction s_Vec3Bounce("math::bezier", asFUNCTIONPR(::Vec3Bounce, (f32, f32, const CScriptArray&, s32), math::Vec3), "math::Vec3 Vec3Bounce(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec3EaseInBounce("math::bezier", asFUNCTIONPR(::Vec3EaseInBounce, (f32, f32, const CScriptArray&, s32), math::Vec3), "math::Vec3 Vec3EaseInBounce(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec3EaseOutBounce("math::bezier", asFUNCTIONPR(::Vec3EaseOutBounce, (f32, f32, const CScriptArray&, s32), math::Vec3), "math::Vec3 Vec3EaseOutBounce(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec3EaseInOutBounce("math::bezier", asFUNCTIONPR(::Vec3EaseInOutBounce, (f32, f32, const CScriptArray&, s32), math::Vec3), "math::Vec3 Vec3EaseInOutBounce(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_s32 bounce_num = DefaultBounceNum)");
static as::RegisterGlobalFunction s_Vec3EaseInOutLoopBounce("math::bezier", asFUNCTIONPR(::Vec3EaseInOutLoopBounce, (f32, f32, const CScriptArray&, s32), math::Vec3), "math::Vec3 Vec3EaseInOutLoopBounce(as_f32 time, as_f32 time_s, const array<math::Vec3>& arg = array<math::Vec3>(0), as_s32 bounce_num = DefaultBounceNum)");
