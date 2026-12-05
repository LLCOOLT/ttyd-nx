// The script namespace `btl::unit::mario`: natives for Mario's battle unit.

#include <cmath>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "wld/angle.h"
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

static inline f32 DegToRad(f32 deg) {
    return deg * 6.2831855f / 360.0f;
}

// The angle `deg` wrapped into [0, 360).
static inline f32 WrapAngle(f32 deg) {
    deg = std::fmod(deg, 360.0f);
    if (std::isnan(deg)) {
        deg = 0.0f;
    }
    if (deg < 0.0f) {
        deg += 360.0f;
        if (deg >= 360.0f) {
            deg = 0.0f;
        }
    }
    return deg;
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
    if (unit == nullptr) {
        context->done();
        return;
    }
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
            if (count == 0.0f) {
                speed = unit->m_MoveSpeed;
                count = static_cast<f32>(static_cast<s32>(distance / speed));
                unit->m_MoveFrame = count;
            } else {
                speed = distance / count;
                unit->m_MoveSpeed = speed;
            }
            if (count == 0.0f) {
                as::Context::current()->done();
                return;
            }
            bool normal = mode < 3;
            unit->m_JumpSpeed = 0.0f;
            unit->m_JumpY = 0.0f;
            math::Vec3 delta = unit->m_MoveTargetPosition - unit->m_MovePosition;
            unit->m_JumpStep =
                math::Vec3(delta.get_x() / count, delta.get_y() / count, delta.get_z() / count);
            unit->m_JumpAngle = 90.0f;
            unit->m_MoveSpeed = speed + (distance - speed * count) / count;
            s32 high = normal ? BATTLE_MARIO_JUMP_MODE_HIGH : BATTLE_MARIO_JUMP_MODE_VERTICAL_HIGH;
            unit->m_FallAccel = 3.1415927f / count;
            unit->m_JumpAngleSpeed = 360.0f / count;
            f32 height = (distance - 20.0f) / 6.0f + 47.0f;
            f32 highRate = normal ? 1.12f : 1.25f;
            f32 wave = normal ? 0.53f : 0.8f;
            unit->m_JumpHeight = mode == high ? highRate * height : height;
            unit->m_JumpSpeed =
                (3.1415927f / count) * (wave * nn::util::SinEst(1.5707964f) + 1.0f) + 0.0f;
        }
    }

    switch (unit->m_MoveMode) {
    case MOVEMODE_BOUNCE: {
        // Bounces up off the enemy over one frame.
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 frame;
        if (step > 0.0f) {
            f32 angle = unit->m_JumpAngle;
            do {
                f32 rad = DegToRad(angle);
                f32 t = step;
                if (t > 1.0f) {
                    t = 1.0f;
                }
                math::Vec3 pos = unit->m_MovePosition;
                unit->m_MovePosition = math::Vec3(pos.get_x() + unit->m_JumpHeight * nn::util::SinEst(rad) / 33.0f,
                                                  pos.get_y() - unit->m_JumpHeight * nn::util::SinEst(rad), pos.get_z());
                angle = WrapAngle(angle + t * unit->m_JumpAngleSpeed);
                unit->m_JumpAngle = angle;
                step -= t;
                unit->m_Position = unit->m_MovePosition;
                frame = unit->m_MoveFrame - t;
                unit->m_MoveFrame = frame;
            } while (frame > 0.0f && step > 0.0f);
        } else {
            frame = unit->m_MoveFrame;
        }
        if (frame > 0.0f) {
            as::Context::current()->wait();
            return;
        }
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    case MOVEMODE_STEP:
        // Only Mario himself, able to act and not guarding in a shell, bounces.
        if (unit->m_Belong == BTL_BELONG_PLAYER && unit->m_Kind != "UNITKIND_MARIO_KOURA" && unit->canAct() &&
            unit->m_Hp > 0 && !(unit->m_Attribute & UNITATTR_KouraGuardEnable)) {
            // FIXME: the jump's height is taken from itself (zero), as in main.
            f32 top = unit->m_JumpY;
            unit->m_FallAccel = 1.8f;
            unit->m_MoveFrame = 1.0f;
            unit->m_JumpAngle = 90.0f;
            unit->m_JumpAngleSpeed = 360.0f;
            unit->m_JumpSpeed = -(top - top);
            unit->m_MovePosition = unit->m_Position;
            unit->m_MoveMode = MOVEMODE_BOUNCE;
            unit->m_JumpHeight = std::fabs(top - top) / 16.5f;
            as::Context::current()->wait();
            return;
        }
        as::Context::current()->done();
        return;
    case MOVEMODE_MOVE: {
        f32 step = pouch::g_PouchData->fieldTimeStep;
        f32 frame;
        math::Vec3 pos = unit->m_Position;
        if (step > 0.0f) {
            f32 wave = mode > BATTLE_MARIO_JUMP_MODE_HIGH ? 0.8f : 0.53f;
            do {
                f32 t = step;
                if (t > 1.0f) {
                    t = 1.0f;
                }
                math::Vec3 line(unit->m_MovePosition.get_x() + t * unit->m_JumpStep.get_x(),
                                unit->m_MovePosition.get_y() + t * unit->m_JumpStep.get_y(),
                                unit->m_MovePosition.get_z() + t * unit->m_JumpStep.get_z());
                unit->m_MovePosition = line;
                f32 phase = unit->m_JumpSpeed;
                f32 y = line.get_y() + unit->m_JumpHeight * nn::util::SinEst(phase);
                unit->m_Position = math::Vec3(line.get_x(), y, line.get_z());
                f32 landY = unit->m_MoveTargetPosition.get_y();
                if (y < landY && unit->m_MoveFrame < 3.0f) {
                    unit->m_Position = math::Vec3(line.get_x(), landY, line.get_z());
                    y = landY;
                }
                unit->m_JumpY = y;
                pos = unit->m_Position;
                // The arch's second wave changes how fast the phase runs.
                unit->m_JumpSpeed =
                    phase + t * unit->m_FallAccel *
                                (wave * nn::util::SinEst(DegToRad(unit->m_JumpAngle)) + 1.0f);
                unit->m_JumpAngle = WrapAngle(unit->m_JumpAngle + t * unit->m_JumpAngleSpeed);
                step -= t;
                frame = unit->m_MoveFrame - t;
                unit->m_MoveFrame = frame;
            } while (frame > 0.0f && step > 0.0f);
        } else {
            frame = unit->m_MoveFrame;
        }
        if (frame > 0.0f) {
            as::Context::current()->wait();
            return;
        }
        unit->m_FallAccel = 1.8f;
        unit->m_JumpSpeed = -(unit->m_JumpY - unit->m_JumpY);
        unit->m_Position = math::Vec3(pos.get_x(), unit->m_MoveTargetPosition.get_y(), pos.get_z());
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    default:
        as::Context::current()->wait();
        return;
    }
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
