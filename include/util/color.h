#pragma once

// util::Color4u8 and util::Color4f: the script types (namespace `util`) over the SDK colours.
// Script code sees the channels of a Color4u8 as properties `r`, `g`, `b`, `a`, and those of a
// Color4f through the get_/set_ accessors.

#include <new>

#include "nn/util/util_Color.h"
#include "types.h"

namespace util {

class Color4f;

class Color4u8 : public nn::util::Color4u8 {
public:
    // Channel range, script properties `util::Color4u8::ElementMax` and `ElementMin`.
    static const u8 ElementMax;
    static const u8 ElementMin;

    Color4u8() = default;
    Color4u8(u8 red, u8 green, u8 blue, u8 alpha) {
        r = red;
        g = green;
        b = blue;
        a = alpha;
    }
    explicit Color4u8(const Color4f& value);

    /** The constructors and the destructor that the scripts call. */
    static void Construct(Color4u8* self);
    static void Construct(u8 red, u8 green, u8 blue, u8 alpha, Color4u8* self);
    static void Construct(const Color4f& value, Color4u8* self);
    static void Destruct(Color4u8* self);

    void Set(u8 red, u8 green, u8 blue, u8 alpha);
    Color4u8& operator=(const Color4u8& other);
    bool operator==(const Color4u8& other) const;
    /** This colour becomes `a` blended towards `b` by `t`. */
    void SetLerp(const Color4u8& a, const Color4u8& b, f32 t);
    /** Every channel but alpha raised to the power `gamma`. */
    Color4u8 CorrectGamma(f32 gamma) const;
    Color4u8 ToSrgb() const;
    Color4u8 ToLinear() const;
    bool IsTransparent() const;

    static Color4u8 Lerp(const Color4u8& a, const Color4u8& b, f32 t);

    static const Color4u8& Black();
    static const Color4u8& Gray();
    static const Color4u8& White();
    static const Color4u8& Red();
    static const Color4u8& Green();
    static const Color4u8& Blue();
    static const Color4u8& Yellow();
    static const Color4u8& Magenta();
    static const Color4u8& Cyan();
};

class Color4f : public nn::util::Color4f {
public:
    Color4f() = default;
    Color4f(f32 red, f32 green, f32 blue, f32 alpha) { v = float32x4_t{red, green, blue, alpha}; }
    Color4f(const nn::util::Color4f& value) : nn::util::Color4f(value) {}
    explicit Color4f(const Color4u8& value);

    static void Construct(Color4f* self);
    static void Construct(f32 red, f32 green, f32 blue, f32 alpha, Color4f* self);
    static void Construct(const Color4u8& value, Color4f* self);
    static void Destruct(Color4f* self);

    f32 get_r() const;
    f32 get_g() const;
    f32 get_b() const;
    f32 get_a() const;
    void set_r(f32 value);
    void set_g(f32 value);
    void set_b(f32 value);
    void set_a(f32 value);

    void Set(f32 red, f32 green, f32 blue, f32 alpha);
    Color4f& operator=(const Color4f& other);
    bool operator==(const Color4f& other) const;
    void SetLerp(const Color4f& a, const Color4f& b, f32 t);
    Color4f CorrectGamma(f32 gamma) const;
    Color4f ToSrgb() const;
    Color4f ToLinear() const;
    /** Limits the four parts to 0 to 1, or to `min` to `max`. */
    void Clamp();
    void Clamp(f32 min, f32 max);
    bool IsTransparent() const;

    static Color4f Lerp(const Color4f& a, const Color4f& b, f32 t);

    static const Color4f& Black();
    static const Color4f& Gray();
    static const Color4f& White();
    static const Color4f& Red();
    static const Color4f& Green();
    static const Color4f& Blue();
    static const Color4f& Yellow();
    static const Color4f& Magenta();
    static const Color4f& Cyan();
};

}  // namespace util
