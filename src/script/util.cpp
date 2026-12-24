// The script namespace `util`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"
#include "pouch/pouch.h"
#include "nn/util/util_MathEst.h"
#include "math/random.h"
#include "math/angle.h"
#include "wld/angle.h"
#include <random>
#include <cmath>

/** A random number from 0 to |max| - 1. */
static s32 Randi(s32 max) {
    as::Context::current()->done();
    if (max == 0) {
        return 0;
    }
    std::uniform_int_distribution<s32> dist(0, std::abs(max) - 1);
    return dist(math::g_RandomEngine);
}

/** The sine of `rad`, estimated. */
static f32 Sinf(f32 rad) {
    as::Context::current()->done();
    return nn::util::SinEst(rad);
}

/** The cosine of `rad`, estimated. */
static f32 Cosf(f32 rad) {
    as::Context::current()->done();
    return nn::util::CosEst(rad);
}

/** Degrees to radians. */
static f32 Ang2Rad(f32 deg) {
    as::Context::current()->done();
    return deg * 6.2831855f / 360.0f;
}

/** `deg` brought into [0, 360). */
static f32 ReviseAngle(f32 deg) {
    as::Context::current()->done();
    f32 angle = std::fmod(deg, 360.0f);
    if (std::isnan(angle)) {
        angle = 0.0f;
    }
    if (angle < 0.0f) {
        angle += 360.0f;
        if (angle >= 360.0f) {
            angle = 0.0f;
        }
    }
    return angle;
}

/** How many frames the field moves on in this step. */
static f32 GetFrameCount() {
    as::Context::current()->done();
    return pouch::g_PouchData->fieldTimeStep;
}

/** The direction from (`x1`, `y1`) to (`x2`, `y2`). */
static f32 AngleABf(f32 x1, f32 y1, f32 x2, f32 y2) {
    as::Context::current()->done();
    return wld::AngleABf(x1, y1, x2, y2);
}

/** The value between `s` and `e` at time `t` of `tm`, on curve `type`. */
static f32 IntplGetValue(s32 type, f32 s, f32 e, s32 t, s32 tm) {
    as::Context::current()->done();
    return IntplValue(s, e, type, t, tm, false);
}

/** The value between `s` and `e` at time `t` of `tm`, on curve `type`, with the time looping. */
static f32 IntplGetValueCompatible(s32 type, f32 s, f32 e, s32 t, s32 tm) {
    as::Context::current()->done();
    return IntplValue(s, e, type, t, tm, true);
}

const s32 MOVE_TYPE_LINEAR = 0;
const s32 MOVE_TYPE_ACCEL = 1;
const s32 MOVE_TYPE_DOUBLE_ACCEL = 2;
const s32 MOVE_TYPE_TRIPLE_ACCEL = 3;
const s32 MOVE_TYPE_DECEL = 4;
const s32 MOVE_TYPE_DOUBLE_DECEL = 5;
const s32 MOVE_TYPE_TRIPLE_DECEL = 6;
const s32 MOVE_TYPE_GEMINI = 7;
const s32 MOVE_TYPE_BURURUN = 8;
const s32 MOVE_TYPE_BURURUN_DECEL = 9;
const s32 MOVE_TYPE_BOUND = 10;
const s32 MOVE_TYPE_SIN = 11;
const s32 MOVE_TYPE_SIN_SIN = 12;
const s32 MOVE_TYPE_SIN_ACCEL = 13;
const s32 MOVE_TYPE_SIN_DECEL = 14;
const s32 MOVE_TYPEMAX = 15;

/** The script API of namespace `util`. */
static as::RegisterGlobalProperty s_MOVE_TYPE_LINEAR("util", "const as_s32 MOVE_TYPE_LINEAR", &MOVE_TYPE_LINEAR);
static as::RegisterGlobalProperty s_MOVE_TYPE_ACCEL("util", "const as_s32 MOVE_TYPE_ACCEL", &MOVE_TYPE_ACCEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_DOUBLE_ACCEL("util", "const as_s32 MOVE_TYPE_DOUBLE_ACCEL", &MOVE_TYPE_DOUBLE_ACCEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_TRIPLE_ACCEL("util", "const as_s32 MOVE_TYPE_TRIPLE_ACCEL", &MOVE_TYPE_TRIPLE_ACCEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_DECEL("util", "const as_s32 MOVE_TYPE_DECEL", &MOVE_TYPE_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_DOUBLE_DECEL("util", "const as_s32 MOVE_TYPE_DOUBLE_DECEL", &MOVE_TYPE_DOUBLE_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_TRIPLE_DECEL("util", "const as_s32 MOVE_TYPE_TRIPLE_DECEL", &MOVE_TYPE_TRIPLE_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_GEMINI("util", "const as_s32 MOVE_TYPE_GEMINI", &MOVE_TYPE_GEMINI);
static as::RegisterGlobalProperty s_MOVE_TYPE_BURURUN("util", "const as_s32 MOVE_TYPE_BURURUN", &MOVE_TYPE_BURURUN);
static as::RegisterGlobalProperty s_MOVE_TYPE_BURURUN_DECEL("util", "const as_s32 MOVE_TYPE_BURURUN_DECEL", &MOVE_TYPE_BURURUN_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_BOUND("util", "const as_s32 MOVE_TYPE_BOUND", &MOVE_TYPE_BOUND);
static as::RegisterGlobalProperty s_MOVE_TYPE_SIN("util", "const as_s32 MOVE_TYPE_SIN", &MOVE_TYPE_SIN);
static as::RegisterGlobalProperty s_MOVE_TYPE_SIN_SIN("util", "const as_s32 MOVE_TYPE_SIN_SIN", &MOVE_TYPE_SIN_SIN);
static as::RegisterGlobalProperty s_MOVE_TYPE_SIN_ACCEL("util", "const as_s32 MOVE_TYPE_SIN_ACCEL", &MOVE_TYPE_SIN_ACCEL);
static as::RegisterGlobalProperty s_MOVE_TYPE_SIN_DECEL("util", "const as_s32 MOVE_TYPE_SIN_DECEL", &MOVE_TYPE_SIN_DECEL);
static as::RegisterGlobalProperty s_MOVE_TYPEMAX("util", "const as_s32 MOVE_TYPEMAX", &MOVE_TYPEMAX);
static as::RegisterGlobalFunction s_Randi("util", asFUNCTION(Randi), "as_s32 Randi(as_s32 max)");
static as::RegisterGlobalFunction s_Sinf("util", asFUNCTION(Sinf), "as_f32 Sinf(as_f32 rad)");
static as::RegisterGlobalFunction s_Cosf("util", asFUNCTION(Cosf), "as_f32 Cosf(as_f32 rad)");
static as::RegisterGlobalFunction s_Ang2Rad("util", asFUNCTION(Ang2Rad), "as_f32 Ang2Rad(as_f32 deg)");
static as::RegisterGlobalFunction s_ReviseAngle("util", asFUNCTION(ReviseAngle), "as_f32 ReviseAngle(as_f32 deg)");
static as::RegisterGlobalFunction s_GetFrameCount("util", asFUNCTION(GetFrameCount), "as_f32 GetFrameCount()");
static as::RegisterGlobalFunction s_AngleABf("util", asFUNCTION(AngleABf), "as_f32 AngleABf(as_f32 x1, as_f32 y1, as_f32 x2, as_f32 y2)");
static as::RegisterGlobalFunction s_IntplGetValue("util", asFUNCTION(IntplGetValue), "as_f32 IntplGetValue(as_s32 type, as_f32 s, as_f32 e, as_s32 t, as_s32 tm)");
static as::RegisterGlobalFunction s_IntplGetValueCompatible("util", asFUNCTION(IntplGetValueCompatible), "as_f32 IntplGetValueCompatible(as_s32 type, as_f32 s, as_f32 e, as_s32 t, as_s32 tm)");
