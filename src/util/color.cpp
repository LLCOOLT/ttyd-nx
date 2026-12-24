#include "util/color.h"

#include <cmath>

#include "as/register.h"

namespace util {

namespace {

/** `value`, but at least `min` and at most `max`. */
inline f32 ClampElement(f32 value, f32 min, f32 max) {
    f32 result = value;
    if (value < min) {
        result = min;
    } else if (value > max) {
        result = max;
    }
    return result;
}

/** `value`, but at least 0 and at most 1. */
inline f32 Saturate(f32 value) {
    return ClampElement(value, 0.0f, 1.0f);
}

/** A part of a colour from 0 to 1 as a byte. */
inline u8 ToElement(f32 value) {
    return static_cast<u8>(Saturate(value) * 255.0f);
}

/** A part of a colour as a byte, raised to the power `gamma`. */
inline u8 GammaElement(u8 value, f32 gamma) {
    return ToElement(std::pow(value / 255.0f, gamma));
}

}  // namespace

const u8 Color4u8::ElementMax = 255;
const u8 Color4u8::ElementMin = 0;

/** The colour `value` with bytes for its parts. */
Color4u8::Color4u8(const Color4f& value) {
    r = ToElement(value.v[0]);
    g = ToElement(value.v[1]);
    b = ToElement(value.v[2]);
    a = ToElement(value.v[3]);
}

/** The script constructor without arguments. */
void Color4u8::Construct(Color4u8* self) {
    new (self) Color4u8;
}

/** The script constructor from the four parts. */
void Color4u8::Construct(u8 red, u8 green, u8 blue, u8 alpha, Color4u8* self) {
    new (self) Color4u8(red, green, blue, alpha);
}

/** The script constructor from the other colour type. */
void Color4u8::Construct(const Color4f& value, Color4u8* self) {
    new (self) Color4u8(value);
}

/** The script destructor: has nothing to do. */
void Color4u8::Destruct(Color4u8* self) {}

/** Sets the four parts. */
void Color4u8::Set(u8 red, u8 green, u8 blue, u8 alpha) {
    r = red;
    g = green;
    b = blue;
    a = alpha;
}

Color4u8& Color4u8::operator=(const Color4u8& other) = default;

/** Whether the two colours are equal. */
bool Color4u8::operator==(const Color4u8& other) const {
    return r == other.r && g == other.g && b == other.b && a == other.a;
}

/** This colour becomes `a` blended towards `b` by `t`. */
void Color4u8::SetLerp(const Color4u8& a, const Color4u8& b, f32 t) {
    Set(static_cast<u8>(a.r + (b.r - a.r) * t), static_cast<u8>(a.g + (b.g - a.g) * t),
        static_cast<u8>(a.b + (b.b - a.b) * t), static_cast<u8>(a.a + (b.a - a.a) * t));
}

/** Every channel but alpha raised to the power `gamma`. */
Color4u8 Color4u8::CorrectGamma(f32 gamma) const {
    return Color4u8(GammaElement(r, gamma), GammaElement(g, gamma), GammaElement(b, gamma), a);
}

/** The colour made brighter for the screen. */
Color4u8 Color4u8::ToSrgb() const {
    return CorrectGamma(SrgbDefault);
}

/** The colour made darker for calculations. */
Color4u8 Color4u8::ToLinear() const {
    return CorrectGamma(LinearDefault);
}

/** Whether nothing of the colour shows: alpha is 0. */
bool Color4u8::IsTransparent() const {
    return a == 0;
}

/** The colour between `a` and `b`, at `t` from 0 to 1. */
Color4u8 Color4u8::Lerp(const Color4u8& a, const Color4u8& b, f32 t) {
    Color4u8 result;
    result.SetLerp(a, b, t);
    return result;
}

/** Black, with full alpha. */
const Color4u8& Color4u8::Black() {
    return static_cast<const Color4u8&>(ConstantBlack);
}
/** Gray, with full alpha. */
const Color4u8& Color4u8::Gray() {
    return static_cast<const Color4u8&>(ConstantGray);
}
/** White, with full alpha. */
const Color4u8& Color4u8::White() {
    return static_cast<const Color4u8&>(ConstantWhite);
}
/** Red, with full alpha. */
const Color4u8& Color4u8::Red() {
    return static_cast<const Color4u8&>(ConstantRed);
}
/** Green, with full alpha. */
const Color4u8& Color4u8::Green() {
    return static_cast<const Color4u8&>(ConstantGreen);
}
/** Blue, with full alpha. */
const Color4u8& Color4u8::Blue() {
    return static_cast<const Color4u8&>(ConstantBlue);
}
/** Yellow, with full alpha. */
const Color4u8& Color4u8::Yellow() {
    return static_cast<const Color4u8&>(ConstantYellow);
}
/** Magenta, with full alpha. */
const Color4u8& Color4u8::Magenta() {
    return static_cast<const Color4u8&>(ConstantMagenta);
}
/** Cyan, with full alpha. */
const Color4u8& Color4u8::Cyan() {
    return static_cast<const Color4u8&>(ConstantCyan);
}

/** The colour `value` with its parts from 0 to 1. */
Color4f::Color4f(const Color4u8& value) {
    v = float32x4_t{value.r / 255.0f, value.g / 255.0f, value.b / 255.0f, value.a / 255.0f};
}

/** The script constructor without arguments. */
void Color4f::Construct(Color4f* self) {
    new (self) Color4f;
}

/** The script constructor from the four parts. */
void Color4f::Construct(f32 red, f32 green, f32 blue, f32 alpha, Color4f* self) {
    new (self) Color4f(red, green, blue, alpha);
}

/** The script constructor from the other colour type. */
void Color4f::Construct(const Color4u8& value, Color4f* self) {
    new (self) Color4f(value);
}

/** The script destructor: has nothing to do. */
void Color4f::Destruct(Color4f* self) {}

/** The red part. */
f32 Color4f::get_r() const {
    return v[0];
}
/** The green part. */
f32 Color4f::get_g() const {
    return v[1];
}
/** The blue part. */
f32 Color4f::get_b() const {
    return v[2];
}
/** The alpha part. */
f32 Color4f::get_a() const {
    return v[3];
}
/** Sets the red part. */
void Color4f::set_r(f32 value) {
    v[0] = value;
}
/** Sets the green part. */
void Color4f::set_g(f32 value) {
    v[1] = value;
}
/** Sets the blue part. */
void Color4f::set_b(f32 value) {
    v[2] = value;
}
/** Sets the alpha part. */
void Color4f::set_a(f32 value) {
    v[3] = value;
}

/** Sets the four parts. */
void Color4f::Set(f32 red, f32 green, f32 blue, f32 alpha) {
    v = float32x4_t{red, green, blue, alpha};
}

Color4f& Color4f::operator=(const Color4f& other) = default;

/** Whether the two colours are equal. */
bool Color4f::operator==(const Color4f& other) const {
    return v[0] == other.v[0] && v[1] == other.v[1] && v[2] == other.v[2] && v[3] == other.v[3];
}

/** Makes this the colour `t` of the way from `a` to `b`. */
void Color4f::SetLerp(const Color4f& a, const Color4f& b, f32 t) {
    v = vfmaq_n_f32(a.v, b.v - a.v, t);
}

/** Every part but alpha raised to the power `gamma`. */
Color4f Color4f::CorrectGamma(f32 gamma) const {
    return Color4f(std::pow(v[0], gamma), std::pow(v[1], gamma), std::pow(v[2], gamma), v[3]);
}

/** The colour made brighter for the screen. */
Color4f Color4f::ToSrgb() const {
    return CorrectGamma(SrgbDefault);
}

/** The colour made darker for calculations. */
Color4f Color4f::ToLinear() const {
    return CorrectGamma(LinearDefault);
}

/** Limits the four parts to 0 to 1. */
void Color4f::Clamp() {
    v[0] = Saturate(v[0]);
    v[1] = Saturate(v[1]);
    v[2] = Saturate(v[2]);
    v[3] = Saturate(v[3]);
}

/** Limits the four parts to `min` to `max`. */
void Color4f::Clamp(f32 min, f32 max) {
    v[0] = ClampElement(v[0], min, max);
    v[1] = ClampElement(v[1], min, max);
    v[2] = ClampElement(v[2], min, max);
    v[3] = ClampElement(v[3], min, max);
}

/** Whether nothing of the colour shows: alpha is 0. */
bool Color4f::IsTransparent() const {
    return v[3] <= 0.0f;
}

/** The colour between `a` and `b`, at `t` from 0 to 1. */
Color4f Color4f::Lerp(const Color4f& a, const Color4f& b, f32 t) {
    Color4f result;
    result.SetLerp(a, b, t);
    return result;
}

/** Black, with full alpha. */
const Color4f& Color4f::Black() {
    static const Color4f s_Color(ConstantBlack);
    return s_Color;
}

/** Gray, with full alpha. */
const Color4f& Color4f::Gray() {
    static const Color4f s_Color(ConstantGray);
    return s_Color;
}

/** White, with full alpha. */
const Color4f& Color4f::White() {
    static const Color4f s_Color(ConstantWhite);
    return s_Color;
}

/** Red, with full alpha. */
const Color4f& Color4f::Red() {
    static const Color4f s_Color(ConstantRed);
    return s_Color;
}

/** Green, with full alpha. */
const Color4f& Color4f::Green() {
    static const Color4f s_Color(ConstantGreen);
    return s_Color;
}

/** Blue, with full alpha. */
const Color4f& Color4f::Blue() {
    static const Color4f s_Color(ConstantBlue);
    return s_Color;
}

/** Yellow, with full alpha. */
const Color4f& Color4f::Yellow() {
    static const Color4f s_Color(ConstantYellow);
    return s_Color;
}

/** Magenta, with full alpha. */
const Color4f& Color4f::Magenta() {
    static const Color4f s_Color(ConstantMagenta);
    return s_Color;
}

/** Cyan, with full alpha. */
const Color4f& Color4f::Cyan() {
    static const Color4f s_Color(ConstantCyan);
    return s_Color;
}

/** The script registrations. */
static as::RegisterObjectType s_TypeColor4u8("util", "Color4u8", sizeof(Color4u8), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK | asOBJ_APP_CLASS_ALLINTS);
static as::RegisterObjectBehaviour s_Color4u8Construct("util", "Color4u8", asFUNCTIONPR(Color4u8::Construct, (Color4u8*), void), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Color4u8Construct2("util", "Color4u8", asFUNCTIONPR(Color4u8::Construct, (u8, u8, u8, u8, Color4u8*), void), "void f(u8 red, u8 green, u8 blue, u8 alpha = util::Color4u8::ElementMax)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Color4u8Construct3("util", "Color4u8", asFUNCTIONPR(Color4u8::Construct, (const Color4f&, Color4u8*), void), "void f(const Color4f& value)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Color4u8Destruct("util", "Color4u8", asFUNCTION(Color4u8::Destruct), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectProperty s_Color4u8_r("util", "Color4u8", "u8 r", 0);
static as::RegisterObjectProperty s_Color4u8_g("util", "Color4u8", "u8 g", 1);
static as::RegisterObjectProperty s_Color4u8_b("util", "Color4u8", "u8 b", 2);
static as::RegisterObjectProperty s_Color4u8_a("util", "Color4u8", "u8 a", 3);
static as::RegisterObjectMethod s_Color4u8_Set("util", "Color4u8", asMETHOD(Color4u8, Set), "void Set(as_u8 red, as_u8 green, as_u8 blue, as_u8 alpha)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4u8_opAssign("util", "Color4u8", asMETHOD(Color4u8, operator=), "Color4u8 &opAssign(const Color4u8 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4u8_opEquals("util", "Color4u8", asMETHOD(Color4u8, operator==), "bool opEquals(const Color4u8 &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4u8_SetLerp("util", "Color4u8", asMETHOD(Color4u8, SetLerp), "void SetLerp(const Color4u8& a, const Color4u8& b, as_f32 t)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4u8_CorrectGamma("util", "Color4u8", asMETHOD(Color4u8, CorrectGamma), "Color4u8 CorrectGamma(as_f32 gamma) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4u8_ToSrgb("util", "Color4u8", asMETHOD(Color4u8, ToSrgb), "Color4u8 ToSrgb() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4u8_ToLinear("util", "Color4u8", asMETHOD(Color4u8, ToLinear), "Color4u8 ToLinear() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4u8_IsTransparent("util", "Color4u8", asMETHOD(Color4u8, IsTransparent), "bool IsTransparent() const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_Color4u8_Lerp("util::Color4u8", asFUNCTION(Color4u8::Lerp), "Color4u8 Lerp(const Color4u8& a, const Color4u8& b, f32 t)");
static as::RegisterGlobalProperty s_Color4u8_ElementMax("util::Color4u8", "as_u8 ElementMax", &Color4u8::ElementMax);
static as::RegisterGlobalProperty s_Color4u8_ElementMin("util::Color4u8", "as_u8 ElementMin", &Color4u8::ElementMin);
static as::RegisterGlobalFunction s_Color4u8_Black("util::Color4u8", asFUNCTION(Color4u8::Black), "const Color4u8& Black()");
static as::RegisterGlobalFunction s_Color4u8_Gray("util::Color4u8", asFUNCTION(Color4u8::Gray), "const Color4u8& Gray()");
static as::RegisterGlobalFunction s_Color4u8_White("util::Color4u8", asFUNCTION(Color4u8::White), "const Color4u8& White()");
static as::RegisterGlobalFunction s_Color4u8_Red("util::Color4u8", asFUNCTION(Color4u8::Red), "const Color4u8& Red()");
static as::RegisterGlobalFunction s_Color4u8_Green("util::Color4u8", asFUNCTION(Color4u8::Green), "const Color4u8& Green()");
static as::RegisterGlobalFunction s_Color4u8_Blue("util::Color4u8", asFUNCTION(Color4u8::Blue), "const Color4u8& Blue()");
static as::RegisterGlobalFunction s_Color4u8_Yellow("util::Color4u8", asFUNCTION(Color4u8::Yellow), "const Color4u8& Yellow()");
static as::RegisterGlobalFunction s_Color4u8_Magenta("util::Color4u8", asFUNCTION(Color4u8::Magenta), "const Color4u8& Magenta()");
static as::RegisterGlobalFunction s_Color4u8_Cyan("util::Color4u8", asFUNCTION(Color4u8::Cyan), "const Color4u8& Cyan()");

static as::RegisterObjectType s_TypeColor4f("util", "Color4f", sizeof(Color4f), asOBJ_VALUE | asOBJ_APP_CLASS_C | asOBJ_APP_CLASS_ALLFLOATS);
static as::RegisterObjectBehaviour s_Color4fConstruct("util", "Color4f", asFUNCTIONPR(Color4f::Construct, (Color4f*), void), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Color4fConstruct2("util", "Color4f", asFUNCTIONPR(Color4f::Construct, (f32, f32, f32, f32, Color4f*), void), "void f(f32 red, f32 green, f32 blue, f32 alpha = 1.0f)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Color4fConstruct3("util", "Color4f", asFUNCTIONPR(Color4f::Construct, (const Color4u8&, Color4f*), void), "void f(const Color4u8& value)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_Color4fDestruct("util", "Color4f", asFUNCTION(Color4f::Destruct), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_Color4f_get_r("util", "Color4f", asMETHOD(Color4f, get_r), "f32 get_r() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_get_g("util", "Color4f", asMETHOD(Color4f, get_g), "f32 get_g() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_get_b("util", "Color4f", asMETHOD(Color4f, get_b), "f32 get_b() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_get_a("util", "Color4f", asMETHOD(Color4f, get_a), "f32 get_a() const property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_set_r("util", "Color4f", asMETHOD(Color4f, set_r), "void set_r(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_set_g("util", "Color4f", asMETHOD(Color4f, set_g), "void set_g(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_set_b("util", "Color4f", asMETHOD(Color4f, set_b), "void set_b(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_set_a("util", "Color4f", asMETHOD(Color4f, set_a), "void set_a(f32 v) property", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_Set("util", "Color4f", asMETHOD(Color4f, Set), "void Set(as_f32 red, as_f32 green, as_f32 blue, as_f32 alpha)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_opAssign("util", "Color4f", asMETHOD(Color4f, operator=), "Color4f &opAssign(const Color4f &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_opEquals("util", "Color4f", asMETHOD(Color4f, operator==), "bool opEquals(const Color4f &)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_SetLerp("util", "Color4f", asMETHOD(Color4f, SetLerp), "void SetLerp(const Color4f& a, const Color4f& b, as_f32 t)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_CorrectGamma("util", "Color4f", asMETHOD(Color4f, CorrectGamma), "Color4f CorrectGamma(as_f32 gamma) const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_ToSrgb("util", "Color4f", asMETHOD(Color4f, ToSrgb), "Color4f ToSrgb() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_ToLinear("util", "Color4f", asMETHOD(Color4f, ToLinear), "Color4f ToLinear() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_Clamp("util", "Color4f", asMETHODPR(Color4f, Clamp, (), void), "void Clamp()", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_Clamp2("util", "Color4f", asMETHODPR(Color4f, Clamp, (f32, f32), void), "void Clamp(as_f32 a, as_f32 b)", asCALL_THISCALL);
static as::RegisterObjectMethod s_Color4f_IsTransparent("util", "Color4f", asMETHOD(Color4f, IsTransparent), "bool IsTransparent() const", asCALL_THISCALL);
static as::RegisterGlobalFunction s_Color4f_Lerp("util::Color4f", asFUNCTION(Color4f::Lerp), "Color4f Lerp(const Color4f& a, const Color4f& b, f32 t)");
static as::RegisterGlobalFunction s_Color4f_Black("util::Color4f", asFUNCTION(Color4f::Black), "const Color4f& Black()");
static as::RegisterGlobalFunction s_Color4f_Gray("util::Color4f", asFUNCTION(Color4f::Gray), "const Color4f& Gray()");
static as::RegisterGlobalFunction s_Color4f_White("util::Color4f", asFUNCTION(Color4f::White), "const Color4f& White()");
static as::RegisterGlobalFunction s_Color4f_Red("util::Color4f", asFUNCTION(Color4f::Red), "const Color4f& Red()");
static as::RegisterGlobalFunction s_Color4f_Green("util::Color4f", asFUNCTION(Color4f::Green), "const Color4f& Green()");
static as::RegisterGlobalFunction s_Color4f_Blue("util::Color4f", asFUNCTION(Color4f::Blue), "const Color4f& Blue()");
static as::RegisterGlobalFunction s_Color4f_Yellow("util::Color4f", asFUNCTION(Color4f::Yellow), "const Color4f& Yellow()");
static as::RegisterGlobalFunction s_Color4f_Magenta("util::Color4f", asFUNCTION(Color4f::Magenta), "const Color4f& Magenta()");
static as::RegisterGlobalFunction s_Color4f_Cyan("util::Color4f", asFUNCTION(Color4f::Cyan), "const Color4f& Cyan()");

}  // namespace util
