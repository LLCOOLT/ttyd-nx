#include "math/math.h"

#include <algorithm>
#include <cmath>

#include "nn/util/util_MathEst.h"

namespace math {

f32 SinDeg(f32 degree) { return nn::util::SinEst(nn::util::DegreeToRadian(degree)); }
f32 CosDeg(f32 degree) { return nn::util::CosEst(nn::util::DegreeToRadian(degree)); }
f32 TanDeg(f32 degree) { return nn::util::TanEst(nn::util::DegreeToRadian(degree)); }

void TanDeg(f32& pOutSin, f32& pOutCos, f32 degree) {
    nn::util::SinCosEst(&pOutSin, &pOutCos, nn::util::DegreeToRadian(degree));
}

f32 AtanDeg(f32 x) { return nn::util::RadianToDegree(nn::util::AtanEst(x)); }

f32 SinRad(f32 radian) { return nn::util::SinEst(radian); }
f32 CosRad(f32 radian) { return nn::util::CosEst(radian); }
f32 TanRad(f32 radian) { return nn::util::TanEst(radian); }

void TanRad(f32& pOutSin, f32& pOutCos, f32 radian) { nn::util::SinCosEst(&pOutSin, &pOutCos, radian); }

f32 AtanRad(f32 x) { return nn::util::AtanEst(x); }

f32 Atan2Deg(f32 y, f32 x) { return nn::util::RadianToDegree(nn::util::Atan2Est(y, x)); }
f32 Atan2Rad(f32 y, f32 x) { return nn::util::Atan2Est(y, x); }

f32 AsinDeg(f32 x) { return nn::util::RadianToDegree(nn::util::AsinEst(x)); }
f32 AcosDeg(f32 x) { return nn::util::RadianToDegree(nn::util::AcosEst(x)); }
f32 AsinRad(f32 x) { return nn::util::AsinEst(x); }
f32 AcosRad(f32 x) { return nn::util::AcosEst(x); }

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

bool AreEqualRelative(f32 x, f32 y, f32 relativeError) {
    return std::fabs(x - y) <= std::max(std::fabs(x), std::fabs(y)) * relativeError;
}

bool AreEqual(f32 x, f32 y, f32 error) { return AreEqualAbs(x, y, error) || AreEqualRelative(x, y, error); }

f32 Clamp(f32 v, f32 min, f32 max) { return std::fmin(std::fmax(v, min), max); }

}  // namespace math
