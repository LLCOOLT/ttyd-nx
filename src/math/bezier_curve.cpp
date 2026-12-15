// The easing curves of math::bezier: Curve, Vec2Curve, Vec3Curve and their array versions, and
// the defaults of the Back, Elastic and Bounce curves.
//
// One template evaluates a curve for f32, Vec2 and Vec3 control values. Every curve type is a
// Bezier-like blend of the start value, the end value and one or more control values, computed
// relative to the start; the result is divided by the curve's length, so that a curve over the
// default values 0 and 1 (or the zero vector and the unit X vector) is its own rate.

#include <cmath>

#include "math/bezier.h"

namespace math {
namespace bezier {

const f32 DefaultBackRatio = 2.0f;
const f32 DefaultElasticRatio = 4.0f;
const s32 DefaultBounceNum = 4;

// The polynomial curves: Bezier curves of degree 2 to 5 from `p0` to the last argument after it,
// with the control values after that. Relative to `p0`.
template <typename T>
T Quadratic(f32 t, T p0, T p2, T p1) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f32 u = 1.0f - t;
    return d1 * (t * (u * 2)) + d2 * (t * t);
}

template <typename T>
T Cubic(f32 t, T p0, T p3, T p1, T p2) {
    T d3 = p3 - p0;
    T d1 = p1 - p0;
    T d2 = p2 - p0;
    f32 u = 1.0f - t;
    return d1 * (3 * u * u * t) + d2 * (3 * u * t * t) + d3 * (t * t * t);
}

template <typename T>
T Quartic(f32 t, T p0, T p4, T p1, T p2, T p3) {
    T d4 = p4 - p0;
    T d1 = p1 - p0;
    T d2 = p2 - p0;
    T d3 = p3 - p0;
    f32 u = 1.0f - t;
    f32 t2 = t * t;
    f32 u2 = u * u;
    return d1 * (4 * u2 * u * t) + d2 * (6 * u2 * t2) + d3 * (4 * u * t * t2) + d4 * (t2 * t2);
}

// 0x710027eab0 (Vec2)
template <typename T>
T Quintic(f32 t, T p0, T p5, T p1, T p2, T p3, T p4) {
    T d5 = p5 - p0;
    T d1 = p1 - p0;
    T d2 = p2 - p0;
    T d3 = p3 - p0;
    T d4 = p4 - p0;
    f32 u = 1.0f - t;
    f32 t2 = t * t;
    f32 u2 = u * u;
    return d1 * (5 * u2 * u2 * t) + (10 * u2 * u * t2) * d2 + d3 * (10 * u2 * t * t2) + d4 * (5 * u * t2 * t2) +
           (t * t2 * t2) * d5;
}

// The other curves blend the start, one control value `p1` and the end `p2`.
// 0x710027eee0 (Vec2)
template <typename T>
T Sine(f32 t, T p0, T p2, T p1) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f32 cos;
    f32 sin;
    if (t == 0.0f) {
        sin = 0.0f;
        cos = 1.0f;
    } else if (t == 1.0f) {
        sin = 1.0f;
        cos = 0.0f;
    } else {
        sin = std::sin(t * M_PI_2);
        cos = std::cos(t * M_PI_2);
    }
    return d1 * (cos + sin - 1.0f) + d2 * (1.0f - cos);
}

template <typename T>
T Exponential(f32 t, T p0, T p2, T p1) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f64 u = 1.0 - t;
    f32 in = (t == 0.0f ? 0.0009765625 : std::exp2(u * -10.0)) - u * 0.0009765625;
    f32 out = (t == 1.0f ? 0.0009765625 : std::exp2(t * -10.0)) - t * 0.0009765625;
    return d1 * (1.0f - out - in) + d2 * in;
}

template <typename T>
T Circular(f32 t, T p0, T p2, T p1) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f64 x = t;
    f64 xm1 = x - 1.0;
    f32 in = std::sqrt(1.0 - x * x);
    f32 out = std::sqrt(1.0 - xm1 * xm1);
    return d1 * (in + out - 1.0f) - d2 * (in - 1.0f);
}

// `ratio`: how far the curve swings back.
// 0x710027fb40 (Vec2)
template <typename T>
T Back(f32 t, T p0, T p2, T p1, f32 ratio) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    return (d1 * ((1.0f - t) * ratio - t * 3 + 3) + d2 * (t * (t + (t - 1.0f) * ratio))) * t;
}

// `ratio` (clamped to 2..4): the frequency of the oscillation.
template <typename T>
T Elastic(f32 t, T p0, T p2, T p1, f32 ratio) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f32 frequency = std::fmin(std::fmax(ratio, 2.0f), 4.0f) * 6.25f;
    f32 scale = 1.0f / frequency;
    f32 in;
    f32 out;
    if (t == 0.0f) {
        in = 0.0f;
        out = -frequency;
    } else if (t == 1.0f) {
        in = frequency;
        out = 0.0f;
    } else {
        f64 x = t;
        f64 omega = frequency;
        f64 xm1 = x - 1.0;
        in = std::sin(xm1 * omega) * x / xm1;
        out = std::sin(x * omega) * (1.0 - 1.0 / x);
    }
    return d1 * ((out - in) * scale + 1.0f) + d2 * (in * scale);
}

// The bounce from 0 to 1 that ends on the ground: after 2 bounces for a `count` below 3, after 3
// for 3, after 4 otherwise.
f32 BounceOut(f32 t, s32 count) {
    if (count < 3) {
        t *= 8.0f / 11.0f;
    } else if (count == 3) {
        t *= 10.0f / 11.0f;
    }
    if (t < 1.0f / 2.75f) {
        return 7.5625f * t * t;
    }
    if (t < 2.0f / 2.75f) {
        t -= 1.5f / 2.75f;
        return 7.5625f * t * t + 0.75f;
    }
    if (t < 2.5f / 2.75f) {
        t -= 2.25f / 2.75f;
        return 7.5625f * t * t + 0.9375f;
    }
    t -= 2.625f / 2.75f;
    return 7.5625f * t * t + 0.984375f;
}

inline f32 BounceIn(f32 t, s32 count) { return 1.0f - BounceOut(1.0f - t, count); }

template <typename T>
T Bounce(f32 t, T p0, T p2, T p1, s32 count) {
    f32 out = BounceOut(t, count);
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f32 in = BounceIn(t, count);
    return d1 * (out - in) + d2 * in;
}

// Each curve eased in (the control values at the start), eased out (at the end), and eased in
// over the first half and out over the second, through the midpoint. Relative to `start`, apart
// from the second half of EaseInOut, which adds the midpoint.
template <typename T>
T QuadraticEaseIn(f32 t, T start, T end) {
    return Quadratic(t, start, end, start);
}
template <typename T>
T QuadraticEaseOut(f32 t, T start, T end) {
    return Quadratic(t, start, end, end);
}
// 0x710027e140 (Vec2)
template <typename T>
T QuadraticEaseInOut(f32 t, T start, T end) {
    T s = start;   // both read before the halves are taken
    T e = end;
    T mid = s * 0.5f + e * 0.5f;
    if (t < 0.5f) {
        return QuadraticEaseIn(t * 2, start, mid);
    }
    return mid + QuadraticEaseOut((t - 0.5f) * 2, mid, end);
}

template <typename T>
T CubicEaseIn(f32 t, T start, T end) {
    return Cubic(t, start, end, start, start);
}
template <typename T>
T CubicEaseOut(f32 t, T start, T end) {
    return Cubic(t, start, end, end, end);
}
// 0x710027e2e0 (Vec2)
template <typename T>
T CubicEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return CubicEaseIn(t * 2, start, mid);
    }
    return mid + CubicEaseOut((t - 0.5f) * 2, mid, end);
}

// 0x710027e460 (Vec2)
template <typename T>
T QuarticEaseIn(f32 t, T start, T end) {
    return Quartic(t, start, end, start, start, start);
}
// 0x710027e500 (Vec2)
template <typename T>
T QuarticEaseOut(f32 t, T start, T end) {
    return Quartic(t, start, end, end, end, end);
}
// 0x710027e590 (Vec2)
template <typename T>
T QuarticEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return QuarticEaseIn(t * 2, start, mid);
    }
    return mid + QuarticEaseOut((t - 0.5f) * 2, mid, end);
}

// 0x710027e7a0 (Vec2)
template <typename T>
T QuinticEaseIn(f32 t, T start, T end) {
    return Quintic(t, start, end, start, start, start, start);
}
// 0x710027e860 (Vec2)
template <typename T>
T QuinticEaseOut(f32 t, T start, T end) {
    return Quintic(t, start, end, end, end, end, end);
}
// 0x710027e910 (Vec2)
template <typename T>
T QuinticEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return QuinticEaseIn(t * 2, start, mid);
    }
    return mid + QuinticEaseOut((t - 0.5f) * 2, mid, end);
}

// 0x710027eb90 (Vec2)
template <typename T>
T SineEaseIn(f32 t, T start, T end) {
    return Sine(t, start, end, start);
}
// 0x710027ec70 (Vec2)
template <typename T>
T SineEaseOut(f32 t, T start, T end) {
    return Sine(t, start, end, end);
}
template <typename T>
T SineEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return SineEaseIn(t * 2, start, mid);
    }
    return mid + SineEaseOut((t - 0.5f) * 2, mid, end);
}

template <typename T>
T ExponentialEaseIn(f32 t, T start, T end) {
    return Exponential(t, start, end, start);
}
template <typename T>
T ExponentialEaseOut(f32 t, T start, T end) {
    return Exponential(t, start, end, end);
}
template <typename T>
T ExponentialEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return ExponentialEaseIn(t * 2, start, mid);
    }
    return mid + ExponentialEaseOut((t - 0.5f) * 2, mid, end);
}

// 0x710027f470 (Vec2)
template <typename T>
T CircularEaseIn(f32 t, T start, T end) {
    return Circular(t, start, end, start);
}
template <typename T>
T CircularEaseOut(f32 t, T start, T end) {
    return Circular(t, start, end, end);
}
// 0x710027f680 (Vec2)
template <typename T>
T CircularEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return CircularEaseIn(t * 2, start, mid);
    }
    return mid + CircularEaseOut((t - 0.5f) * 2, mid, end);
}

// 0x710027f9d0 (Vec2)
template <typename T>
T BackEaseIn(f32 t, T start, T end, f32 ratio) {
    return Back(t, start, end, start, ratio);
}
template <typename T>
T BackEaseOut(f32 t, T start, T end, f32 ratio) {
    return Back(t, start, end, end, ratio);
}
// 0x710027fa40 (Vec2)
template <typename T>
T BackEaseInOut(f32 t, T start, T end, f32 ratio) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return BackEaseIn(t * 2, start, mid, ratio);
    }
    return mid + BackEaseOut((t - 0.5f) * 2, mid, end, ratio);
}

template <typename T>
T ElasticEaseIn(f32 t, T start, T end, f32 ratio) {
    return Elastic(t, start, end, start, ratio);
}
template <typename T>
T ElasticEaseOut(f32 t, T start, T end, f32 ratio) {
    return Elastic(t, start, end, end, ratio);
}
template <typename T>
T ElasticEaseInOut(f32 t, T start, T end, f32 ratio) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return ElasticEaseIn(t * 2, start, mid, ratio);
    }
    return mid + ElasticEaseOut((t - 0.5f) * 2, mid, end, ratio);
}

template <typename T>
T BounceEaseIn(f32 t, T start, T end, s32 count) {
    return (end - start) * BounceIn(t, count);
}
template <typename T>
T BounceEaseOut(f32 t, T start, T end, s32 count) {
    T d = end - start;
    return d * BounceOut(t, count);
}
template <typename T>
T BounceEaseInOut(f32 t, T start, T end, s32 count) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return BounceEaseIn(t * 2, start, mid, count);
    }
    return mid + BounceEaseOut((t - 0.5f) * 2, mid, end, count);
}

// Every case reads its control values first, then returns the start itself for a curve of length 0
// (the curve's value relative to the start, divided by the length, otherwise). The curves with
// more control values than the list holds fall back to EaseIn.
template <typename T>
T Evaluate(f32 time, f32 time_s, const EasingParam& p) {
    if (time_s <= 0.0f) {
        return CurveValue<T>::Zero();
    }
    T result;
    T start = CurveValue<T>::Zero();
    T end = CurveValue<T>::UnitX();
    f32 rate;
    if (time < 0.0f) {
        rate = 0.0f;
    } else {
        rate = time;
        if (time > time_s) {
            rate = time_s;
        }
    }
    f32 length;
    if (p.GetCount() < 2) {
        start = CurveValue<T>::Zero();
        end = CurveValue<T>::UnitX();
        length = CurveValue<T>::Distance(start, end);
    } else {
        start = p.GetValue<T>(0);
        end = p.GetValue<T>(1);
        length = p.GetLength();
    }
    f32 t = rate / time_s;
    switch (p.GetCurveType()) {
    case CurveType_Linear:
        if (length == 0.0f) {
            result = start;
        } else {
            result = (end - start) * t / length;
        }
        return result;
    case CurveType_Quadratic:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuadraticEaseIn(t, start, end) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuadraticEaseOut(t, start, end) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuadraticEaseInOut(t, start, end) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 3) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = QuadraticEaseIn(t, start, end) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Quadratic(t, start, end, c2) / length;
            }
            return result;
        }
        }
    case CurveType_Cubic:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = CubicEaseIn(t, start, end) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = CubicEaseOut(t, start, end) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = CubicEaseInOut(t, start, end) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 4) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = CubicEaseIn(t, start, end) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            T c3 = p.GetValue<T>(3);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Cubic(t, start, end, c2, c3) / length;
            }
            return result;
        }
        }
    case CurveType_Quartic:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuarticEaseIn(t, start, end) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuarticEaseOut(t, start, end) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuarticEaseInOut(t, start, end) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 5) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = QuarticEaseIn(t, start, end) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            T c3 = p.GetValue<T>(3);
            T c4 = p.GetValue<T>(4);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Quartic(t, start, end, c2, c3, c4) / length;
            }
            return result;
        }
        }
    case CurveType_Quintic:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuinticEaseIn(t, start, end) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuinticEaseOut(t, start, end) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = QuinticEaseInOut(t, start, end) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 6) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = QuinticEaseIn(t, start, end) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            T c3 = p.GetValue<T>(3);
            T c4 = p.GetValue<T>(4);
            T c5 = p.GetValue<T>(5);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Quintic(t, start, end, c2, c3, c4, c5) / length;
            }
            return result;
        }
        }
    case CurveType_Sine:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = SineEaseIn(t, start, end) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = SineEaseOut(t, start, end) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = SineEaseInOut(t, start, end) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 3) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = SineEaseIn(t, start, end) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Sine(t, start, end, c2) / length;
            }
            return result;
        }
        }
    case CurveType_Exponential:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = ExponentialEaseIn(t, start, end) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = ExponentialEaseOut(t, start, end) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = ExponentialEaseInOut(t, start, end) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 3) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = ExponentialEaseIn(t, start, end) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Exponential(t, start, end, c2) / length;
            }
            return result;
        }
        }
    case CurveType_Circular:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = CircularEaseIn(t, start, end) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = CircularEaseOut(t, start, end) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = CircularEaseInOut(t, start, end) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 3) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = CircularEaseIn(t, start, end) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Circular(t, start, end, c2) / length;
            }
            return result;
        }
        }
    case CurveType_Back: {
        f32 ratio = p.HasExtParam() ? p.GetExtParam() : DefaultBackRatio;
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = BackEaseIn(t, start, end, ratio) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = BackEaseOut(t, start, end, ratio) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = BackEaseInOut(t, start, end, ratio) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 3) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = BackEaseIn(t, start, end, ratio) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Back(t, start, end, c2, ratio) / length;
            }
            return result;
        }
        }
    }
    case CurveType_Elastic: {
        f32 ratio = p.HasExtParam() ? p.GetExtParam() : DefaultElasticRatio;
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = ElasticEaseIn(t, start, end, ratio) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = ElasticEaseOut(t, start, end, ratio) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = ElasticEaseInOut(t, start, end, ratio) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 3) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = ElasticEaseIn(t, start, end, ratio) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Elastic(t, start, end, c2, ratio) / length;
            }
            return result;
        }
        }
    }
    case CurveType_Bounce: {
        s32 count = p.HasExtParam() ? static_cast<s32>(p.GetExtParam()) : DefaultBounceNum;
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            if (length == 0.0f) {
                result = start;
            } else {
                result = BounceEaseIn(t, start, end, count) / length;
            }
            return result;
        case EaseType_EaseOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = BounceEaseOut(t, start, end, count) / length;
            }
            return result;
        case EaseType_EaseInOut:
            if (length == 0.0f) {
                result = start;
            } else {
                result = BounceEaseInOut(t, start, end, count) / length;
            }
            return result;
        default: {
            if (p.GetCount() < 3) {
                if (length == 0.0f) {
                    result = start;
                } else {
                    result = BounceEaseIn(t, start, end, count) / length;
                }
                return result;
            }
            T c2 = p.GetValue<T>(2);
            if (length == 0.0f) {
                result = start;
            } else {
                result = Bounce(t, start, end, c2, count) / length;
            }
            return result;
        }
        }
    }
    }
    if (length == 0.0f) {
        result = start;
    } else {
        result = (end - start) * t / length;
    }
    return result;
}

static inline f32 EvaluateListF32(f32 time, f32 time_s, const CScriptArray& list) {
    if (time_s <= 0.0f) {
        return CurveValue<f32>::Zero();
    }
    f32 length = 0.0f;
    f32 rate;
    if (time < 0.0f) {
        rate = 0.0f;
    } else {
        rate = time;
        if (time > time_s) {
            rate = time_s;
        }
    }
    u32 count = list.GetSize();
    u32 n = list.GetSize();
    for (u32 i = 0; i < n; i++) {
        length += static_cast<const EasingParam*>(list.At(i))->GetLength();
    }
    f32 begin = 0.0f;
    f32 timeRate = 0.0f;
    n = list.GetSize();
    for (u32 i = 0; i < n; i++) {
        timeRate += static_cast<const EasingParam*>(list.At(i))->GetTimeRate();
    }
    register f32 rTimeRate asm("s12") = timeRate;
    asm volatile("" :: "w"(rTimeRate));
    f32 t = rate / time_s;
    f32 value = CurveValue<f32>::Zero();
    f32 sum = 0.0f;
    f32 curveLength = 0.0f;
    f32 span = 0.0f;
    u32 i;
    for (i = 0; i < count; i++) {
        const EasingParam* p = static_cast<const EasingParam*>(list.At(i));
        sum += p->GetTimeRate();
        curveLength = p->GetLength();
        f32 end = sum / timeRate;
        span = end - begin;
        if (end >= t) {
            break;
        }
        f32 delta;
        if (p->GetCount() < 2) {
            delta = CurveValue<f32>::UnitX() - CurveValue<f32>::Zero();
        } else {
            delta = p->GetValue<f32>(1) - p->GetValue<f32>(0);
        }
        value += delta;
        begin = end;
    }
    register f32 rValue asm("s11") = value;
    asm volatile("" :: "w"(rValue));
    return (value + Evaluate<f32>(t - begin, span, *static_cast<const EasingParam*>(list.At(i))) * curveLength) /
           length;
}

static inline void DispatchF32(f32 time, f32 time_s, const CScriptArray& list, f32* out) {
    *out = EvaluateListF32(time, time_s, list);
}
static inline void DispatchF32(f32, f32, const CScriptArray&, Vec2*) {}
static inline void DispatchF32(f32, f32, const CScriptArray&, Vec3*) {}

// A list of curves: each one runs for its share of the total time rate; the result adds the deltas
// of the curves already passed to the current one's value, scaled by its length, over the total
// length.
template <typename T>
T Evaluate(f32 time, f32 time_s, const CScriptArray& list) {
    if (sizeof(T) == sizeof(f32)) {
        T res;
        DispatchF32(time, time_s, list, &res);
        return res;
    }
    if (time_s <= 0.0f) {
        return CurveValue<T>::Zero();
    }
    f32 length = 0.0f;
    f32 rate;
    if (time < 0.0f) {
        rate = 0.0f;
    } else {
        rate = time;
        if (time > time_s) {
            rate = time_s;
        }
    }
    u32 count = list.GetSize();
    u32 n = list.GetSize();
    for (u32 i = 0; i < n; i++) {
        length += static_cast<const EasingParam*>(list.At(i))->GetLength();
    }
    f32 begin = 0.0f;
    f32 sum = 0.0f;
    f32 timeRate = 0.0f;
    n = list.GetSize();
    for (u32 i = 0; i < n; i++) {
        timeRate += static_cast<const EasingParam*>(list.At(i))->GetTimeRate();
    }
    f32 t = rate / time_s;
    T value = CurveValue<T>::Zero();
    f32 curveLength = 0.0f;
    f32 span = 0.0f;
    u32 i;
    for (i = 0; i < count; i++) {
        const EasingParam* p = static_cast<const EasingParam*>(list.At(i));
        sum += p->GetTimeRate();
        curveLength = p->GetLength();
        f32 end = sum / timeRate;
        span = end - begin;
        if (end >= t) {
            break;
        }
        T delta;
        if (p->GetCount() < 2) {
            delta = CurveValue<T>::UnitX() - CurveValue<T>::Zero();
        } else {
            delta = p->GetValue<T>(1) - p->GetValue<T>(0);
        }
        value += delta;
        begin = end;
    }
    return (value + Evaluate<T>(t - begin, span, *static_cast<const EasingParam*>(list.At(i))) * curveLength) /
           length;
}

template <typename T>
T EvaluateLoop(f32 time, f32 time_s, const CScriptArray& list) {
    f32 rate = LoopRate(time, time_s);
    f32 half = Evaluate<f32>(0.5f, 1.0f, list);
    f32 rest = 1.0f - half;
    if (rate < 0.5f) {
        if (half == 0.0f) {
            return CurveValue<T>::UnitX();
        }
        return Evaluate<T>(rate, 1.0f, list) / half;
    }
    T top = Evaluate<T>(0.5f, 1.0f, list);
    if (half == 0.0f) {
        return CurveValue<T>::UnitX();
    }
    if (rest == 0.0f) {
        return CurveValue<T>::Zero();
    }
    return top / half - (Evaluate<T>(rate, 1.0f, list) - top) / rest;
}

template f32 Evaluate<f32>(f32 time, f32 time_s, const EasingParam& p);
template Vec2 Evaluate<Vec2>(f32 time, f32 time_s, const EasingParam& p);
// 0x710027b070
template Vec3 Evaluate<Vec3>(f32 time, f32 time_s, const EasingParam& p);
// 0x7100279600
template f32 Evaluate<f32>(f32 time, f32 time_s, const CScriptArray& list);
template Vec2 Evaluate<Vec2>(f32 time, f32 time_s, const CScriptArray& list);
template Vec3 Evaluate<Vec3>(f32 time, f32 time_s, const CScriptArray& list);
template f32 EvaluateLoop<f32>(f32 time, f32 time_s, const CScriptArray& list);
template Vec2 EvaluateLoop<Vec2>(f32 time, f32 time_s, const CScriptArray& list);
template Vec3 EvaluateLoop<Vec3>(f32 time, f32 time_s, const CScriptArray& list);

}  // namespace bezier
}  // namespace math
