// The easing curves of math::bezier: Curve, Vec2Curve, Vec3Curve and their array versions, and
// the defaults of the Back, Elastic and Bounce curves.
//
// One template evaluates a curve for f32, Vec2 and Vec3 control values. Every curve type is a
// Bezier-like blend of the start value, the end value and one or more control values, computed
// relative to the start; the result is divided by the curve's length, so that a curve over the
// default values 0 and 1 (or the zero vector and the unit X vector) is its own rate.

#include <cmath>

#include "fake.h"
#include "math/bezier.h"

namespace math {
namespace bezier {

const f32 DefaultBackRatio = 2.0f;
const f32 DefaultElasticRatio = 4.0f;
const s32 DefaultBounceNum = 4;

/**
 * The polynomial curves: Bezier curves of degree 2 to 5 from `p0` to the last argument after it,
 * with the control values after that. Relative to `p0`.
 */
template <typename T>
T Quadratic(f32 t, T p0, T p2, T p1) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f32 u = 1.0f - t;
    return d1 * (t * (u * 2)) + d2 * (t * t);
}

/** The value at `t` (0 to 1) along a cubic curve through the control values. */
template <typename T>
T Cubic(f32 t, T p0, T p3, T p1, T p2) {
    T d3 = p3 - p0;
    T d1 = p1 - p0;
    T d2 = p2 - p0;
    f32 u = 1.0f - t;
    return d1 * (3 * u * u * t) + d2 * (3 * u * t * t) + d3 * (t * t * t);
}

/** The value at `t` (0 to 1) along a curve of the fourth power through the control values. */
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

/** The value at `t` (0 to 1) along a curve of the fifth power through the control values. */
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

/** The value at `t` (0 to 1) along a sine curve from `p0` to `p2` with one control value, `p1`. */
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

/** The value at `t` (0 to 1) along an exponential curve through the control values. */
template <typename T>
T Exponential(f32 t, T p0, T p2, T p1) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f64 u = 1.0 - t;
    f32 in = (t == 0.0f ? 0.0009765625 : std::exp2(u * -10.0)) - u * 0.0009765625;
    f32 out = (t == 1.0f ? 0.0009765625 : std::exp2(t * -10.0)) - t * 0.0009765625;
    return d1 * (1.0f - out - in) + d2 * in;
}

/** The value at `t` (0 to 1) along an arc of a circle through the control values. */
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

/** `ratio`: how far the curve swings back. */
template <typename T>
T Back(f32 t, T p0, T p2, T p1, f32 ratio) {
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    return (d1 * ((1.0f - t) * ratio - t * 3 + 3) + d2 * (t * (t + (t - 1.0f) * ratio))) * t;
}

/** `ratio` (clamped to 2..4): the frequency of the oscillation. */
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

/**
 * The bounce from 0 to 1 that ends on the ground: after 2 bounces for a `count` below 3, after 3
 * for 3, after 4 otherwise.
 */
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

/** The same bounce played backwards: it starts on the ground. */
inline f32 BounceIn(f32 t, s32 count) { return 1.0f - BounceOut(1.0f - t, count); }

/** The value at `t` (0 to 1) along a curve that bounces through the control values. */
template <typename T>
T Bounce(f32 t, T p0, T p2, T p1, s32 count) {
    f32 out = BounceOut(t, count);
    T d2 = p2 - p0;
    T d1 = p1 - p0;
    f32 in = BounceIn(t, count);
    return d1 * (out - in) + d2 * in;
}

/**
 * Each curve eased in (the control values at the start), eased out (at the end), and eased in
 * over the first half and out over the second, through the midpoint. Relative to `start`, apart
 * from the second half of EaseInOut, which adds the midpoint.
 */
template <typename T>
T QuadraticEaseIn(f32 t, T start, T end) {
    return Quadratic(t, start, end, start);
}
/** The value at `t` (0 to 1) from `start` to `end`, along a square curve, ending slowly. */
template <typename T>
T QuadraticEaseOut(f32 t, T start, T end) {
    return Quadratic(t, start, end, end);
}
/**
 * The value at `t` (0 to 1) from `start` to `end`, along a square curve, starting and ending
 * slowly.
 */
template <typename T>
T QuadraticEaseInOut(f32 t, T start, T end) {
    T s = start;  // both read before the halves are taken
    T e = end;
    T mid = s * 0.5f + e * 0.5f;
    if (t < 0.5f) {
        return QuadraticEaseIn(t * 2, start, mid);
    }
    return mid + QuadraticEaseOut((t - 0.5f) * 2, mid, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a cubic curve, starting slowly. */
template <typename T>
T CubicEaseIn(f32 t, T start, T end) {
    return Cubic(t, start, end, start, start);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a cubic curve, ending slowly. */
template <typename T>
T CubicEaseOut(f32 t, T start, T end) {
    return Cubic(t, start, end, end, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a cubic curve, starting and ending slowly. */
template <typename T>
T CubicEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return CubicEaseIn(t * 2, start, mid);
    }
    return mid + CubicEaseOut((t - 0.5f) * 2, mid, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve of the fourth power, starting slowly. */
template <typename T>
T QuarticEaseIn(f32 t, T start, T end) {
    return Quartic(t, start, end, start, start, start);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve of the fourth power, ending slowly. */
template <typename T>
T QuarticEaseOut(f32 t, T start, T end) {
    return Quartic(t, start, end, end, end, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve of the fourth power, starting and ending slowly. */
template <typename T>
T QuarticEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return QuarticEaseIn(t * 2, start, mid);
    }
    return mid + QuarticEaseOut((t - 0.5f) * 2, mid, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve of the fifth power, starting slowly. */
template <typename T>
T QuinticEaseIn(f32 t, T start, T end) {
    return Quintic(t, start, end, start, start, start, start);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve of the fifth power, ending slowly. */
template <typename T>
T QuinticEaseOut(f32 t, T start, T end) {
    return Quintic(t, start, end, end, end, end, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve of the fifth power, starting and ending slowly. */
template <typename T>
T QuinticEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return QuinticEaseIn(t * 2, start, mid);
    }
    return mid + QuinticEaseOut((t - 0.5f) * 2, mid, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a sine curve, starting slowly. */
template <typename T>
T SineEaseIn(f32 t, T start, T end) {
    return Sine(t, start, end, start);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a sine curve, ending slowly. */
template <typename T>
T SineEaseOut(f32 t, T start, T end) {
    return Sine(t, start, end, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a sine curve, starting and ending slowly. */
template <typename T>
T SineEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return SineEaseIn(t * 2, start, mid);
    }
    return mid + SineEaseOut((t - 0.5f) * 2, mid, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along an exponential curve, starting slowly. */
template <typename T>
T ExponentialEaseIn(f32 t, T start, T end) {
    return Exponential(t, start, end, start);
}

/** The value at `t` (0 to 1) from `start` to `end`, along an exponential curve, ending slowly. */
template <typename T>
T ExponentialEaseOut(f32 t, T start, T end) {
    return Exponential(t, start, end, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along an exponential curve, starting and ending slowly. */
template <typename T>
T ExponentialEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return ExponentialEaseIn(t * 2, start, mid);
    }
    return mid + ExponentialEaseOut((t - 0.5f) * 2, mid, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along an arc of a circle, starting slowly. */
template <typename T>
T CircularEaseIn(f32 t, T start, T end) {
    return Circular(t, start, end, start);
}

/** The value at `t` (0 to 1) from `start` to `end`, along an arc of a circle, ending slowly. */
template <typename T>
T CircularEaseOut(f32 t, T start, T end) {
    return Circular(t, start, end, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along an arc of a circle, starting and ending slowly. */
template <typename T>
T CircularEaseInOut(f32 t, T start, T end) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return CircularEaseIn(t * 2, start, mid);
    }
    return mid + CircularEaseOut((t - 0.5f) * 2, mid, end);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve that overshoots, starting slowly. */
template <typename T>
T BackEaseIn(f32 t, T start, T end, f32 ratio) {
    return Back(t, start, end, start, ratio);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve that overshoots, ending slowly. */
template <typename T>
T BackEaseOut(f32 t, T start, T end, f32 ratio) {
    return Back(t, start, end, end, ratio);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve that overshoots, starting and ending slowly. */
template <typename T>
T BackEaseInOut(f32 t, T start, T end, f32 ratio) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return BackEaseIn(t * 2, start, mid, ratio);
    }
    return mid + BackEaseOut((t - 0.5f) * 2, mid, end, ratio);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve that swings like a spring, starting slowly. */
template <typename T>
T ElasticEaseIn(f32 t, T start, T end, f32 ratio) {
    return Elastic(t, start, end, start, ratio);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve that swings like a spring, ending slowly. */
template <typename T>
T ElasticEaseOut(f32 t, T start, T end, f32 ratio) {
    return Elastic(t, start, end, end, ratio);
}

/**
 * The value at `t` (0 to 1) from `start` to `end`, along a curve that swings like a spring, starting and ending
 * slowly.
 */
template <typename T>
T ElasticEaseInOut(f32 t, T start, T end, f32 ratio) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return ElasticEaseIn(t * 2, start, mid, ratio);
    }
    return mid + ElasticEaseOut((t - 0.5f) * 2, mid, end, ratio);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve that bounces, starting slowly. */
template <typename T>
T BounceEaseIn(f32 t, T start, T end, s32 count) {
    return (end - start) * BounceIn(t, count);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve that bounces, ending slowly. */
template <typename T>
T BounceEaseOut(f32 t, T start, T end, s32 count) {
    T d = end - start;
    return d * BounceOut(t, count);
}

/** The value at `t` (0 to 1) from `start` to `end`, along a curve that bounces, starting and ending slowly. */
template <typename T>
T BounceEaseInOut(f32 t, T start, T end, s32 count) {
    T mid = start * 0.5f + end * 0.5f;
    if (t < 0.5f) {
        return BounceEaseIn(t * 2, start, mid, count);
    }
    return mid + BounceEaseOut((t - 0.5f) * 2, mid, end, count);
}

/** How Evaluate ends a curve. */
// FAKE: with Vec3 all curves share one way out for a length of 0 and one for every other value; with f32 and Vec2 each
// curve has a return of its own.
template <typename T>
struct CurveExit {
    static const bool SHARED = false;
    /** Nothing to do for this type. */
    static void KeepStart(const T& start) {}
};
template <>
struct CurveExit<Vec3> {
    static const bool SHARED = true;
    // FAKE: an empty asm that reads the start, so that it is loaded again before the length is tested.
    static void KeepStart(const Vec3& start) { FAKE_USE_FP_VOLATILE(start._v); }
};

// Returns `value` divided by the curve's length, or the start for a length of 0 (the shared exit through
// the label `zero_exit`).
#define CURVE_RESULT_EXIT(value, zero_exit) \
    if (CurveExit<T>::SHARED) {             \
        if (length == 0.0f) {               \
            goto zero_exit;                 \
        }                                   \
        result = value / length;            \
        goto done;                          \
    }                                       \
    result = start;                         \
    if (length != 0.0f) {                   \
        result = value / length;            \
    }                                       \
    return result
#define CURVE_RESULT(value) CURVE_RESULT_EXIT(value, zero)

// The same after the control values `value` uses were read.
#define CURVE_RESULT_READ(value)         \
    if (CurveExit<T>::SHARED) {          \
        CurveExit<T>::KeepStart(start);  \
    }                                    \
    CURVE_RESULT(value)

// The same for the EaseIn that a Quadratic or Cubic curve falls back to with too few control values.
// FAKE: with Vec3 these two have a way out of their own for a length of 0, `zero_fallback`, which does the same as
// `zero`.
#define CURVE_RESULT_FALLBACK(value)     \
    if (CurveExit<T>::SHARED) {          \
        CurveExit<T>::KeepStart(start);  \
    }                                    \
    CURVE_RESULT_EXIT(value, zero_fallback)

/**
 * Every case reads its control values first, then returns the start itself for a curve of length 0
 * (the curve's value relative to the start, divided by the length, otherwise). The curves with
 * more control values than the list holds fall back to EaseIn.
 */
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
        CURVE_RESULT((end - start) * t);
    case CurveType_Quadratic:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(QuadraticEaseIn(t, start, end));
        case EaseType_EaseOut:
            CURVE_RESULT(QuadraticEaseOut(t, start, end));
        case EaseType_EaseInOut:
            CURVE_RESULT(QuadraticEaseInOut(t, start, end));
        default: {
            if (p.GetCount() < 3) {
                CURVE_RESULT_FALLBACK(QuadraticEaseIn(t, start, end));
            }
            T c2 = p.GetValue<T>(2);
            CURVE_RESULT_READ(Quadratic(t, start, end, c2));
        }
        }
    case CurveType_Cubic:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(CubicEaseIn(t, start, end));
        case EaseType_EaseOut:
            CURVE_RESULT(CubicEaseOut(t, start, end));
        case EaseType_EaseInOut:
            CURVE_RESULT(CubicEaseInOut(t, start, end));
        default: {
            if (p.GetCount() < 4) {
                CURVE_RESULT_FALLBACK(CubicEaseIn(t, start, end));
            }
            T c2 = p.GetValue<T>(2);
            T c3 = p.GetValue<T>(3);
            CURVE_RESULT_READ(Cubic(t, start, end, c2, c3));
        }
        }
    case CurveType_Quartic:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(QuarticEaseIn(t, start, end));
        case EaseType_EaseOut:
            CURVE_RESULT(QuarticEaseOut(t, start, end));
        case EaseType_EaseInOut:
            CURVE_RESULT(QuarticEaseInOut(t, start, end));
        default: {
            if (p.GetCount() < 5) {
                CURVE_RESULT(QuarticEaseIn(t, start, end));
            }
            T c2 = p.GetValue<T>(2);
            T c3 = p.GetValue<T>(3);
            T c4 = p.GetValue<T>(4);
            CURVE_RESULT_READ(Quartic(t, start, end, c2, c3, c4));
        }
        }
    case CurveType_Quintic:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(QuinticEaseIn(t, start, end));
        case EaseType_EaseOut:
            CURVE_RESULT(QuinticEaseOut(t, start, end));
        case EaseType_EaseInOut:
            CURVE_RESULT(QuinticEaseInOut(t, start, end));
        default: {
            if (p.GetCount() < 6) {
                CURVE_RESULT(QuinticEaseIn(t, start, end));
            }
            T c2 = p.GetValue<T>(2);
            T c3 = p.GetValue<T>(3);
            T c4 = p.GetValue<T>(4);
            T c5 = p.GetValue<T>(5);
            CURVE_RESULT_READ(Quintic(t, start, end, c2, c3, c4, c5));
        }
        }
    case CurveType_Sine:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(SineEaseIn(t, start, end));
        case EaseType_EaseOut:
            CURVE_RESULT(SineEaseOut(t, start, end));
        case EaseType_EaseInOut:
            CURVE_RESULT(SineEaseInOut(t, start, end));
        default: {
            if (p.GetCount() < 3) {
                CURVE_RESULT(SineEaseIn(t, start, end));
            }
            T c2 = p.GetValue<T>(2);
            CURVE_RESULT_READ(Sine(t, start, end, c2));
        }
        }
    case CurveType_Exponential:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(ExponentialEaseIn(t, start, end));
        case EaseType_EaseOut:
            CURVE_RESULT(ExponentialEaseOut(t, start, end));
        case EaseType_EaseInOut:
            CURVE_RESULT(ExponentialEaseInOut(t, start, end));
        default: {
            if (p.GetCount() < 3) {
                CURVE_RESULT(ExponentialEaseIn(t, start, end));
            }
            T c2 = p.GetValue<T>(2);
            CURVE_RESULT_READ(Exponential(t, start, end, c2));
        }
        }
    case CurveType_Circular:
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(CircularEaseIn(t, start, end));
        case EaseType_EaseOut:
            CURVE_RESULT(CircularEaseOut(t, start, end));
        case EaseType_EaseInOut:
            CURVE_RESULT(CircularEaseInOut(t, start, end));
        default: {
            if (p.GetCount() < 3) {
                CURVE_RESULT(CircularEaseIn(t, start, end));
            }
            T c2 = p.GetValue<T>(2);
            CURVE_RESULT_READ(Circular(t, start, end, c2));
        }
        }
    case CurveType_Back: {
        f32 ratio = p.HasExtParam() ? p.GetExtParam() : DefaultBackRatio;
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(BackEaseIn(t, start, end, ratio));
        case EaseType_EaseOut:
            CURVE_RESULT(BackEaseOut(t, start, end, ratio));
        case EaseType_EaseInOut:
            CURVE_RESULT(BackEaseInOut(t, start, end, ratio));
        default: {
            if (p.GetCount() < 3) {
                CURVE_RESULT(BackEaseIn(t, start, end, ratio));
            }
            T c2 = p.GetValue<T>(2);
            CURVE_RESULT_READ(Back(t, start, end, c2, ratio));
        }
        }
    }
    case CurveType_Elastic: {
        f32 ratio = p.HasExtParam() ? p.GetExtParam() : DefaultElasticRatio;
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(ElasticEaseIn(t, start, end, ratio));
        case EaseType_EaseOut:
            CURVE_RESULT(ElasticEaseOut(t, start, end, ratio));
        case EaseType_EaseInOut:
            CURVE_RESULT(ElasticEaseInOut(t, start, end, ratio));
        default: {
            if (p.GetCount() < 3) {
                CURVE_RESULT(ElasticEaseIn(t, start, end, ratio));
            }
            T c2 = p.GetValue<T>(2);
            CURVE_RESULT_READ(Elastic(t, start, end, c2, ratio));
        }
        }
    }
    case CurveType_Bounce: {
        s32 count = p.HasExtParam() ? static_cast<s32>(p.GetExtParam()) : DefaultBounceNum;
        switch (p.GetEasingType()) {
        case EaseType_EaseIn:
            CURVE_RESULT(BounceEaseIn(t, start, end, count));
        case EaseType_EaseOut:
            CURVE_RESULT(BounceEaseOut(t, start, end, count));
        case EaseType_EaseInOut:
            CURVE_RESULT(BounceEaseInOut(t, start, end, count));
        default: {
            if (p.GetCount() < 3) {
                CURVE_RESULT(BounceEaseIn(t, start, end, count));
            }
            T c2 = p.GetValue<T>(2);
            CURVE_RESULT_READ(Bounce(t, start, end, c2, count));
        }
        }
    }
    }
    CURVE_RESULT((end - start) * t);
zero_fallback:
    result = start;
    goto done;
zero:
    result = start;
done:
    return result;
}

#undef CURVE_RESULT_FALLBACK
#undef CURVE_RESULT_READ
#undef CURVE_RESULT
#undef CURVE_RESULT_EXIT

/** The value at `time` of `time_s` seconds on a curve through the values of `list`. */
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
    f32 result = value + Evaluate<f32>(t - begin, span, *static_cast<const EasingParam*>(list.At(i))) * curveLength;
    // FAKE: `value` is read once more here, so that it lives longer than `timeRate`.
    FAKE_VALUE_FP_DEP(result, value);
    return result / length;
}

/** The value of EvaluateListF32 written to `out`. */
static inline void DispatchF32(f32 time, f32 time_s, const CScriptArray& list, f32* out) {
    *out = EvaluateListF32(time, time_s, list);
}
/** For the lists of Vec2 and Vec3 curves, which are worked out elsewhere: does nothing. */
static inline void DispatchF32(f32, f32, const CScriptArray&, Vec2*) {}
/** For the lists of Vec3 curves: does nothing. */
static inline void DispatchF32(f32, f32, const CScriptArray&, Vec3*) {}

/**
 * A list of curves: each one runs for its share of the total time rate; the result adds the deltas
 * of the curves already passed to the current one's value, scaled by its length, over the total
 * length.
 */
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

/**
 * The list played over a loop: scaled so that the first half of the loop reaches the list's value at its
 * middle, the second half returns from there.
 */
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

// Kept (possibly original): instantiated here, the file that has the code in the original.
template f32 Evaluate<f32>(f32 time, f32 time_s, const EasingParam& p);
template Vec2 Evaluate<Vec2>(f32 time, f32 time_s, const EasingParam& p);
template Vec3 Evaluate<Vec3>(f32 time, f32 time_s, const EasingParam& p);
template f32 Evaluate<f32>(f32 time, f32 time_s, const CScriptArray& list);
template Vec2 Evaluate<Vec2>(f32 time, f32 time_s, const CScriptArray& list);
template Vec3 Evaluate<Vec3>(f32 time, f32 time_s, const CScriptArray& list);
template f32 EvaluateLoop<f32>(f32 time, f32 time_s, const CScriptArray& list);
template Vec2 EvaluateLoop<Vec2>(f32 time, f32 time_s, const CScriptArray& list);
template Vec3 EvaluateLoop<Vec3>(f32 time, f32 time_s, const CScriptArray& list);

}  // namespace bezier
}  // namespace math
