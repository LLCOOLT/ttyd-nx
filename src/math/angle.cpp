#include "math/angle.h"

#include <cmath>

#include "nn/util/util_MathEst.h"

namespace math {

namespace {

// atan correction: for t = 45 * ratio (ratio in [0, 1]), atan(ratio) in degrees is
// t * sAtanFactor[round(2 * t)].
const f32 sAtanFactor[91] = {
    1.0f,      1.273187f, 1.27303f,  1.272768f, 1.272402f, 1.271932f, 1.271358f, 1.270681f, 1.269902f, 1.269021f,
    1.268038f, 1.266956f, 1.265774f, 1.264494f, 1.263116f, 1.261643f, 1.260075f, 1.258413f, 1.256659f, 1.254815f,
    1.252881f, 1.250859f, 1.248752f, 1.24656f,  1.244285f, 1.241929f, 1.239494f, 1.236981f, 1.234393f, 1.231731f,
    1.228997f, 1.226192f, 1.22332f,  1.220382f, 1.217379f, 1.214315f, 1.211189f, 1.208006f, 1.204766f, 1.201471f,
    1.198124f, 1.194727f, 1.191281f, 1.187787f, 1.18425f,  1.180669f, 1.177047f, 1.173386f, 1.169687f, 1.165952f,
    1.162184f, 1.158384f, 1.154553f, 1.150693f, 1.146806f, 1.142893f, 1.138957f, 1.134998f, 1.131018f, 1.127019f,
    1.123002f, 1.118969f, 1.11492f,  1.110858f, 1.106783f, 1.102697f, 1.098601f, 1.094496f, 1.090384f, 1.086266f,
    1.082142f, 1.078014f, 1.073883f, 1.06975f,  1.065616f, 1.061482f, 1.057348f, 1.053216f, 1.049087f, 1.04496f,
    1.040838f, 1.036721f, 1.03261f,  1.028504f, 1.024406f, 1.020316f, 1.016234f, 1.01216f,  1.008097f, 1.004043f,
    1.0f,
};

// Rounds half away from zero.
inline s32 RoundToInt(f32 value) {
    return value >= 0.0f ? static_cast<s32>(value + 0.5f) : -static_cast<s32>(0.5f - value);
}

// atan(ratio) in degrees, for ratio in [0, 1].
inline f32 AtanDegTable(f32 ratio) {
    f32 angle = ratio * 45.0f;
    return angle * sAtanFactor[RoundToInt(angle + angle)];
}

// `value` wrapped into [min, max).
inline f32 Wrap(f32 value, f32 min, f32 max) {
    f32 range = max - min;
    return min + std::fmod(std::fmod(value - min, range) + range, range);
}

}  // namespace

f32 CalcDir(f32 x, f32 z) {
    f32 absX = std::fabs(x);
    f32 absZ = std::fabs(z);
    if (absX > absZ) {
        f32 angle = AtanDegTable(absZ / absX);
        if (x >= 0.0f) {
            if (z >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (z >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (z == 0.0f) {
        return 0.0f;
    }
    f32 angle = AtanDegTable(absX / absZ);
    if (z >= 0.0f) {
        if (x >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (x >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

f32 AngleABf(f32 ax, f32 az, f32 bx, f32 bz) { return CalcDir(bx - ax, bz - az); }

void RotateDir(f32& x, f32& z, f32 dir) {
    f32 radian = nn::util::DegreeToRadian(dir);
    f32 s = std::sin(radian);
    f32 c = std::cos(radian);
    f32 newX = c * x - s * z;
    f32 newZ = s * x + c * z;
    x = newX;
    z = newZ;
}

f32 CorrectDeg(f32 d) { return Wrap(d, 0.0f, 360.0f); }

f32 CalcDirDir(f32 d, f32 cam_d) { return CorrectDeg(d + cam_d); }

f32 CompareAngle(f32 d1, f32 d2) {
    d1 = CorrectDeg(d1);
    d2 = CorrectDeg(d2);
    if (std::fabs(d2 - d1) >= 180.0f) {
        if (d2 < d1) {
            d2 += 360.0f;
        } else {
            d2 -= 360.0f;
        }
    }
    return d2 - d1;
}

}  // namespace math
