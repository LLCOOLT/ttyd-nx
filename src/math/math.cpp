#include "math/math.h"

#include <algorithm>
#include <cmath>

#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"

namespace math {

/** Trigonometry in degrees and radians (nn::util estimates). */
f32 SinDeg(f32 degree) { return nn::util::SinEst(nn::util::DegreeToRadian(degree)); }
f32 CosDeg(f32 degree) { return nn::util::CosEst(nn::util::DegreeToRadian(degree)); }
// FAKE: OUT_OF_LINE_ACCESSOR: the sine (also returned) and cosine of an angle already reduced to one turn, for
// bom_01::updateCrowd's tilt; `lower` is the angle reflected if it is below -pi / 2, the last two are the first
// coefficients. No copy left in main: the link inlines it.
__attribute__((always_inline)) f32 SinCosReduced(f32* pOutSin, f32* pOutCos, f32 radian, f32 lower, f32 halfPi,
                                                 f32 sin0, f32 cos0) {
    const f32 pi = nn::util::detail::FloatPi;
    const f32 minusHalfPi = -halfPi;
    const bool above = radian > halfPi;
    const bool keep = above || !(radian < minusHalfPi);
    const f32 sign = keep ? (above ? -1.0f : 1.0f) : -1.0f;
    const f32 reduced = keep ? (above ? pi - radian : radian) : -pi - radian;
    f32 c = cos0;
    c = nn::util::detail::CosCoefficients[1] - c * (reduced * reduced);
    c = reduced * reduced * c - nn::util::detail::CosCoefficients[2];
    c = reduced * reduced * c + nn::util::detail::CosCoefficients[3];
    c = reduced * reduced * c - nn::util::detail::CosCoefficients[4];
    c = reduced * reduced * c + 1.0f;
    *pOutCos = sign * c;
    f32 s = sin0;
    s = nn::util::detail::SinCoefficients[1] - s * (reduced * reduced);
    s = reduced * reduced * s - nn::util::detail::SinCoefficients[2];
    s = reduced * reduced * s + nn::util::detail::SinCoefficients[3];
    s = reduced * reduced * s - nn::util::detail::SinCoefficients[4];
    s = reduced * reduced * s + 1.0f;
    *pOutSin = reduced * s;
    const f32 x2 = radian > halfPi ? (pi - radian) * (pi - radian) : lower * lower;
    f32 t = sin0;
    t = nn::util::detail::SinCoefficients[1] - t * x2;
    t = x2 * t - nn::util::detail::SinCoefficients[2];
    t = x2 * t + nn::util::detail::SinCoefficients[3];
    t = x2 * t - nn::util::detail::SinCoefficients[4];
    t = x2 * t + 1.0f;
    return reduced * t;
}

// FAKE: OUT_OF_LINE_ACCESSOR: Vec3::set_x, `flags &= ~bits` and `flags |= bits` as calls until the
// link, for rsh_06::updateCrowd. No copy left in main: the link inlines them.
void SetXAtLink(math::Vec3& vec, f32 x) { vec.set_x(x); }
void ClearBitsAtLink(u16& flags, u32 bits) { flags &= ~bits; }
void SetBitsAtLink(u16& flags, u32 bits) { flags |= bits; }

f32 TanDeg(f32 degree) { return nn::util::TanEst(nn::util::DegreeToRadian(degree)); }

void TanDeg(f32& pOutSin, f32& pOutCos, f32 degree) {
    nn::util::SinCosEst(&pOutSin, &pOutCos, nn::util::DegreeToRadian(degree));
}

f32 AtanDeg(f32 x) { return nn::util::RadianToDegree(nn::util::AtanEst(x)); }

// FAKE: nn::util::SinEst written out with `sign` and `y` hidden from the debug info: their
// DBG_VALUEs change the A57 FP load balancing in callers (jin_00 Syugo).
f32 SinRad(f32 radian) {
    __attribute__((nodebug)) float sign;
    float x = nn::util::detail::ReduceRadian(&sign, radian);
    float x2 = x * x;
    __attribute__((nodebug)) float y = nn::util::detail::SinCoefficients[0];
    y = nn::util::detail::SinCoefficients[1] - y * x2;
    y = x2 * y - nn::util::detail::SinCoefficients[2];
    y = nn::util::detail::SinCoefficients[3] + x2 * y;
    y = x2 * y - nn::util::detail::SinCoefficients[4];
    y = x2 * y + 1.0f;
    return x * y;
}
// FAKE: nn::util::CosEst written out with `sign` and `y` hidden from the debug info: their
// DBG_VALUEs change the A57 FP load balancing in callers (jin_07 initTeresa, jin_00 Syugo).
f32 CosRad(f32 radian) {
    __attribute__((nodebug)) float sign;
    float x = nn::util::detail::ReduceRadian(&sign, radian);
    float x2 = x * x;
    __attribute__((nodebug)) float y = nn::util::detail::CosCoefficients[0];
    y = nn::util::detail::CosCoefficients[1] - y * x2;
    y = x2 * y - nn::util::detail::CosCoefficients[2];
    y = nn::util::detail::CosCoefficients[3] + x2 * y;
    y = x2 * y - nn::util::detail::CosCoefficients[4];
    y = x2 * y + 1.0f;
    return sign * y;
}
// The inline hint lets link-time optimisation inline it as main does (calcCamRoad).
// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) inline f32 TanRad(f32 radian) { return nn::util::TanEst(radian); }

void TanRad(f32& pOutSin, f32& pOutCos, f32 radian) { nn::util::SinCosEst(&pOutSin, &pOutCos, radian); }

f32 AtanRad(f32 x) { return nn::util::AtanEst(x); }

f32 Atan2Deg(f32 y, f32 x) { return nn::util::RadianToDegree(nn::util::Atan2Est(y, x)); }
f32 Atan2Rad(f32 y, f32 x) { return nn::util::Atan2Est(y, x); }

f32 AsinDeg(f32 x) { return nn::util::RadianToDegree(nn::util::AsinEst(x)); }
f32 AcosDeg(f32 x) { return nn::util::RadianToDegree(nn::util::AcosEst(x)); }
f32 AsinRad(f32 x) { return nn::util::AsinEst(x); }
f32 AcosRad(f32 x) { return nn::util::AcosEst(x); }

/** Wrappers around the C library. */
f32 Sinh(f32 x) { return std::sinh(x); }
f32 Cosh(f32 x) { return std::cosh(x); }
f32 Tanh(f32 x) { return std::tanh(x); }
f32 Asinh(f32 x) { return std::asinh(x); }
f32 Acosh(f32 x) { return std::acosh(x); }
f32 Atanh(f32 x) { return std::atanh(x); }
f32 Exp(f32 x) { return std::exp(x); }
f32 Exp2(f32 x) { return std::exp2(x); }
f32 Expm1(f32 x) { return std::expm1(x); }
f32 Log(f32 x) { return std::log(x); }
f32 Log10(f32 x) { return std::log10(x); }
f32 Log1p(f32 x) { return std::log1p(x); }
f32 Log2(f32 x) { return std::log2(x); }
f32 Ldexp(f32 x, s32 y) { return std::ldexp(x, y); }
f32 Frexp(f32 x, s32& y) { return std::frexp(x, &y); }
s32 Ilogb(f32 x) { return std::ilogb(x); }
f32 Logb(f32 x) { return std::logb(x); }
f32 Modf(f32 x, f32& y) { return std::modf(x, &y); }
f32 Scalbn(f32 x, s32 y) { return std::scalbn(x, y); }
f32 Pow(f32 x, f32 y) { return std::pow(x, y); }
f32 Sqrt(f32 x) { return std::sqrt(x); }
f32 Cbrt(f32 x) { return std::cbrt(x); }
f32 Hypot(f32 x, f32 y) { return std::hypot(x, y); }
f32 FAbs(f32 x) { return std::fabs(x); }
f32 Erf(f32 x) { return std::erf(x); }
f32 Erfc(f32 x) { return std::erfc(x); }
f32 Tgamma(f32 x) { return std::tgamma(x); }
f32 Lgamma(f32 x) { return std::lgamma(x); }
f32 Ceil(f32 x) { return std::ceil(x); }
f32 Floor(f32 x) { return std::floor(x); }
f32 Trunc(f32 x) { return std::trunc(x); }
f32 Round(f32 x) { return std::round(x); }
f32 Nearbyint(f32 x) { return std::nearbyint(x); }
f32 Rint(f32 x) { return std::rint(x); }
f32 Fmod(f32 x, f32 y) { return std::fmod(x, y); }
f32 Remainder(f32 x, f32 y) { return std::remainder(x, y); }
f32 Remquo(f32 x, f32 y, s32& i) { return std::remquo(x, y, &i); }
f32 Copysign(f32 x, f32 y) { return std::copysign(x, y); }
/** The quiet NaN of `std::nanf` for the tag `x`. */
f32 Nan(as::string x) { return std::nanf(x.c_str()); }

f32 Nextafter(f32 x, f32 y) { return std::nextafter(x, y); }
f32 Min(f32 v1, f32 v2) { return std::fmin(v1, v2); }
f32 Max(f32 v1, f32 v2) { return std::fmax(v1, v2); }
f32 Dim(f32 v1, f32 v2) { return std::fdim(v1, v2); }
f32 Fma(f32 x, f32 y, f32 z) { return std::fma(x, y, z); }
f32 J0(f32 x) { return ::j0f(x); }
f32 J1(f32 x) { return ::j1f(x); }
f32 Jn(s32 i, f32 x) { return ::jnf(i, x); }
f32 Y0(f32 x) { return ::y0f(x); }
f32 Y1(f32 x) { return ::y1f(x); }
f32 Yn(s32 i, f32 x) { return ::ynf(i, x); }

/** Classification and comparison. */
s32 Fpclassify(f32 x) { return std::fpclassify(x); }
bool IsFinite(f32 x) { return std::isfinite(x); }
bool IsInf(f32 x) { return std::isinf(x); }
bool IsNan(f32 x) { return std::isnan(x); }
bool IsNormal(f32 x) { return std::isnormal(x); }
bool Signbit(f32 x) { return std::signbit(x); }
bool IsGreater(f32 x, f32 y) { return __builtin_isgreater(x, y); }
bool IsGreaterequal(f32 x, f32 y) { return __builtin_isgreaterequal(x, y); }
bool IsLess(f32 x, f32 y) { return __builtin_isless(x, y); }
bool IsLessequal(f32 x, f32 y) { return __builtin_islessequal(x, y); }
bool IsLessgreater(f32 x, f32 y) { return __builtin_islessgreater(x, y); }
bool IsUnordered(f32 x, f32 y) { return std::isunordered(x, y); }

f32 Rcp(f32 x) { return 1.0f / x; }
f32 Rsqrt(f32 x) { return 1.0f / std::sqrt(x); }

bool AreEqualAbs(f32 x, f32 y, f32 absError) { return std::fabs(x - y) <= absError; }

/** Whether two numbers differ by no more than `relativeError` of the larger one. */
bool AreEqualRelative(f32 x, f32 y, f32 relativeError) {
    return std::fabs(x - y) <= std::max(std::fabs(x), std::fabs(y)) * relativeError;
}

bool AreEqual(f32 x, f32 y, f32 error) { return AreEqualAbs(x, y, error) || AreEqualRelative(x, y, error); }

f32 Clamp(f32 v, f32 min, f32 max) { return std::fmin(std::fmax(v, min), max); }

}  // namespace math

/** The script API of the scalar functions (namespace `math`). */
static as::RegisterGlobalProperty s_F32_MAX("math", "f32 F32_MAX", &math::F32_MAX);
static as::RegisterGlobalFunction s_SinDeg("math", asFUNCTION(math::SinDeg), "f32 SinDeg(f32 degree)");
static as::RegisterGlobalFunction s_CosDeg("math", asFUNCTION(math::CosDeg), "f32 CosDeg(f32 degree)");
static as::RegisterGlobalFunction s_TanDeg("math", asFUNCTIONPR(math::TanDeg, (f32), f32), "f32 TanDeg(f32 degree)");
static as::RegisterGlobalFunction s_TanDeg2("math", asFUNCTIONPR(math::TanDeg, (f32&, f32&, f32), void), "f32 TanDeg(f32& pOutSin, f32& pOutCos, f32 degree)");
static as::RegisterGlobalFunction s_AtanDeg("math", asFUNCTION(math::AtanDeg), "f32 AtanDeg(f32 x)");
static as::RegisterGlobalFunction s_Atan2Deg("math", asFUNCTION(math::Atan2Deg), "f32 Atan2Deg(f32 y, f32 x)");
static as::RegisterGlobalFunction s_AsinDeg("math", asFUNCTION(math::AsinDeg), "f32 AsinDeg(f32 x)");
static as::RegisterGlobalFunction s_AcosDeg("math", asFUNCTION(math::AcosDeg), "f32 AcosDeg(f32 x)");
static as::RegisterGlobalFunction s_SinRad("math", asFUNCTION(math::SinRad), "f32 SinRad(f32 radian)");
static as::RegisterGlobalFunction s_CosRad("math", asFUNCTION(math::CosRad), "f32 CosRad(f32 radian)");
static as::RegisterGlobalFunction s_TanRad("math", asFUNCTIONPR(math::TanRad, (f32), f32), "f32 TanRad(f32 radian)");
static as::RegisterGlobalFunction s_TanRad2("math", asFUNCTIONPR(math::TanRad, (f32&, f32&, f32), void), "f32 TanRad(f32& pOutSin, f32& pOutCos, f32 radian)");
static as::RegisterGlobalFunction s_AtanRad("math", asFUNCTION(math::AtanRad), "f32 AtanRad(f32 x)");
static as::RegisterGlobalFunction s_Atan2Rad("math", asFUNCTION(math::Atan2Rad), "f32 Atan2Rad(f32 y, f32 x)");
static as::RegisterGlobalFunction s_AsinRad("math", asFUNCTION(math::AsinRad), "f32 AsinRad(f32 x)");
static as::RegisterGlobalFunction s_AcosRad("math", asFUNCTION(math::AcosRad), "f32 AcosRad(f32 x)");
static as::RegisterGlobalFunction s_Sinh("math", asFUNCTION(math::Sinh), "f32 Sinh(f32 x)");
static as::RegisterGlobalFunction s_Cosh("math", asFUNCTION(math::Cosh), "f32 Cosh(f32 x)");
static as::RegisterGlobalFunction s_Tanh("math", asFUNCTION(math::Tanh), "f32 Tanh(f32 x)");
static as::RegisterGlobalFunction s_Asinh("math", asFUNCTION(math::Asinh), "f32 Asinh(f32 x)");
static as::RegisterGlobalFunction s_Acosh("math", asFUNCTION(math::Acosh), "f32 Acosh(f32 x)");
static as::RegisterGlobalFunction s_Atanh("math", asFUNCTION(math::Atanh), "f32 Atanh(f32 x)");
static as::RegisterGlobalFunction s_Exp("math", asFUNCTION(math::Exp), "f32 Exp(f32 x)");
static as::RegisterGlobalFunction s_Exp2("math", asFUNCTION(math::Exp2), "f32 Exp2(f32 x)");
static as::RegisterGlobalFunction s_Expm1("math", asFUNCTION(math::Expm1), "f32 Expm1(f32 x)");
static as::RegisterGlobalFunction s_Log("math", asFUNCTION(math::Log), "f32 Log(f32 x)");
static as::RegisterGlobalFunction s_Log10("math", asFUNCTION(math::Log10), "f32 Log10(f32 x)");
static as::RegisterGlobalFunction s_Log1p("math", asFUNCTION(math::Log1p), "f32 Log1p(f32 x)");
static as::RegisterGlobalFunction s_Log2("math", asFUNCTION(math::Log2), "f32 Log2(f32 x)");
static as::RegisterGlobalFunction s_Ldexp("math", asFUNCTION(math::Ldexp), "f32 Ldexp(f32 x, s32 y)");
static as::RegisterGlobalFunction s_Frexp("math", asFUNCTION(math::Frexp), "f32 Frexp(f32 x, s32 &y)");
static as::RegisterGlobalFunction s_Ilogb("math", asFUNCTION(math::Ilogb), "s32 Ilogb(f32 x)");
static as::RegisterGlobalFunction s_Logb("math", asFUNCTION(math::Logb), "f32 Logb(f32 x)");
static as::RegisterGlobalFunction s_Modf("math", asFUNCTION(math::Modf), "f32 Modf(f32 x, f32 &y)");
static as::RegisterGlobalFunction s_Scalbn("math", asFUNCTION(math::Scalbn), "f32 Scalbn(f32 x, s32 y)");
static as::RegisterGlobalFunction s_Pow("math", asFUNCTION(math::Pow), "f32 Pow(f32 x, f32 y)");
static as::RegisterGlobalFunction s_Sqrt("math", asFUNCTION(math::Sqrt), "f32 Sqrt(f32 x)");
static as::RegisterGlobalFunction s_Cbrt("math", asFUNCTION(math::Cbrt), "f32 Cbrt(f32 x)");
static as::RegisterGlobalFunction s_Hypot("math", asFUNCTION(math::Hypot), "f32 Hypot(f32 x, f32 y)");
static as::RegisterGlobalFunction s_FAbs("math", asFUNCTION(math::FAbs), "f32 FAbs(f32 x)");
static as::RegisterGlobalFunction s_Erf("math", asFUNCTION(math::Erf), "f32 Erf(f32 x)");
static as::RegisterGlobalFunction s_Erfc("math", asFUNCTION(math::Erfc), "f32 Erfc(f32 x)");
static as::RegisterGlobalFunction s_Tgamma("math", asFUNCTION(math::Tgamma), "f32 Tgamma(f32 x)");
static as::RegisterGlobalFunction s_Lgamma("math", asFUNCTION(math::Lgamma), "f32 Lgamma(f32 x)");
static as::RegisterGlobalFunction s_Ceil("math", asFUNCTION(math::Ceil), "f32 Ceil(f32 x)");
static as::RegisterGlobalFunction s_Floor("math", asFUNCTION(math::Floor), "f32 Floor(f32 x)");
static as::RegisterGlobalFunction s_Trunc("math", asFUNCTION(math::Trunc), "f32 Trunc(f32 x)");
static as::RegisterGlobalFunction s_Round("math", asFUNCTION(math::Round), "f32 Round(f32 x)");
static as::RegisterGlobalFunction s_Nearbyint("math", asFUNCTION(math::Nearbyint), "f32 Nearbyint(f32 x)");
static as::RegisterGlobalFunction s_Rint("math", asFUNCTION(math::Rint), "f32 Rint(f32 x)");
static as::RegisterGlobalFunction s_Fmod("math", asFUNCTION(math::Fmod), "f32 Fmod(f32 x, f32 y)");
static as::RegisterGlobalFunction s_Remainder("math", asFUNCTION(math::Remainder), "f32 Remainder(f32 x, f32 y)");
static as::RegisterGlobalFunction s_Remquo("math", asFUNCTION(math::Remquo), "f32 Remquo(f32 x, f32 y, s32 &i)");
static as::RegisterGlobalFunction s_Copysign("math", asFUNCTION(math::Copysign), "f32 Copysign(f32 x, f32 y)");
static as::RegisterGlobalFunction s_Nan("math", asFUNCTION(math::Nan), "f32 Nan(string x)");
static as::RegisterGlobalFunction s_Nextafter("math", asFUNCTION(math::Nextafter), "f32 Nextafter(f32 x, f32 y)");
static as::RegisterGlobalFunction s_Min("math", asFUNCTION(math::Min), "f32 Min(f32 v1, f32 v2)");
static as::RegisterGlobalFunction s_Max("math", asFUNCTION(math::Max), "f32 Max(f32 v1, f32 v2)");
static as::RegisterGlobalFunction s_Dim("math", asFUNCTION(math::Dim), "f32 Dim(f32 v1, f32 v2)");
static as::RegisterGlobalFunction s_Fma("math", asFUNCTION(math::Fma), "f32 Fma(f32 x, f32 y, f32 z)");
static as::RegisterGlobalFunction s_J0("math", asFUNCTION(math::J0), "f32 J0(f32 x)");
static as::RegisterGlobalFunction s_J1("math", asFUNCTION(math::J1), "f32 J1(f32 x)");
static as::RegisterGlobalFunction s_Jn("math", asFUNCTION(math::Jn), "f32 Jn(s32 i, f32 x)");
static as::RegisterGlobalFunction s_Y0("math", asFUNCTION(math::Y0), "f32 Y0(f32 x)");
static as::RegisterGlobalFunction s_Y1("math", asFUNCTION(math::Y1), "f32 Y1(f32 x)");
static as::RegisterGlobalFunction s_Yn("math", asFUNCTION(math::Yn), "f32 Yn(s32 i, f32 x)");
static as::RegisterGlobalFunction s_Fpclassify("math", asFUNCTION(math::Fpclassify), "s32 Fpclassify(f32 x)");
static as::RegisterGlobalFunction s_IsFinite("math", asFUNCTION(math::IsFinite), "bool IsFinite(f32 x)");
static as::RegisterGlobalFunction s_IsInf("math", asFUNCTION(math::IsInf), "bool IsInf(f32 x)");
static as::RegisterGlobalFunction s_IsNan("math", asFUNCTION(math::IsNan), "bool IsNan(f32 x)");
static as::RegisterGlobalFunction s_IsNormal("math", asFUNCTION(math::IsNormal), "bool IsNormal(f32 x)");
static as::RegisterGlobalFunction s_Signbit("math", asFUNCTION(math::Signbit), "bool Signbit(f32 x)");
static as::RegisterGlobalFunction s_IsGreater("math", asFUNCTION(math::IsGreater), "bool IsGreater(f32 x, f32 y)");
static as::RegisterGlobalFunction s_IsGreaterequal("math", asFUNCTION(math::IsGreaterequal), "bool IsGreaterequal(f32 x, f32 y)");
static as::RegisterGlobalFunction s_IsLess("math", asFUNCTION(math::IsLess), "bool IsLess(f32 x, f32 y)");
static as::RegisterGlobalFunction s_IsLessequal("math", asFUNCTION(math::IsLessequal), "bool IsLessequal(f32 x, f32 y)");
static as::RegisterGlobalFunction s_IsLessgreater("math", asFUNCTION(math::IsLessgreater), "bool IsLessgreater(f32 x, f32 y)");
static as::RegisterGlobalFunction s_IsUnordered("math", asFUNCTION(math::IsUnordered), "bool IsUnordered(f32 x, f32 y)");
static as::RegisterGlobalFunction s_Rcp("math", asFUNCTION(math::Rcp), "f32 Rcp(f32 x)");
static as::RegisterGlobalFunction s_Rsqrt("math", asFUNCTION(math::Rsqrt), "f32 Rsqrt(f32 x)");
static as::RegisterGlobalFunction s_AreEqualAbs("math", asFUNCTION(math::AreEqualAbs), "bool AreEqualAbs(f32 x, f32 y, f32 absError)");
static as::RegisterGlobalFunction s_AreEqualRelative("math", asFUNCTION(math::AreEqualRelative), "bool AreEqualRelative(f32 x, f32 y, f32 relativeError)");
static as::RegisterGlobalFunction s_AreEqual("math", asFUNCTION(math::AreEqual), "bool AreEqual(f32 x, f32 y, f32 error)");
static as::RegisterGlobalFunction s_Clamp("math", asFUNCTION(math::Clamp), "f32 Clamp(f32 v, f32 min, f32 max)");
