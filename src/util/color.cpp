#include "util/color.h"

#include <cmath>

namespace util {

namespace {

// `value` clamped to [0, 1]; NaN gives 0.
inline f32 ClampElement(f32 value, f32 min, f32 max) {
    f32 result = value;
    if (value < min) {
        result = min;
    } else if (value > max) {
        result = max;
    }
    return result;
}

inline f32 Saturate(f32 value) { return ClampElement(value, 0.0f, 1.0f); }

inline u8 ToElement(f32 value) { return static_cast<u8>(Saturate(value) * 255.0f); }

inline u8 GammaElement(u8 value, f32 gamma) { return ToElement(std::pow(value / 255.0f, gamma)); }

inline u8 LerpElement(u8 a, u8 b, f32 t) { return static_cast<u8>(a + (b - a) * t); }

}  // namespace

const u8 Color4u8::ElementMax = 255;
const u8 Color4u8::ElementMin = 0;

Color4u8::Color4u8(const Color4f& value) {
    r = ToElement(value.v[0]);
    g = ToElement(value.v[1]);
    b = ToElement(value.v[2]);
    a = ToElement(value.v[3]);
}

void Color4u8::Construct(Color4u8* self) { new (self) Color4u8; }

void Color4u8::Construct(u8 red, u8 green, u8 blue, u8 alpha, Color4u8* self) {
    new (self) Color4u8(red, green, blue, alpha);
}

void Color4u8::Construct(const Color4f& value, Color4u8* self) { new (self) Color4u8(value); }

void Color4u8::Destruct(Color4u8* self) {}

void Color4u8::Set(u8 red, u8 green, u8 blue, u8 alpha) {
    r = red;
    g = green;
    b = blue;
    a = alpha;
}

Color4u8& Color4u8::operator=(const Color4u8& other) = default;

bool Color4u8::operator==(const Color4u8& other) const {
    return r == other.r && g == other.g && b == other.b && a == other.a;
}

// 0x71002e4d68
void Color4u8::SetLerp(const Color4u8& a, const Color4u8& b, f32 t) {
    Set(LerpElement(a.r, b.r, t), LerpElement(a.g, b.g, t), LerpElement(a.b, b.b, t), LerpElement(a.a, b.a, t));
}

Color4u8 Color4u8::CorrectGamma(f32 gamma) const {
    return Color4u8(GammaElement(r, gamma), GammaElement(g, gamma), GammaElement(b, gamma), a);
}

Color4u8 Color4u8::ToSrgb() const { return CorrectGamma(SrgbDefault); }

Color4u8 Color4u8::ToLinear() const { return CorrectGamma(LinearDefault); }

bool Color4u8::IsTransparent() const { return a == 0; }

// 0x71002e5170
Color4u8 Color4u8::Lerp(const Color4u8& a, const Color4u8& b, f32 t) {
    Color4u8 result;
    result.SetLerp(a, b, t);
    return result;
}

const Color4u8& Color4u8::Black() { return static_cast<const Color4u8&>(ConstantBlack); }
const Color4u8& Color4u8::Gray() { return static_cast<const Color4u8&>(ConstantGray); }
const Color4u8& Color4u8::White() { return static_cast<const Color4u8&>(ConstantWhite); }
const Color4u8& Color4u8::Red() { return static_cast<const Color4u8&>(ConstantRed); }
const Color4u8& Color4u8::Green() { return static_cast<const Color4u8&>(ConstantGreen); }
const Color4u8& Color4u8::Blue() { return static_cast<const Color4u8&>(ConstantBlue); }
const Color4u8& Color4u8::Yellow() { return static_cast<const Color4u8&>(ConstantYellow); }
const Color4u8& Color4u8::Magenta() { return static_cast<const Color4u8&>(ConstantMagenta); }
const Color4u8& Color4u8::Cyan() { return static_cast<const Color4u8&>(ConstantCyan); }

Color4f::Color4f(const Color4u8& value) {
    v = float32x4_t{value.r / 255.0f, value.g / 255.0f, value.b / 255.0f, value.a / 255.0f};
}

void Color4f::Construct(Color4f* self) { new (self) Color4f; }

void Color4f::Construct(f32 red, f32 green, f32 blue, f32 alpha, Color4f* self) {
    new (self) Color4f(red, green, blue, alpha);
}

void Color4f::Construct(const Color4u8& value, Color4f* self) { new (self) Color4f(value); }

void Color4f::Destruct(Color4f* self) {}

f32 Color4f::get_r() const { return v[0]; }
f32 Color4f::get_g() const { return v[1]; }
f32 Color4f::get_b() const { return v[2]; }
f32 Color4f::get_a() const { return v[3]; }
void Color4f::set_r(f32 value) { v[0] = value; }
void Color4f::set_g(f32 value) { v[1] = value; }
void Color4f::set_b(f32 value) { v[2] = value; }
void Color4f::set_a(f32 value) { v[3] = value; }

void Color4f::Set(f32 red, f32 green, f32 blue, f32 alpha) { v = float32x4_t{red, green, blue, alpha}; }

Color4f& Color4f::operator=(const Color4f& other) = default;

bool Color4f::operator==(const Color4f& other) const {
    return v[0] == other.v[0] && v[1] == other.v[1] && v[2] == other.v[2] && v[3] == other.v[3];
}

void Color4f::SetLerp(const Color4f& a, const Color4f& b, f32 t) { v = vfmaq_n_f32(a.v, b.v - a.v, t); }

Color4f Color4f::CorrectGamma(f32 gamma) const {
    return Color4f(std::pow(v[0], gamma), std::pow(v[1], gamma), std::pow(v[2], gamma), v[3]);
}

Color4f Color4f::ToSrgb() const { return CorrectGamma(SrgbDefault); }

Color4f Color4f::ToLinear() const { return CorrectGamma(LinearDefault); }

void Color4f::Clamp() {
    v[0] = Saturate(v[0]);
    v[1] = Saturate(v[1]);
    v[2] = Saturate(v[2]);
    v[3] = Saturate(v[3]);
}

void Color4f::Clamp(f32 min, f32 max) {
    v[0] = ClampElement(v[0], min, max);
    v[1] = ClampElement(v[1], min, max);
    v[2] = ClampElement(v[2], min, max);
    v[3] = ClampElement(v[3], min, max);
}

bool Color4f::IsTransparent() const { return v[3] <= 0.0f; }

Color4f Color4f::Lerp(const Color4f& a, const Color4f& b, f32 t) {
    Color4f result;
    result.SetLerp(a, b, t);
    return result;
}

const Color4f& Color4f::Black() {
    static const Color4f s_Color(ConstantBlack);
    return s_Color;
}

const Color4f& Color4f::Gray() {
    static const Color4f s_Color(ConstantGray);
    return s_Color;
}

const Color4f& Color4f::White() {
    static const Color4f s_Color(ConstantWhite);
    return s_Color;
}

const Color4f& Color4f::Red() {
    static const Color4f s_Color(ConstantRed);
    return s_Color;
}

const Color4f& Color4f::Green() {
    static const Color4f s_Color(ConstantGreen);
    return s_Color;
}

const Color4f& Color4f::Blue() {
    static const Color4f s_Color(ConstantBlue);
    return s_Color;
}

const Color4f& Color4f::Yellow() {
    static const Color4f s_Color(ConstantYellow);
    return s_Color;
}

const Color4f& Color4f::Magenta() {
    static const Color4f s_Color(ConstantMagenta);
    return s_Color;
}

const Color4f& Color4f::Cyan() {
    static const Color4f s_Color(ConstantCyan);
    return s_Color;
}

}  // namespace util
