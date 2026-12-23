#pragma once

// Easing curves of script namespace `math::bezier`: a curve type (CurveType_*), an easing type
// (EaseType_*) and optional control values, evaluated over a time span.
//
// math::bezier::EasingParam holds one curve. The script registers it three times, as
// EasingParam, Vec2EasingParam and Vec3EasingParam (size 0x38 each): one C++ class whose control
// values are floats, math::Vec2 or math::Vec3 (`m_Dimension` 1, 2 or 3).

#include <cmath>
#include <vector>

#include "../add_on/scriptarray/scriptarray.h"
#include "math/vector.h"
#include "types.h"

namespace math {
namespace bezier {

// Script constants `math::bezier::CurveType_*` and `EaseType_*`, in the order of the registration
// (and of read-only data).
const s32 CurveType_Linear = 0;
const s32 CurveType_Sine = 5;
const s32 CurveType_Quadratic = 1;
const s32 CurveType_Cubic = 2;
const s32 CurveType_Quartic = 3;
const s32 CurveType_Quintic = 4;
const s32 CurveType_Exponential = 6;
const s32 CurveType_Circular = 7;
const s32 CurveType_Back = 8;
const s32 CurveType_Elastic = 9;
const s32 CurveType_Bounce = 10;

const s32 EaseType_Custom = 0;
const s32 EaseType_EaseIn = 1;
const s32 EaseType_EaseOut = 2;
const s32 EaseType_EaseInOut = 3;

// Script properties `float DefaultBackRatio`, `float DefaultElasticRatio`, `int DefaultBounceNum`: the
// default extra parameters of the Back, Elastic and Bounce curves (2, 4 and 4).
extern const f32 DefaultBackRatio;
extern const f32 DefaultElasticRatio;
extern const s32 DefaultBounceNum;

/**
 * The values a curve without control values runs between (the zero value and the unit X value),
 * and the distance it then divides by.
 */
template <typename T>
struct CurveValue;

template <>
struct CurveValue<f32> {
    static f32 Zero() { return 0.0f; }
    static f32 UnitX() { return 1.0f; }
    static f32 Distance(f32 start, f32 end) { return std::fabs(end - start); }
};

template <>
struct CurveValue<Vec2> {
    static Vec2 Zero() { return Vec2Static::Zero(); }
    static Vec2 UnitX() { return Vec2(1.0f, 0.0f); }
    static f32 Distance(const Vec2& start, const Vec2& end) { return (end - start).Length(); }
};

template <>
struct CurveValue<Vec3> {
    static Vec3 Zero() { return Vec3Static::Zero(); }
    static Vec3 UnitX() { return Vec3(1.0f, 0.0f, 0.0f); }
    static f32 Distance(const Vec3& start, const Vec3& end) { return (end - start).Length(); }
};

class EasingParam {
public:
    /** Where the control values live. */
    enum Storage {
        STORAGE_NONE = 0,
        STORAGE_SCRIPT_ARRAY = 1,  // a script array<T> the object holds a reference to
        STORAGE_VECTOR = 2,        // an owned std::vector<f32>, <Vec2> or <Vec3> (copies)
    };

    EasingParam() {
        m_CurveType = 0;
        m_EasingType = 0;
        m_Dimension = 0;
        m_Storage = STORAGE_NONE;
        m_Values = nullptr;
        m_ExtParam = 0.0f;
        m_HasExtParam = false;
        UpdateLength();
        m_TimeRateEnabled = false;
    }

    EasingParam(s32 curveType, s32 easingType) {
        m_CurveType = curveType;
        m_EasingType = easingType;
        m_Values = nullptr;
        m_ExtParam = 0.0f;
        m_HasExtParam = false;
        m_Dimension = 0;
        m_Storage = STORAGE_SCRIPT_ARRAY;
        UpdateLength();
        m_TimeRateEnabled = false;
    }

    /** `values` holds `dimension`-component control values (array<as_f32>, array<math::Vec2>, ...). */
    EasingParam(s32 curveType, s32 easingType, const CScriptArray* values, s32 dimension) {
        m_CurveType = curveType;
        m_EasingType = easingType;
        m_Dimension = dimension;
        m_Storage = STORAGE_SCRIPT_ARRAY;
        m_Values = values;
        m_ExtParam = 0.0f;
        m_HasExtParam = false;
        if (values != nullptr) {
            values->AddRef();
        } else {
            m_Dimension = 0;
        }
        UpdateLength();
        m_TimeRateEnabled = false;
    }

    /** With the extra parameter of the Back, Elastic and Bounce curves. */
    EasingParam(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam, s32 dimension) {
        m_CurveType = curveType;
        m_EasingType = easingType;
        m_Dimension = dimension;
        m_Storage = STORAGE_SCRIPT_ARRAY;
        m_Values = values;
        m_ExtParam = extParam;
        m_HasExtParam = true;
        if (values != nullptr) {
            values->AddRef();
        } else {
            m_Dimension = 0;
        }
        UpdateLength();
        m_TimeRateEnabled = false;
    }

    /** A copy that takes its own reference to, or copy of, the control values. */
    EasingParam(const EasingParam& other);

    virtual ~EasingParam() { Clear(); }

    /** Script `opAssign`: copies the control values into an owned vector. */
    EasingParam& operator=(const EasingParam& other);

    /** Script SetParam: the float, Vec2 and Vec3 versions of the script types. */
    void SetParam(s32 curveType, s32 easingType);
    void SetParam(s32 curveType, s32 easingType, const CScriptArray* values);
    void SetParam(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values);
    void SetParam(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam);
    void SetParam(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values, f32 extParam);
    void SetVec2Param(s32 curveType, s32 easingType, const CScriptArray* values);
    void SetVec2Param(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values);
    void SetVec2Param(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam);
    void SetVec2Param(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values, f32 extParam);
    void SetVec3Param(s32 curveType, s32 easingType, const CScriptArray* values);
    void SetVec3Param(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values);
    void SetVec3Param(s32 curveType, s32 easingType, const CScriptArray* values, f32 extParam);
    void SetVec3Param(s32 curveType, s32 easingType, f32 timeRate, const CScriptArray* values, f32 extParam);

    /** Sets the curve's extra value (the overshoot, the spring or the number of bounces). */
    void SetExtParam(f32 extParam) {
        m_ExtParam = extParam;
        m_HasExtParam = true;
    }
    void ClearExtParam() { m_HasExtParam = false; }
    f32 GetLength() const { return m_Length; }

    /** A time rate replaces the curve's length as its speed. */
    void EnableTimeRate(f32 timeRate) {
        m_TimeRateEnabled = true;
        m_TimeRate = std::fmax(timeRate, 0.0f);
    }
    void DisableTimeRate() { m_TimeRateEnabled = false; }
    f32 GetTimeRate() const { return m_TimeRateEnabled ? std::fmax(m_TimeRate, 0.0f) : std::fabs(m_Length); }

    s32 GetCurveType() const { return m_CurveType; }
    s32 GetEasingType() const { return m_EasingType; }
    bool HasExtParam() const { return m_HasExtParam; }
    f32 GetExtParam() const { return m_ExtParam; }

    /** The number of control values. */
    u32 GetCount() const {
        if (m_Values == nullptr) {
            return 0;
        }
        if (m_Storage == STORAGE_SCRIPT_ARRAY) {
            return static_cast<const CScriptArray*>(m_Values)->GetSize();
        }
        if (m_Storage == STORAGE_VECTOR) {
            switch (m_Dimension) {
            case 1:
                return GetVector<f32>()->size();
            case 2:
                return GetVector<Vec2>()->size();
            case 3:
                return GetVector<Vec3>()->size();
            }
        }
        return 0;
    }

    /** Control value `index`, as a T (f32, Vec2 or Vec3); the zero value without storage. */
    template <typename T>
    T GetValue(u32 index) const {
        if (m_Storage == STORAGE_SCRIPT_ARRAY) {
            return *static_cast<const T*>(static_cast<const CScriptArray*>(m_Values)->At(index));
        }
        if (m_Storage == STORAGE_VECTOR) {
            return GetVector<T>()->at(index);
        }
        return CurveValue<T>::Zero();
    }

private:
    /** What every SetParam does: replace the curve and the control values. */
    void Reset(s32 curveType, s32 easingType, const CScriptArray* values, s32 dimension, f32 extParam,
               bool hasExtParam) {
        m_CurveType = curveType;
        m_EasingType = easingType;
        Clear();
        m_Values = values;
        if (values != nullptr) {
            m_Dimension = dimension;
            m_Storage = STORAGE_SCRIPT_ARRAY;
            values->AddRef();
        } else {
            m_Dimension = 0;
            m_Storage = STORAGE_NONE;
        }
        m_ExtParam = extParam;
        m_HasExtParam = hasExtParam;
        UpdateLength();
        m_TimeRateEnabled = false;
    }

    /** Owns a copy of `values` (or nothing for null). */
    template <typename T>
    void SetVector(const std::vector<T>* values, s32 dimension) {
        if (values != nullptr) {
            m_Values = new std::vector<T>(*values);
            m_Dimension = dimension;
            m_Storage = STORAGE_VECTOR;
        } else {
            // FAKE: main keeps this store apart from the copy's (no merged
            // phi): only a store of a differently typed null blocks the sink.
            *reinterpret_cast<const std::vector<T>**>(&m_Values) = nullptr;
            m_Dimension = 0;
            m_Storage = STORAGE_NONE;
        }
    }

    /** operator= for owned control values of type T: copies the vector. */
    template <typename T>
    void AssignVector(const EasingParam& other, s32 dimension) {
        s32 curveType = other.m_CurveType;
        s32 easingType = other.m_EasingType;
        bool timeRateEnabled = other.m_TimeRateEnabled;
        f32 timeRate = other.m_TimeRate;
        const std::vector<T>* values = static_cast<const std::vector<T>*>(other.m_Values);
        f32 extParam = other.m_ExtParam;
        bool hasExtParam = other.m_HasExtParam;
        m_CurveType = curveType;
        m_EasingType = easingType;
        Clear();
        SetVector(values, dimension);
        m_ExtParam = extParam;
        m_HasExtParam = hasExtParam;
        UpdateLength();
        if (timeRateEnabled) {
            EnableTimeRate(timeRate);
        } else {
            DisableTimeRate();
        }
    }

    /** operator= for control values in a script array: shares the array (one more reference). */
    void AssignScriptArray(const EasingParam& other) {
        s32 curveType = other.m_CurveType;
        s32 easingType = other.m_EasingType;
        bool timeRateEnabled = other.m_TimeRateEnabled;
        f32 timeRate = other.m_TimeRate;
        s32 dimension = other.m_Dimension;
        const void* values = other.m_Values;
        f32 extParam = other.m_ExtParam;
        bool hasExtParam = other.m_HasExtParam;
        m_CurveType = curveType;
        m_EasingType = easingType;
        Clear();
        m_Values = values;
        if (values != nullptr) {
            m_Dimension = dimension;
            m_Storage = STORAGE_SCRIPT_ARRAY;
            static_cast<const CScriptArray*>(values)->AddRef();
        } else {
            m_Dimension = 0;
            m_Storage = STORAGE_NONE;
        }
        m_ExtParam = extParam;
        m_HasExtParam = hasExtParam;
        UpdateLength();
        if (timeRateEnabled) {
            EnableTimeRate(timeRate);
        } else {
            DisableTimeRate();
        }
    }

    /** The owned vector of control values (m_Storage STORAGE_VECTOR). */
    template <typename T>
    std::vector<T>* GetVector() const {
        return static_cast<std::vector<T>*>(const_cast<void*>(m_Values));
    }

    /** Empties, shrinks and frees the owned vector. */
    template <typename T>
    void DeleteVector() {
        GetVector<T>()->clear();
        GetVector<T>()->shrink_to_fit();
        delete GetVector<T>();
    }

    /**
     * Recomputes m_Length from the first two control values: their difference, or the distance between them;
     * 1 with fewer than two.
     */
    void UpdateLength();
    /** Drops the control values: releases the script array or frees the vector. */
    void Clear();

    s32 m_CurveType;          // 0x08: CurveType_*
    s32 m_EasingType;         // 0x0c: EaseType_*
    s32 m_Dimension;          // 0x10: components per control value, 0 without values
    s32 m_Storage;            // 0x14: Storage
    f32 m_Length;             // 0x18
    bool m_TimeRateEnabled;   // 0x1c
    f32 m_TimeRate;           // 0x20
    const void* m_Values;     // 0x28: CScriptArray or std::vector, see m_Storage
    f32 m_ExtParam;           // 0x30
    bool m_HasExtParam;       // 0x34
};
static_assert(sizeof(EasingParam) == 0x38, "EasingParam layout");

/**
 * The curve's rate at `time` of `time_s`: its value relative to the first control value, divided by the
 * curve's length; the first control value itself for a curve of length 0. Instantiated for f32, Vec2 and Vec3
 * in src/math/bezier_curve.cpp.
 */
template <typename T>
T Evaluate(f32 time, f32 time_s, const EasingParam& p);

inline f32 Curve(f32 time, f32 time_s, const EasingParam& p) { return Evaluate<f32>(time, time_s, p); }
inline Vec2 Vec2Curve(f32 time, f32 time_s, const EasingParam& p) { return Evaluate<Vec2>(time, time_s, p); }
inline Vec3 Vec3Curve(f32 time, f32 time_s, const EasingParam& p) { return Evaluate<Vec3>(time, time_s, p); }

/**
 * The same over a script array<EasingParam> of curves played one after another, each for its share of the
 * total time rate.
 */
template <typename T>
T Evaluate(f32 time, f32 time_s, const CScriptArray& list);

inline f32 Curve(f32 time, f32 time_s, const CScriptArray& list) { return Evaluate<f32>(time, time_s, list); }
inline Vec2 Vec2Curve(f32 time, f32 time_s, const CScriptArray& list) { return Evaluate<Vec2>(time, time_s, list); }
inline Vec3 Vec3Curve(f32 time, f32 time_s, const CScriptArray& list) { return Evaluate<Vec3>(time, time_s, list); }

/**
 * The list played over a loop: scaled so that the first half of the loop reaches the list's value at its
 * middle, the second half returns from there.
 */
template <typename T>
T EvaluateLoop(f32 time, f32 time_s, const CScriptArray& list);

inline f32 CurveLoop(f32 time, f32 time_s, const CScriptArray& list) { return EvaluateLoop<f32>(time, time_s, list); }

/** The point of a closed curve through the points of `list`. */
inline Vec2 Vec2CurveLoop(f32 time, f32 time_s, const CScriptArray& list) {
    return EvaluateLoop<Vec2>(time, time_s, list);
}

/** The point of a closed curve through the points of `list`. */
inline Vec3 Vec3CurveLoop(f32 time, f32 time_s, const CScriptArray& list) {
    return EvaluateLoop<Vec3>(time, time_s, list);
}

/** The position of `time` in a loop: past `time_s` it answers `time_s` itself. */
inline f32 LoopRate(f32 time, f32 time_s) {
    if (time < 0.0f) {
        return 0.0f;
    }
    return time > time_s ? time_s : time / time_s;
}

/** The curve played forward over the first half of the loop and back over the second. */
inline f32 CurveLoop(f32 time, f32 time_s, const EasingParam& p) {
    f32 rate = LoopRate(time, time_s);
    if (rate < 0.5f) {
        return Curve(rate, 0.5f, p);
    }
    return Curve(0.5f, 0.5f, p) - Curve(rate - 0.5f, 0.5f, p);
}

/** The point of a closed curve through the points of `list`. */
inline Vec2 Vec2CurveLoop(f32 time, f32 time_s, const EasingParam& p) {
    f32 rate = LoopRate(time, time_s);
    if (rate < 0.5f) {
        return Vec2Curve(rate, 0.5f, p);
    }
    return Vec2Curve(0.5f, 0.5f, p) - Vec2Curve(rate - 0.5f, 0.5f, p);
}

/** The point of a closed curve through the points of `list`. */
inline Vec3 Vec3CurveLoop(f32 time, f32 time_s, const EasingParam& p) {
    f32 rate = LoopRate(time, time_s);
    if (rate < 0.5f) {
        return Vec3Curve(rate, 0.5f, p);
    }
    return Vec3Curve(0.5f, 0.5f, p) - Vec3Curve(rate - 0.5f, 0.5f, p);
}

}  // namespace bezier
}  // namespace math
