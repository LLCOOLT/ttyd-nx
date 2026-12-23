// The script namespace `btl::unit::mario`: natives for Mario's battle unit.

#include <cmath>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/math.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "wld/angle.h"
#include "wld/btl/angle.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/btl/unit/mario/constants.h"
#include "wld/btl/unit/mario/mario.h"

using namespace wld::btl;
using namespace wld::btl::unit;
using namespace wld::btl::unit::mario;

// A coordinate the script leaves as it is.
static const f32 KEEP_F = -250000000.0f;

// Sets the components of `v` that are not KEEP_F.
static inline void SetKeep(math::Vec3& v, f32 x, f32 y, f32 z) {
    if (x != KEEP_F) {
        v.set_x(x);
    }
    if (y != KEEP_F) {
        v.set_y(y);
    }
    if (z != KEEP_F) {
        v.set_z(z);
    }
}

// Builds the vector from its lanes and stores it whole (Vec3::operator= would clear w again).
static inline void SetVec(math::Vec3& dst, f32 x, f32 y, f32 z) {
    math::Vec3 v;
    v.set_x(x);
    v.set_y(y);
    v.set_z(z);
    dst._v = v._v;
}

// Converts degrees to radians.
static inline f32 DegToRad(f32 deg) {
    return deg * 6.2831855f / 360.0f;
}

// The frames a jump of the unit `id` to (x, y, z) takes: `count` if given and longer, else the
// distance at the unit's move speed, plus 0.15 frames a unit past 60.
// 0x7100764810
static void JumpParam(s32 id, f32 x, f32 y, f32 z, f32& count) {
    BTLUNIT* unit = GetUnit(id);
    if (unit != nullptr) {
        math::Vec3 pos = unit->m_Position;
        f32 pz = pos.get_z();
        f32 dx = x - pos.get_x();
        f32 dz = z - pz;
        f32 distance = std::sqrt(dx * dx + dz * dz);
        f32 old = count;
        f32 frames = old == 0.0f ? distance / unit->m_MoveSpeed : old;
        f32 result = distance > 60.0f ? (distance - 60.0f) * 0.15f + frames : frames;
        if (old == 0.0f || result > old) {
            count = result;
        }
    }
    as::Context::current()->done();
}

// Mario's arched jump to (ex, ey, ez) in `count` frames (0: at his move speed). `mode` is a
// BATTLE_MARIO_JUMP_MODE_*: STEP bounces off the enemy he stands on, HIGH and VERTICAL_HIGH jump
// higher, the vertical modes arch more.
// 0x71007649f0
static void JumpPosition(s32 id, f32 ex, f32 ey, f32 ez, f32 count, s32 mode, s32 se_mode) {
    BTLUNIT* unit = GetUnit(id);
    as::Context* context = as::Context::current();
    // The null unit's done() is written last, so it isn't tail-merged with the others.
    if (unit != nullptr) {
        if (context->isFirstCall()) {
            unit->m_MoveMode = MOVEMODE_MOVE;
            if (mode == BATTLE_MARIO_JUMP_MODE_STEP) {
                unit->m_MoveMode = MOVEMODE_STEP;
            } else {
                SetKeep(unit->m_MoveTargetPosition, ex, ey, ez);
                math::Vec3 pos = unit->m_Position;
                SetKeep(unit->m_MovePosition, pos.get_x(), pos.get_y(), pos.get_z());
                f32 dx = ex - pos.get_x();
                f32 dz = ez - pos.get_z();
                unit->m_MoveAngle = wld::AngleABf(pos.get_x(), pos.get_z(), ex, ez);
                f32 distance = std::sqrt(dx * dx + dz * dz);
                unit->m_MoveDistance = distance;
                if (dx > 0.0f) {
                    unit->m_MoveDirection = 1;
                } else if (dx < 0.0f) {
                    unit->m_MoveDirection = -1;
                }
                unit->m_MoveFrame = count;
                f32 speed;
                f32 moved;
                if (count == 0.0f) {
                    speed = unit->m_MoveSpeed;
                    count = static_cast<f32>(static_cast<s32>(distance / speed));
                    unit->m_MoveFrame = count;
                    moved = speed * count;
                } else {
                    speed = distance / count;
                    unit->m_MoveSpeed = speed;
                    moved = speed * count;
                }
                f32 rest = distance - moved;
                if (count == 0.0f) {
                    as::Context::current()->done();
                    return;
                }
                bool normal = mode < BATTLE_MARIO_JUMP_MODE_VERTICAL;
                math::Vec3 delta = unit->m_MoveTargetPosition - unit->m_MovePosition;
                unit->m_JumpStep =
                    math::Vec3(delta.get_x() / count, delta.get_y() / count, delta.get_z() / count);
                unit->m_JumpSpeed = 0.0f;
                unit->m_JumpY = 0.0f;
                f32 accel = 3.1415927f / count;
                unit->m_JumpAngle = 90.0f;
                unit->m_MoveSpeed = speed + rest / count;
                unit->m_FallAccel = accel;
                unit->m_JumpAngleSpeed = 360.0f / count;
                f32 height = (distance - 20.0f) / 6.0f + 47.0f;
                s32 high = normal ? BATTLE_MARIO_JUMP_MODE_HIGH : BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH;
                f32 highRate = normal ? 1.12f : 1.25f;
                f32 wave = normal ? 0.53f : 0.8f;
                unit->m_JumpHeight = mode == high ? highRate * height : height;
                unit->m_JumpSpeed =
                    accel * (wave * nn::util::SinEst(1.5707964f) + 1.0f) + 0.0f;
            }
        }

        switch (unit->m_MoveMode) {
        case MOVEMODE_MOVE: {
            f32 step = pouch::g_PouchData->fieldTimeStep;
            math::Vec3 last = unit->m_Position;
            f32 x = last.get_x();
            f32 z = last.get_z();
            if (step > 0.0f) {
                do {
                    f32 t = std::fmin(step, 1.0f);
                    math::Vec3 line;
                    line.set_x(unit->m_MovePosition.get_x() + t * unit->m_JumpStep.get_x());
                    line.set_y(unit->m_MovePosition.get_y() + t * unit->m_JumpStep.get_y());
                    line.set_z(unit->m_MovePosition.get_z() + t * unit->m_JumpStep.get_z());
                    unit->m_MovePosition._v = line._v;
                    x = line.get_x();
                    f32 y = line.get_y() + unit->m_JumpHeight * math::SinRad(unit->m_JumpSpeed);
                    z = line.get_z();
                    SetVec(unit->m_Position, x, y, z);
                    if (unit->m_MoveTargetPosition.get_y() > y && unit->m_MoveFrame < 3.0f) {
                        y = unit->m_MoveTargetPosition.get_y();
                        SetVec(unit->m_Position, x, y, z);
                    }
                    unit->m_JumpY = y;
                    // The arch's second wave changes how fast the phase runs. Written out per mode, as in main.
                    f32 rad = DegToRad(unit->m_JumpAngle);
                    f32 wave = mode < BATTLE_MARIO_JUMP_MODE_VERTICAL ? 0.53f * math::SinRad(rad) + 1.0f
                                                                      : 0.8f * math::SinRad(rad) + 1.0f;
                    unit->m_JumpSpeed += t * (unit->m_FallAccel * wave);
                    unit->m_JumpAngle += t * unit->m_JumpAngleSpeed;
                    unit->m_JumpAngle = ReviseAngle(unit->m_JumpAngle);
                    unit->m_MoveFrame -= t;
                    if (unit->m_MoveFrame <= 0.0f) {
                        break;
                    }
                    step -= t;
                } while (step > 0.0f);
            }
            if (unit->m_MoveFrame > 0.0f) {
                break;
            }
            SetVec(unit->m_Position, x, unit->m_MoveTargetPosition.get_y(), z);
            unit->m_JumpSpeed = -(unit->m_JumpY - unit->m_JumpY);
            unit->m_FallAccel = 1.8f;
            as::Context::current()->end(as::NATIVE_SUSPEND);
            return;
        }
        case MOVEMODE_STEP:
            // Only Mario himself, able to act and not guarding in a shell, bounces.
            if (unit->m_Belong == BTL_BELONG_PLAYER && unit->m_Kind != "UNITKIND_MARIO_KOURA" && unit->canAct() &&
                unit->m_Hp > 0 && !(unit->m_Attribute & UNITATTR_KouraGuardEnable)) {
                // BUG: the bounce's height is taken from itself, so it is always 0.
                f32 top = unit->m_JumpY;
                unit->m_FallAccel = 1.8f;
                unit->m_MoveFrame = 1.0f;
                unit->m_JumpAngle = 90.0f;
                unit->m_JumpAngleSpeed = 360.0f;
                unit->m_JumpSpeed = -(top - top);
                f32 height = std::fabs(top - top) / 16.5f;
                unit->m_MovePosition = unit->m_Position;
                unit->m_MoveMode = MOVEMODE_BOUNCE;
                unit->m_JumpHeight = height;
                break;
            }
            as::Context::current()->done();
            return;
        case MOVEMODE_BOUNCE: {
            // Bounces up off the enemy over one frame.
            f32 step = pouch::g_PouchData->fieldTimeStep;
            if (step > 0.0f) {
                do {
                    f32 rad = DegToRad(unit->m_JumpAngle);
                    f32 t = std::fmin(step, 1.0f);
                    unit->m_MovePosition.set_x(unit->m_MovePosition.get_x() +
                                               unit->m_JumpHeight * nn::util::SinEst(rad) / 33.0f);
                    unit->m_MovePosition.set_y(unit->m_MovePosition.get_y() -
                                               unit->m_JumpHeight * nn::util::SinEst(rad));
                    unit->m_JumpAngle += t * unit->m_JumpAngleSpeed;
                    unit->m_JumpAngle = ReviseAngle(unit->m_JumpAngle);
                    unit->m_Position = unit->m_MovePosition;
                    unit->m_MoveFrame -= t;
                    if (unit->m_MoveFrame <= 0.0f) {
                        break;
                    }
                    step -= t;
                } while (step > 0.0f);
            }
            if (!(unit->m_MoveFrame > 0.0f)) {
                as::Context::current()->end(as::NATIVE_SUSPEND);
                return;
            }
            break;
        }
        default:
            break;
        }
        as::Context::running()->wait();
        return;
    }
    context->done();
}

// Mario tattles the unit `targetId`; the part is handed on, but the step does not read it.
// 0x71007657d0
static void _dictionary(s32 targetId, s32 targetPartsId) {
    as::Context* context = as::Context::running();
    u32 self = context->m_BattleUnitId;
    MarioDictionary(self, BattleTransID(context, targetId), targetPartsId);
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("btl::unit::mario");
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_NORMAL("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_NORMAL", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_NORMAL);
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_STEP("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_STEP", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_STEP);
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_HIGH("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_HIGH", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_HIGH);
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_VERTICAL("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_VERTICAL", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_VERTICAL);
static as::RegisterGlobalProperty s_BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH("btl::unit::mario", "const as_s32 BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH", &wld::btl::unit::mario::BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH);
static as::RegisterGlobalFunction s_JumpParam("btl::unit::mario", asFUNCTION(JumpParam), "void JumpParam(as_s32 id, as_f32 x, as_f32 y, as_f32 z, as_f32& count)");
static as::RegisterGlobalFunction s_JumpPosition("btl::unit::mario", asFUNCTION(JumpPosition), "void JumpPosition(int id, float ex, float ey, float ez, float count, int mode, int se_mode=0)");
static as::RegisterGlobalFunction s__dictionary("btl::unit::mario", asFUNCTION(_dictionary), "void _dictionary(as_s32 targetId, as_s32 targetPartsId)");
