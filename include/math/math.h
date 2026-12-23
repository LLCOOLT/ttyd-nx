#pragma once

// Scalar functions of the script namespace `math` (registered as `f32 SinDeg(f32 degree)` and so on).

#include "as/string.h"
#include "types.h"

namespace math {

// The largest finite f32 (script property `f32 F32_MAX`).
const f32 F32_MAX = 3.4028235e38f;

/** Trigonometry in degrees and radians (nn::util estimates). */
f32 SinDeg(f32 degree);
f32 CosDeg(f32 degree);
f32 TanDeg(f32 degree);
void TanDeg(f32& pOutSin, f32& pOutCos, f32 degree);
f32 AtanDeg(f32 x);
f32 Atan2Deg(f32 y, f32 x);
f32 AsinDeg(f32 x);
f32 AcosDeg(f32 x);
f32 SinRad(f32 radian);
f32 CosRad(f32 radian);
f32 TanRad(f32 radian);
void TanRad(f32& pOutSin, f32& pOutCos, f32 radian);
f32 AtanRad(f32 x);
f32 Atan2Rad(f32 y, f32 x);
f32 AsinRad(f32 x);
f32 AcosRad(f32 x);

/** Wrappers around the C library. */
f32 Sinh(f32 x);
f32 Cosh(f32 x);
f32 Tanh(f32 x);
f32 Asinh(f32 x);
f32 Acosh(f32 x);
f32 Atanh(f32 x);
f32 Exp(f32 x);
f32 Exp2(f32 x);
f32 Expm1(f32 x);
f32 Log(f32 x);
f32 Log10(f32 x);
f32 Log1p(f32 x);
f32 Log2(f32 x);
f32 Ldexp(f32 x, s32 y);
f32 Frexp(f32 x, s32& y);
s32 Ilogb(f32 x);
f32 Logb(f32 x);
f32 Modf(f32 x, f32& y);
f32 Scalbn(f32 x, s32 y);
f32 Pow(f32 x, f32 y);
f32 Sqrt(f32 x);
f32 Cbrt(f32 x);
f32 Hypot(f32 x, f32 y);
f32 FAbs(f32 x);
f32 Erf(f32 x);
f32 Erfc(f32 x);
f32 Tgamma(f32 x);
f32 Lgamma(f32 x);
f32 Ceil(f32 x);
f32 Floor(f32 x);
f32 Trunc(f32 x);
f32 Round(f32 x);
f32 Nearbyint(f32 x);
f32 Rint(f32 x);
f32 Fmod(f32 x, f32 y);
f32 Remainder(f32 x, f32 y);
f32 Remquo(f32 x, f32 y, s32& i);
f32 Copysign(f32 x, f32 y);
/** The quiet NaN of `std::nanf` for the tag `x`. */
f32 Nan(as::string x);
f32 Nextafter(f32 x, f32 y);
f32 Min(f32 v1, f32 v2);
f32 Max(f32 v1, f32 v2);
f32 Dim(f32 v1, f32 v2);
f32 Fma(f32 x, f32 y, f32 z);
f32 J0(f32 x);
f32 J1(f32 x);
f32 Jn(s32 i, f32 x);
f32 Y0(f32 x);
f32 Y1(f32 x);
f32 Yn(s32 i, f32 x);

/** Classification and comparison. */
s32 Fpclassify(f32 x);
bool IsFinite(f32 x);
bool IsInf(f32 x);
bool IsNan(f32 x);

bool IsNormal(f32 x);
bool Signbit(f32 x);
bool IsGreater(f32 x, f32 y);
bool IsGreaterequal(f32 x, f32 y);
bool IsLess(f32 x, f32 y);
bool IsLessequal(f32 x, f32 y);
bool IsLessgreater(f32 x, f32 y);
bool IsUnordered(f32 x, f32 y);

f32 Rcp(f32 x);
f32 Rsqrt(f32 x);
bool AreEqualAbs(f32 x, f32 y, f32 absError);
bool AreEqualRelative(f32 x, f32 y, f32 relativeError);
bool AreEqual(f32 x, f32 y, f32 error);
f32 Clamp(f32 v, f32 min, f32 max);

}  // namespace math
