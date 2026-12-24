#include "math/angle.h"

#include <cmath>
#include <new>

#include "as/register.h"
#include "math/hit_capsule_shape.h"

#include "nn/util/util_MathEst.h"

namespace math {

namespace {

/**
 * atan correction: for t = 45 * ratio (ratio in [0, 1]), atan(ratio) in degrees is
 * t * sAtanFactor[round(2 * t)].
 */
const f32 sAtanFactor[91] = {
    1.0f,
    1.273187f,
    1.27303f,
    1.272768f,
    1.272402f,
    1.271932f,
    1.271358f,
    1.270681f,
    1.269902f,
    1.269021f,
    1.268038f,
    1.266956f,
    1.265774f,
    1.264494f,
    1.263116f,
    1.261643f,
    1.260075f,
    1.258413f,
    1.256659f,
    1.254815f,
    1.252881f,
    1.250859f,
    1.248752f,
    1.24656f,
    1.244285f,
    1.241929f,
    1.239494f,
    1.236981f,
    1.234393f,
    1.231731f,
    1.228997f,
    1.226192f,
    1.22332f,
    1.220382f,
    1.217379f,
    1.214315f,
    1.211189f,
    1.208006f,
    1.204766f,
    1.201471f,
    1.198124f,
    1.194727f,
    1.191281f,
    1.187787f,
    1.18425f,
    1.180669f,
    1.177047f,
    1.173386f,
    1.169687f,
    1.165952f,
    1.162184f,
    1.158384f,
    1.154553f,
    1.150693f,
    1.146806f,
    1.142893f,
    1.138957f,
    1.134998f,
    1.131018f,
    1.127019f,
    1.123002f,
    1.118969f,
    1.11492f,
    1.110858f,
    1.106783f,
    1.102697f,
    1.098601f,
    1.094496f,
    1.090384f,
    1.086266f,
    1.082142f,
    1.078014f,
    1.073883f,
    1.06975f,
    1.065616f,
    1.061482f,
    1.057348f,
    1.053216f,
    1.049087f,
    1.04496f,
    1.040838f,
    1.036721f,
    1.03261f,
    1.028504f,
    1.024406f,
    1.020316f,
    1.016234f,
    1.01216f,
    1.008097f,
    1.004043f,
    1.0f,
};

/** Rounds half away from zero. */
inline s32 RoundToInt(f32 value) {
    return value >= 0.0f ? static_cast<s32>(value + 0.5f) : -static_cast<s32>(0.5f - value);
}

/** atan(ratio) in degrees, for ratio in [0, 1]. */
inline f32 AtanDegTable(f32 ratio) {
    f32 angle = ratio * 45.0f;
    return angle * sAtanFactor[RoundToInt(angle + angle)];
}

/** `value` wrapped into [min, max). */
inline f32 Wrap(f32 value, f32 min, f32 max) {
    f32 range = max - min;
    return min + std::fmod(std::fmod(value - min, range) + range, range);
}

}  // namespace

/** Direction of the vector (x, z), in [0, 360). */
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

/** Direction from (ax, az) to (bx, bz), in [0, 360). */
// FAKE: noinline: the original has it as a function of its own, called from everywhere.
__attribute__((noinline)) f32 AngleABf(f32 ax, f32 az, f32 bx, f32 bz) {
    return CalcDir(bx - ax, bz - az);
}

/** Rotates (x, z) by `dir` degrees. */
void RotateDir(f32& x, f32& z, f32 dir) {
    f32 radian = nn::util::DegreeToRadian(dir);
    f32 s = std::sin(radian);
    f32 c = std::cos(radian);
    f32 newX = c * x - s * z;
    f32 newZ = s * x + c * z;
    x = newX;
    z = newZ;
}

/** Rotates `pos` about the Y axis by `dir` degrees. */
void RotateDir(Vec3& pos, f32 dir) {
    f32 radian = nn::util::DegreeToRadian(dir);
    f32 s = std::sin(radian);
    f32 c = std::cos(radian);
    f32 newX = c * pos.get_x() - s * pos.get_z();
    f32 newZ = s * pos.get_x() + c * pos.get_z();
    pos.set_x(newX);
    pos.set_z(newZ);
}

/** `d` wrapped into [0, 360). */
f32 CorrectDeg(f32 d) {
    return Wrap(d, 0.0f, 360.0f);
}

/** `d` relative to the camera direction `cam_d`, wrapped into [0, 360). */
f32 CalcDirDir(f32 d, f32 cam_d) {
    return CorrectDeg(d + cam_d);
}

/** Signed difference `d2 - d1` taking the short way round, in (-180, 180]. */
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

using math::HitCapsuleShape;
using math::Vec3;

/** Natives of the vector versions, whose bodies live in another file. */
static f32 AngleABf(const Vec3& va, const Vec3& vb) {
    return math::AngleABf(va, vb);
}
/** math::MoveDir for the script. */
static void MoveDir(f32& x, f32& z, f32 spd, f32 dir) {
    math::MoveDir(x, z, spd, dir);
}
/** math::MoveDir for the script. */
static void MoveDir(Vec3& pos, f32 spd, f32 dir) {
    math::MoveDir(pos, spd, dir);
}

/**
 * Natives of the script constructors and destructor of math::HitCapsuleShape
 * (asCALL_CDECL_OBJLAST: the object comes last).
 */
static void ConstructHitCapsuleShape(HitCapsuleShape* self) {
    new (self) HitCapsuleShape();
}
/** The script constructor of a sphere. */
static void ConstructHitCapsuleShapeSphere(Vec3 pos, f32 r, HitCapsuleShape* self) {
    new (self) HitCapsuleShape(pos, r);
}
/** The script constructor of a capsule from `pos1` to `pos2`. */
static void ConstructHitCapsuleShapeCapsule(Vec3 pos1, Vec3 pos2, f32 r, HitCapsuleShape* self) {
    new (self) HitCapsuleShape(pos1, pos2, r);
}
/** The script destructor. */
static void DestructHitCapsuleShape(HitCapsuleShape* self) {
    self->~HitCapsuleShape();
}

/**
 * The script API of the angle functions, math::HitCapsuleShape and the constants of namespace
 * `math`.
 */
static as::RegisterGlobalFunction s_CalcDir("math", asFUNCTIONPR(math::CalcDir, (f32, f32), f32), "as_f32 CalcDir(as_f32 x, as_f32 z)");
static as::RegisterGlobalFunction s_AngleABf("math", asFUNCTIONPR(math::AngleABf, (f32, f32, f32, f32), f32), "as_f32 AngleABf(as_f32 ax, as_f32 az, as_f32 bx, as_f32 bz)");
static as::RegisterGlobalFunction s_AngleABf2("math", asFUNCTIONPR(AngleABf, (const Vec3&, const Vec3&), f32), "as_f32 AngleABf(const Vec3& va, const Vec3& vb)");
static as::RegisterGlobalFunction s_MoveDir("math", asFUNCTIONPR(MoveDir, (f32&, f32&, f32, f32), void), "void MoveDir(as_f32 &x, as_f32 &z, as_f32 spd, as_f32 dir)");
static as::RegisterGlobalFunction s_MoveDir2("math", asFUNCTIONPR(MoveDir, (Vec3&, f32, f32), void), "void MoveDir(math::Vec3& pos, as_f32 spd, as_f32 dir)");
static as::RegisterGlobalFunction s_RotateDir("math", asFUNCTIONPR(math::RotateDir, (f32&, f32&, f32), void), "void RotateDir(as_f32 &x, as_f32 &z, as_f32 dir)");
static as::RegisterGlobalFunction s_RotateDir2("math", asFUNCTIONPR(math::RotateDir, (Vec3&, f32), void), "void RotateDir(math::Vec3& pos, as_f32 dir)");
static as::RegisterGlobalFunction s_CorrectDeg("math", asFUNCTIONPR(math::CorrectDeg, (f32), f32), "as_f32 CorrectDeg(as_f32 d)");
static as::RegisterGlobalFunction s_CalcDirDir("math", asFUNCTIONPR(math::CalcDirDir, (f32, f32), f32), "as_f32 CalcDirDir(as_f32 d, as_f32 cam_d)");
static as::RegisterGlobalFunction s_CompareAngle("math", asFUNCTIONPR(math::CompareAngle, (f32, f32), f32), "as_f32 CompareAngle(as_f32 d1, as_f32 d2)");
static as::RegisterObjectType s_TypeHitCapsuleShape("math", "HitCapsuleShape", sizeof(HitCapsuleShape), asOBJ_VALUE | asOBJ_APP_CLASS_CDAK);
static as::RegisterObjectBehaviour s_HitCapsuleShapeConstruct("math", "HitCapsuleShape", asFUNCTION(ConstructHitCapsuleShape), "void f()", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_HitCapsuleShapeConstruct2("math", "HitCapsuleShape", asFUNCTION(ConstructHitCapsuleShapeSphere), "void f(math::Vec3 _pos, float _r)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_HitCapsuleShapeConstruct3("math", "HitCapsuleShape", asFUNCTION(ConstructHitCapsuleShapeCapsule), "void f(math::Vec3 pos1, math::Vec3 pos2, float _r)", asBEHAVE_CONSTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectBehaviour s_HitCapsuleShapeDestruct("math", "HitCapsuleShape", asFUNCTION(DestructHitCapsuleShape), "void f()", asBEHAVE_DESTRUCT, asCALL_CDECL_OBJLAST);
static as::RegisterObjectMethod s_HitCapsuleShape_SetParam("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, SetParam, (Vec3, f32), void), "void SetParam(math::Vec3 _pos, float _r)", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_SetParam2("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, SetParam, (Vec3, Vec3, f32), void), "void SetParam(math::Vec3 pos1, math::Vec3 pos2, float _r)", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_Hit("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, Hit, (HitCapsuleShape&), bool), "bool Hit(HitCapsuleShape &b)", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_Length("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, Length, (HitCapsuleShape&), f32), "float Length(HitCapsuleShape &b)", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_Line_Pos_Length("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, Line_Pos_Length, (Vec3), Vec3), "math::Vec3 Line_Pos_Length(math::Vec3 b_pos)", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetPos("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetPos, () const, Vec3), "math::Vec3 GetPos() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetEndPos("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetEndPos, () const, Vec3), "math::Vec3 GetEndPos() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetVec("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetVec, () const, Vec3), "math::Vec3 GetVec() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetLenSquared("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetLenSquared, () const, f32), "float GetLenSquared() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetR("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetR, () const, f32), "float GetR() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetLen("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetLen, (), f32), "float GetLen()", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetUnitVec("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetUnitVec, (), Vec3), "math::Vec3 GetUnitVec()", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetAnsPos("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetAnsPos, () const, Vec3), "math::Vec3 GetAnsPos() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetAnsVec("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetAnsVec, () const, Vec3), "math::Vec3 GetAnsVec() const", asCALL_THISCALL);
static as::RegisterObjectMethod s_HitCapsuleShape_GetAnsLen("math", "HitCapsuleShape", asMETHODPR(HitCapsuleShape, GetAnsLen, () const, f32), "float GetAnsLen() const", asCALL_THISCALL);
static as::RegisterGlobalProperty s_PI("math", "float PI", &math::PI);
static as::RegisterGlobalProperty s_M_DEG2RAD("math", "float M_DEG2RAD", &math::M_DEG2RAD);
static as::RegisterGlobalProperty s_M_RAD2DEG("math", "float M_RAD2DEG", &math::M_RAD2DEG);
static as::RegisterGlobalProperty s_INF("math", "float INF", &math::INF);
static as::RegisterGlobalProperty s_NaN("math", "float NaN", &math::NaN);
static as::RegisterGlobalProperty s_M_FRAME_TO_MSEC("math", "float M_FRAME_TO_MSEC", &math::M_FRAME_TO_MSEC);
static as::RegisterGlobalProperty s_M_MSEC_TO_FRAME("math", "float M_MSEC_TO_FRAME", &math::M_MSEC_TO_FRAME);
