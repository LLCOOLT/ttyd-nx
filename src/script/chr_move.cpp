// The script namespace `chr`: moving characters (speeds, positions, jumps, rotations).

#include <cmath>
#include <new>
#include <vector>

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/memory.h"
#include "as/register.h"
#include "fake.h"
#include "math/angle.h"
#include "math/bezier.h"
#include "math/interp.h"
#include "math/math.h"
#include "math/rounded_nonuniform_spline.h"
#include "math/vector.h"
#include "mem/manager.h"
#include "nn/util/util_MathEst.h"
#include "script/game.h"
#include "sys/time/manager.h"
#include "wld/angle.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

// FAKE: a new vector of this type is not cleared: the original's Vector3f probably has a constructor that sets
// nothing, ours has none.
template <>
template <>
inline void std::allocator<nn::util::Vector3f>::construct<nn::util::Vector3f>(nn::util::Vector3f*) {}

using wld::chr::Chr;
using wld::chr::ChrHandle;

// Kept (possibly original): hidden visibility: the game reaches these directly, as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

// Milliseconds per frame at 60 frames a second.
static const f32 FRAME_TO_MSEC = 1000.0f / 60.0f;

static void FlattenPath(ChrHandle handle, math::RoundedNonuniformSpline& path);

/** The axes a MovePos core moves (the natives MovePos*, MovePosX, MovePosY and MovePosZ). */
enum MovePosMode {
    MOVE_POS_XYZ = 0,
    MOVE_POS_XZ = 1,  // a path is flattened to the character's height first
    MOVE_POS_X = 2,
    MOVE_POS_Y = 3,
    MOVE_POS_Z = 4,
};

// The movement cores behind the MovePos natives keep, between calls: the milliseconds run
// (m_NativeWork, an int), the duration (m_NativeWork2, an int), the start (works 0 to 2), the
// target (works 3 to 5, relative to `target` when it names a character) and the interpolation
// (work 6: a math::MOVE_TYPE_* or the curve; work 7: the power).

/** On the first call: the target, from x, y and z or the end of `rnsPos`. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline void SetMovePosTarget(s32 mode, const ChrHandle& handle, math::RoundedNonuniformSpline* rnsPos, f32 x,
                                                                   f32 y, f32 z) {
    if (rnsPos != nullptr) {
        if (mode == MOVE_POS_XZ) {
            FlattenPath(handle, *rnsPos);
        }
        math::Vec3 end = rnsPos->getPosition(1.0f);
        as::Context::current()->m_NativeWorks[3].setFloat(end.get_x());
        as::Context::current()->m_NativeWorks[4].setFloat(end.get_y());
        as::Context::current()->m_NativeWorks[5].setFloat(end.get_z());
    } else {
        as::Context::current()->m_NativeWorks[3].setFloat(x);
        as::Context::current()->m_NativeWorks[4].setFloat(y);
        as::Context::current()->m_NativeWorks[5].setFloat(z);
    }
}

/** On the first call: the duration and the start; false for a move of no time, which is done at once. */
// FAKE: always_inline: without it a copy of as::Variable::setInt stays in this file, and the variable
// registrations below reach it another way.
__attribute__((always_inline)) static inline bool SetMovePosStart(Chr* chr, s32 duration) {
    if (duration == 0) {
        return false;
    }
    as::Context::current()->m_NativeWork2.setInt(duration);
    math::Vec3 start = chr->m_Position;
    as::Context::current()->m_NativeWorks[0].setFloat(start.get_x());
    as::Context::current()->m_NativeWorks[1].setFloat(start.get_y());
    as::Context::current()->m_NativeWorks[2].setFloat(start.get_z());
    return true;
}

/** The target kept, relative to `target` when it names a character. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline math::Vec3 GetMovePosTarget(ChrHandle& target) {
    math::Vec3 pos(as::Context::current()->m_NativeWorks[3].getFloat(),
                   as::Context::current()->m_NativeWorks[4].getFloat(),
                   as::Context::current()->m_NativeWorks[5].getFloat());
    if (Chr* chr = target.get()) {
        pos += chr->m_Position;
    }
    return pos;
}

/** Where the running move began. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline math::Vec3 GetMovePosStart() {
    return math::Vec3(as::Context::current()->m_NativeWorks[0].getFloat(),
                      as::Context::current()->m_NativeWorks[1].getFloat(),
                      as::Context::current()->m_NativeWorks[2].getFloat());
}

/**
 * Puts the character `rate` of the way from `start` to `target` (or along `rnsPos`) on the axes of `mode`,
 * then waits for the next frame.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline void ApplyMovePos(s32 mode, Chr* chr, math::RoundedNonuniformSpline* rnsPos, const math::Vec3& start,
                                                               const math::Vec3& target, f32 rate) {
    switch (mode) {
    case MOVE_POS_XYZ:
        if (rnsPos == nullptr) {
            chr->m_Position = start * (1.0f - rate) + target * rate;
        } else {
            chr->m_Position = rnsPos->getPosition(rate);
        }
        break;
    case MOVE_POS_XZ:
        if (rnsPos == nullptr) {
            f32 rest = 1.0f - rate;
            chr->m_Position.set_x(start.get_x() * rest + target.get_x() * rate);
            chr->m_Position.set_z(start.get_z() * rest + target.get_z() * rate);
        } else {
            math::Vec3 pos = rnsPos->getPosition(rate);
            f32 y = chr->m_Position.get_y();
            chr->m_Position = pos;
            chr->m_Position.set_y(y);
        }
        break;
    case MOVE_POS_X:
        chr->m_Position.set_x(start.get_x() * (1.0f - rate) + target.get_x() * rate);
        break;
    case MOVE_POS_Y:
        chr->m_Position.set_y(start.get_y() * (1.0f - rate) + target.get_y() * rate);
        break;
    default:
        chr->m_Position.set_z(start.get_z() * (1.0f - rate) + target.get_z() * rate);
        break;
    }
    chr->updateAttached();
    as::Context::current()->wait();
}

/** Puts the character on the target on the axes of `mode`; the move is done. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline void FinishMovePos(s32 mode, Chr* chr, const math::Vec3& target) {
    switch (mode) {
    case MOVE_POS_XYZ:
        chr->m_Position = target;
        break;
    case MOVE_POS_XZ:
        chr->m_Position.set_z(target.get_z());
        chr->m_Position.set_x(target.get_x());
        break;
    case MOVE_POS_X:
        chr->m_Position.set_x(target.get_x());
        break;
    case MOVE_POS_Y:
        chr->m_Position.set_y(target.get_y());
        break;
    default:
        chr->m_Position.set_z(target.get_z());
        break;
    }
    chr->updateAttached();
    as::Context::current()->done();
}

/** The milliseconds the move has run, kept for the next call; the first call starts at 0. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline f32 LinearRate(f32 start, f32 end, s32 totalInt, f32 time, f32 total) {
    if (totalInt == 0) {
        return end;
    }
    if (total <= time) {
        return end;
    }
    return start + (end - start) * (time / total);
}

namespace sys {
namespace time {
HIDDEN f32 GetFieldDeltaMsec();
}  // namespace time
}  // namespace sys

/** The time the running move has taken, with this frame. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) static inline s32 StepMovePosTime() {
    // FAKE: the frame time is read through a function of sys/time/manager.cpp that is inlined only at the
    // link.
    f32 dt = sys::time::GetFieldDeltaMsec();
    return static_cast<s32>(dt) + as::Context::current()->m_NativeWork.getInt();
}

/**
 * The move by a math::MOVE_TYPE_* interpolation `type`, blended with the linear one when `pow` is under 1
 * (only the linear one when it is not positive).
 */
HIDDEN void MovePosByType(s32 mode, ChrHandle handle, math::RoundedNonuniformSpline* rnsPos, f32 x, f32 y, f32 z,
                          f32 msec, s32 type, ChrHandle target, f32 pow) {
    Chr* chr = handle.get();
    s32 elapsed;
    bool done;
    if (as::Context::running()->isFirstCall()) {
        s32 duration = static_cast<s32>(msec);
        SetMovePosTarget(mode, handle, rnsPos, x, y, z);
        done = !SetMovePosStart(chr, duration);
        if (!done) {
            as::Context::current()->m_NativeWorks[6].setInt(type);
            as::Context::current()->m_NativeWorks[7].setFloat(pow);
            elapsed = 0;
        }
    } else {
        elapsed = StepMovePosTime();
        done = false;
    }
    math::Vec3 targetPos = GetMovePosTarget(target);
    if (!done) {
        as::Context::current()->m_NativeWork.setInt(elapsed);
        s32 duration = as::Context::current()->m_NativeWork2.getInt();
        if (elapsed < duration) {
            math::Vec3 start = GetMovePosStart();
            s32 interpType = as::Context::current()->m_NativeWorks[6].getInt();
            f32 power = as::Context::current()->m_NativeWorks[7].getFloat();
            f32 time = static_cast<f32>(elapsed);
            f32 total = static_cast<f32>(duration);
            f32 rate;
            if (power <= 0.0f) {
                rate = LinearRate(0.0f, 1.0f, duration, time, total);
            } else {
                rate = ::intplGetValue(interpType, 0.0f, 1.0f, time, total);
                if (power >= 1.0f) {
                } else {
                    rate *= power;
                    rate += LinearRate(0.0f, 1.0f, duration, time, total) * (1.0f - power);
                }
            }
            ApplyMovePos(mode, chr, rnsPos, start, targetPos, rate);
            return;
        }
    }
    FinishMovePos(mode, chr, targetPos);
}

/**
 * The move along the curve `rns`: the rate is how far its point at the time has come from its start, over
 * the distance from its start to its end.
 */
HIDDEN void MovePosBySpline(s32 mode, ChrHandle handle, math::RoundedNonuniformSpline* rnsPos, f32 x, f32 y, f32 z,
                            f32 msec, math::RoundedNonuniformSpline& rns, ChrHandle target) {
    Chr* chr = handle.get();
    s32 elapsed;
    bool done;
    if (as::Context::running()->isFirstCall()) {
        s32 duration = static_cast<s32>(msec);
        SetMovePosTarget(mode, handle, rnsPos, x, y, z);
        done = !SetMovePosStart(chr, duration);
        if (!done) {
            as::Context::current()->m_NativeWorks[6].refPointer() = &rns;
            elapsed = 0;
        }
    } else {
        elapsed = StepMovePosTime();
        done = false;
    }
    math::Vec3 targetPos = GetMovePosTarget(target);
    if (!done) {
        as::Context::current()->m_NativeWork.setInt(elapsed);
        s32 duration = as::Context::current()->m_NativeWork2.getInt();
        if (elapsed < duration) {
            math::Vec3 start = GetMovePosStart();
            f32 time = static_cast<f32>(elapsed);
            f32 total = static_cast<f32>(duration);
            math::RoundedNonuniformSpline* curve =
                static_cast<math::RoundedNonuniformSpline*>(as::Context::current()->m_NativeWorks[6].getPointer());
            math::Vec3 first = curve->getPosition(0.0f);
            math::Vec3 last = curve->getPosition(1.0f);
            f32 length = (last - first).Length();
            f32 rate = time / total;
            if (length != 0.0f) {
                math::Vec3 now = curve->getPosition(rate);
                rate = ((now - first) / length).Length();
            }
            ApplyMovePos(mode, chr, rnsPos, start, targetPos, rate);
            return;
        }
    }
    FinishMovePos(mode, chr, targetPos);
}

/** The move by the easing curves `bezierArray`, played one after another. */
HIDDEN void MovePosByEasingList(s32 mode, ChrHandle handle, math::RoundedNonuniformSpline* rnsPos, f32 x, f32 y,
                                f32 z, f32 msec, CScriptArray& bezierArray, ChrHandle target) {
    Chr* chr = handle.get();
    s32 elapsed;
    bool done;
    if (as::Context::running()->isFirstCall()) {
        s32 duration = static_cast<s32>(msec);
        SetMovePosTarget(mode, handle, rnsPos, x, y, z);
        done = !SetMovePosStart(chr, duration);
        if (!done) {
            as::Context::current()->m_NativeWorks[6].refPointer() = &bezierArray;
            elapsed = 0;
        }
    } else {
        elapsed = StepMovePosTime();
        done = false;
    }
    math::Vec3 targetPos = GetMovePosTarget(target);
    if (!done) {
        as::Context::current()->m_NativeWork.setInt(elapsed);
        s32 duration = as::Context::current()->m_NativeWork2.getInt();
        if (elapsed < duration) {
            math::Vec3 start = GetMovePosStart();
            f32 time = static_cast<f32>(elapsed);
            f32 total = static_cast<f32>(duration);
            const CScriptArray& list =
                *static_cast<CScriptArray*>(as::Context::current()->m_NativeWorks[6].getPointer());
            f32 rate = math::bezier::Curve(time, total, list);
            ApplyMovePos(mode, chr, rnsPos, start, targetPos, rate);
            return;
        }
    }
    FinishMovePos(mode, chr, targetPos);
}

/** The move by the easing curve `bezier`. */
HIDDEN void MovePosByEasing(s32 mode, ChrHandle handle, math::RoundedNonuniformSpline* rnsPos, f32 x, f32 y, f32 z,
                            f32 msec, math::bezier::EasingParam& bezier, ChrHandle target) {
    Chr* chr = handle.get();
    s32 elapsed;
    bool done;
    if (as::Context::running()->isFirstCall()) {
        s32 duration = static_cast<s32>(msec);
        SetMovePosTarget(mode, handle, rnsPos, x, y, z);
        done = !SetMovePosStart(chr, duration);
        if (!done) {
            as::Context::current()->m_NativeWorks[6].refPointer() = &bezier;
            elapsed = 0;
        }
    } else {
        elapsed = StepMovePosTime();
        done = false;
    }
    math::Vec3 targetPos = GetMovePosTarget(target);
    if (!done) {
        as::Context::current()->m_NativeWork.setInt(elapsed);
        s32 duration = as::Context::current()->m_NativeWork2.getInt();
        if (elapsed < duration) {
            math::Vec3 start = GetMovePosStart();
            f32 time = static_cast<f32>(elapsed);
            f32 total = static_cast<f32>(duration);
            const math::bezier::EasingParam& curve =
                *static_cast<math::bezier::EasingParam*>(as::Context::current()->m_NativeWorks[6].getPointer());
            f32 rate = math::bezier::Curve(time, total, curve);
            ApplyMovePos(mode, chr, rnsPos, start, targetPos, rate);
            return;
        }
    }
    FinishMovePos(mode, chr, targetPos);
}

/** The kinds of jump of Jump_core_new. */
enum JumpType {
    JUMP_TYPE_JUMP = 0,  // up by `height` above the higher end, then down
    JUMP_TYPE_UP = 1,    // straight up to the target's height
    JUMP_TYPE_FALL = 2,  // straight down to it
};

/** Sets the character's air state (STATUS_GROUND, STATUS_JUMP or STATUS_FALL). */
static inline void SetAirStatus(Chr* chr, u32 status) {
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | status;
}

/** The motion `name`, when the character's animation is not fixed and its model has it. */
static inline void ChangeJumpAnime(Chr* chr, const char* name) {
    if (!chr->m_FixAnime && chr->m_ModelLoads.hasAnime(name, chr->m_ModelLoads.m_ModelStyle, true)) {
        chr->changeAnime(name, 0, 0.0f, false, false);
    }
}

/** Constant that the scripts read: the JumpTo natives' default target, a jump on the spot. */
static math::Vec3 JUMP_STAY_POS(0.0f, -1000000.0f, 0.0f);

/** Keeps `value` in a script variable. */
static inline void SetVariableBool(as::Variable& variable, const bool& value) {
    variable.setBool(value);
}

/**
 * The jump behind the JumpTo natives. The first call works out the frames of the jump (from `msec`, or from the distance at `speed` with
 * a minimum by the jump's rise), the frames to its peak, its gravity and its first speed, and keeps them
 * with the start in the native works; it turns off the map collision below the character until the landing.
 * Each call then moves the character along the arc by the frames of the field timer. Without `freeFall` it
 * lands on `pos` when the time is up; with it the character falls on past the end until it meets the map
 * (or, with the abyss checks, falls below `abyssY` or `abyssYDist` under its start).
 */
HIDDEN void Jump_core_new(ChrHandle handle, f32 msec, f32 height, const math::Vec3& pos, s32 type, bool freeFall,
                          bool safetyAbyss, f32 speed, bool safetyYDistAbyss, f32 abyssYDist, f32 abyssY,
                          u64 ignoreFlag) {
    as::Context* context = as::Context::current();
    Chr* chr = handle.get();
    if (chr == nullptr) {
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    // The start: the character's position on the first call, else the one kept.
    math::Vec3 start;
    if (as::Context::running()->isFirstCall()) {
        start = chr->m_Position;
    } else {
        start = math::Vec3(context->m_NativeWorks[3].getFloat(), context->m_NativeWorks[4].getFloat(),
                           context->m_NativeWorks[5].getFloat());
    }
    // JUMP_STAY_POS jumps on the spot.
    math::Vec3 target;
    if (pos == JUMP_STAY_POS) {
        target = start;
    } else {
        target = pos;
    }

    if (as::Context::running()->isFirstCall()) {
        start = chr->m_Position;
        f32 dist = math::Vec3Static::XZ_Distance(start, target);
        if (dist != 0.0f && !chr->m_SetDirDisabled) {
            chr->m_Dir = math::AngleABf(start.get_x(), start.get_z(), target.get_x(), target.get_z());
        }
        // How far the character rises (or falls).
        f32 rise;
        if (type == JUMP_TYPE_JUMP) {
            if (height <= 0.0f) {
                height = std::max(dist * 0.7f, chr->m_HitHeight * 1.3333334f);
            }
            if (target.get_y() > start.get_y()) {
                rise = target.get_y() + height - start.get_y();
            } else {
                rise = start.get_y() + height - target.get_y();
            }
        } else if (type == JUMP_TYPE_UP) {
            rise = (target - start).get_y();
            height = rise;
        } else {
            rise = (start - target).get_y();
            height = rise;
        }
        if (!(rise >= 0.0f)) {
            as::Context::current()->end(as::NATIVE_SUSPEND);
            return;
        }
        // The map collision below the character is off for the jump; the abort handler and the
        // landing turn it back on.
        SetVariableBool(context->m_NativeWorks[8], chr->isCheckToHitMapLower());
        chr->setCheckToHitMapLower(false);
        SetAirStatus(chr, wld::chr::STATUS_JUMP);
        {
            std::function<void()> abortHandler = [chr, context]() {
                if (context->m_NativeWorks[8].getBool()) {
                    chr->setCheckToHitMapLower(true);
                    SetAirStatus(chr, wld::chr::STATUS_GROUND);
                }
            };
            context->m_AbortHandler = abortHandler;
        }
        // The shortest distance the jump is timed for, by its rise.
        f32 minDist;
        if (rise < 100.0f) {
            f32 r = rise / 100.0f - 1.0f;
            minDist = std::sqrt(1.0f - r * r) * 30.000002f;
        } else {
            minDist = (rise - 100.0f) * 0.05f + 30.000002f;
        }
        if (dist > 0.0f && type != JUMP_TYPE_JUMP) {
            minDist *= 0.5f;
        }
        f32 frames;
        if (msec <= 0.0f) {
            frames = std::max(minDist, dist) / speed;
        } else {
            frames = msec / FRAME_TO_MSEC;
        }
        // The frames to the peak, the gravity and the first speed.
        f32 upFrames;
        f32 gravity;
        f32 firstSpeed = 0.0f;
        if (type == JUMP_TYPE_JUMP) {
            if (target.get_y() == start.get_y()) {
                upFrames = frames * 0.5f;
                gravity = height * -2.0f / (upFrames * upFrames);
            } else if (target.get_y() > start.get_y()) {
                f32 rate = std::sqrt((target.get_y() - start.get_y()) / height + 1.0f);
                f32 downFrames = frames / (rate + 1.0f);
                gravity = height * -2.0f / (downFrames * downFrames);
                upFrames = frames - downFrames;
            } else {
                f32 rate = std::sqrt((start.get_y() - target.get_y()) / height + 1.0f);
                upFrames = frames / (rate + 1.0f);
                gravity = height * -2.0f / (upFrames * upFrames);
            }
            firstSpeed = upFrames * -gravity;
        } else {
            upFrames = frames * 0.5f;
            gravity = height * -2.0f / (upFrames * upFrames);
            if (type == JUMP_TYPE_UP) {
                firstSpeed = upFrames * -gravity;
            }
        }
        context->m_NativeWork2.setFloat(frames);
        context->m_NativeWorks[0].setFloat(upFrames);
        context->m_NativeWorks[1].setFloat(gravity);
        context->m_NativeWorks[2].setFloat(firstSpeed);
        context->m_NativeWorks[3].setFloat(start.get_x());
        context->m_NativeWorks[4].setFloat(start.get_y());
        context->m_NativeWorks[5].setFloat(start.get_z());
        // The frames run, whether it still rises, and the free fall's stall count.
        context->m_NativeWorks[6].setFloat(0.0f);
        context->m_NativeWorks[7].setBool(true);
        context->m_NativeWorks[9].setInt(1);
        if (static_cast<u32>(type) < static_cast<u32>(JUMP_TYPE_FALL)) {
            ChangeJumpAnime(chr, "ジャンプ");
            chr->playJumpSE();
        }
    }

    f32 elapsed = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate +
                  context->m_NativeWorks[6].getFloat();
    context->m_NativeWorks[6].setFloat(elapsed);
    f32 frames = context->m_NativeWork2.getFloat();
    bool rising;
    if (type == JUMP_TYPE_JUMP) {
        rising = elapsed <= context->m_NativeWorks[0].getFloat();
    } else {
        rising = type == JUMP_TYPE_UP;
    }
    f32 rate = elapsed / frames;
    if (freeFall || !(rate >= 1.0f)) {
        f32 gravity = context->m_NativeWorks[1].getFloat();
        f32 firstSpeed = context->m_NativeWorks[2].getFloat();
        f32 x = start.get_x() + rate * (target.get_x() - start.get_x());
        f32 z = start.get_z() + rate * (target.get_z() - start.get_z());
        f32 fall = elapsed * (gravity * 0.5f);
        math::Vec3 next;
        next.set_x(x);
        next.set_z(z);
        if (type == JUMP_TYPE_JUMP) {
            next.set_y(start.get_y() + elapsed * (fall + firstSpeed));
        } else {
            next.set_y(start.get_y() + elapsed * (fall * 0.5f + firstSpeed) * 0.5f);
        }
        if (rising) {
            chr->m_Position = next;
            as::Context::running()->wait();
            return;
        }
        if (context->m_NativeWorks[7].getBool()) {
            // Past the peak.
            context->m_NativeWorks[7].refBool() = false;
            ChangeJumpAnime(chr, "ジャンプ下り");
            SetAirStatus(chr, wld::chr::STATUS_FALL);
        }
        if (!freeFall) {
            chr->m_Position = next;
            as::Context::running()->wait();
            return;
        }
        // The free fall lands at the step, unless it is still above the abyss limits and the map
        // is not met yet.
        math::Vec3 landing;
        bool landed = false;
        const math::Vec3 chrPos = chr->m_Position;
        f32 chrY = chrPos.get_y();
        if ((safetyYDistAbyss && chrY < abyssY) || (safetyAbyss && start.get_y() - abyssYDist > chrY)) {
            landing = next;
            landed = true;
        } else {
            // The fall goes on until the step meets the map, at the hit offset or 0.8 of the
            // character's height up. The map is not tested before the end while the hit is off.
            CollisionResult result;
            CollisionSegment segment;
            segment.m_Start = chrPos + chr->m_HitOffsetPos;
            segment.m_End = next + chr->m_HitOffsetPos;
            if ((rate >= 1.0f || chr->m_HitShape->isEnabled()) &&
                g_CollisionScene->checkSegment(&result, segment, nullptr, ignoreFlag)) {
                const math::Vec3 offset = chr->m_HitOffsetPos;
                landing = result.m_Hit.m_Pos - offset;
                landed = true;
            } else {
                // FAKE: no code; one more block, which changes when `landing` is kept on the stack.
                FAKE_NEW_BLOCK();
                segment.m_Start = chrPos + math::Vec3(0.0f, chr->m_HitHeight * 0.8f, 0.0f);
                segment.m_End = next + math::Vec3(0.0f, chr->m_HitHeight * 0.8f, 0.0f);
                if ((rate >= 1.0f || chr->m_HitShape->isEnabled()) &&
                    g_CollisionScene->checkSegment(&result, segment, nullptr, ignoreFlag)) {
                    landing = result.m_Hit.m_Pos - math::Vec3(0.0f, chr->m_HitHeight * 0.8f, 0.0f);
                    landed = true;
                } else {
                    // No hit: the fall lands only once the height stops going down.
                    as::Variable& stall = context->m_NativeWorks[9];
                    bool counting = false;
                    if (stall.m_Type == as::Variable::TYPE_FLOAT) {
                        if (stall.getFloat() <= chrY) {
                            landing = next;
                            landed = true;
                        }
                    } else if (stall.m_Type == as::Variable::TYPE_INT) {
                        s32 count = stall.getInt() - 1;
                        if (count >= 0) {
                            stall.refInt() = count;
                            counting = true;
                        }
                    }
                    if (!counting) {
                        stall.refFloat() = chrY;
                    }
                }
            }
        }
        if (!landed) {
            chr->m_Position = next;
            as::Context::running()->wait();
            return;
        }
        const math::Vec3 landPos = landing;
        chr->m_Position = landPos;
        if (type != JUMP_TYPE_UP) {
            ChangeJumpAnime(chr, "静止");
            chr->playLanding(true);
        }
        if (context->m_NativeWorks[8].getBool()) {
            chr->setCheckToHitMapLower(true);
            SetAirStatus(chr, wld::chr::STATUS_GROUND);
        }
        as::Context::current()->end(as::NATIVE_SUSPEND);
        return;
    }
    // The landing at the target.
    math::Vec3 landing;
    landing = target;
    chr->m_Position = landing;
    if (type != JUMP_TYPE_UP) {
        ChangeJumpAnime(chr, "静止");
        // The landing's sound and effect.
        chr->playLanding(true);
    }
    if (context->m_NativeWorks[8].getBool()) {
        chr->setCheckToHitMapLower(true);
        SetAirStatus(chr, wld::chr::STATUS_GROUND);
    }
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

/** Runs the jump all JumpTo natives share. */
// FAKE: the JumpTo natives pass their handle through this copy to Jump_core_new; called directly, the core
// gets its handle in another order in the natives with more arguments.
static void JumpCore(ChrHandle handle, f32 msec, f32 height, const math::Vec3& pos, s32 type, bool freeFall,
                     bool safetyAbyss, f32 speed, bool safetyYDistAbyss, f32 abyssYDist, f32 abyssY,
                     u64 ignoreFlag) {
    Jump_core_new(handle, msec, height, pos, type, freeFall, safetyAbyss, speed, safetyYDistAbyss, abyssYDist,
                  abyssY, ignoreFlag);
}

// hit::COL_FLAG_IGNORE_NPC_MASK: the collision flags a jump ignores by default.
static const u64 COL_FLAG_IGNORE_NPC_MASK = 0x210b6c084318b15;

/**
 * The walk cores behind the Walk* natives (to a position or along a spline, in a time or at the walk speed,
 * or over a distance; with their own walk and run motions). WalkMain is below.
 */
HIDDEN void WalkMain(ChrHandle handle, math::Vec3 pos, math::RoundedNonuniformSpline* rnsPos, math::Vec3 dir,
                     bool height, f32 msec, f32 dist, bool alwaysWalk, const char* walkAnime,
                     const char* runAnime);

/**
 * The walk at the walk speed: on the first call, turns the character toward `pos` (or along the start of
 * `rnsPos`, flattened to its height unless `height`) and works out the distance and the direction; then
 * WalkMain walks it there.
 */
HIDDEN void WalkCore(const ChrHandle& handle, const math::Vec3& pos, math::RoundedNonuniformSpline* rnsPos,
                     bool height, bool alwaysWalk, const char* walkAnime, const char* runAnime) {
    math::Vec3 target = pos;
    math::Vec3 dir(0.0f, 0.0f, 0.0f);
    f32 dist = 0.0f;
    if (as::Context::running()->isFirstCall()) {
        Chr* chr = handle.get();
        if (rnsPos == nullptr) {
            if (!height) {
                math::Vec3 p = pos;
                p.set_y(chr->m_Position.get_y());
                dist = math::Vec3Static::XZ_Distance(chr->m_Position, pos);
                math::Vec3 t;
                t = p - chr->m_Position;
                if (dist != 0.0f) {
                    t.XZ_Normalize();
                    dir._v = t._v;
                    chr->m_Dir = math::CalcDir(pos.get_x() - chr->m_Position.get_x(),
                                               pos.get_z() - chr->m_Position.get_z());
                }
            } else {
                math::Vec3 cur = chr->m_Position;
                math::Vec3 n;
                n = pos - cur;
                f32 xzDist = math::Vec3Static::XZ_Distance(cur, pos);
                dist = n.Length();
                if (dist != 0.0f) {
                    n.Normalize();
                    dir._v = n._v;
                }
                if (xzDist != 0.0f) {
                    chr->m_Dir = math::CalcDir(pos.get_x() - chr->m_Position.get_x(),
                                               pos.get_z() - chr->m_Position.get_z());
                }
            }
        } else {
            if (height) {
                dist = rnsPos->getLength(14);
                dir = math::Vec3Static::Normalize(rnsPos->getVelocity(0.0f));
            } else {
                FlattenPath(ChrHandle(chr), *rnsPos);
                dist = rnsPos->getLength(14);
                dir = math::Vec3Static::Normalize(rnsPos->getVelocity(0.0f));
            }
            chr->m_Dir = math::CalcDir(dir.get_x(), dir.get_z());
            // The walk ends at the path's end.
            target = rnsPos->getPosition(1.0f);
        }
    }
    WalkMain(handle, target, rnsPos, dir, height, 0.0f, dist, alwaysWalk, walkAnime, runAnime);
}

/** The walk in `msec`: as WalkCore, but the character keeps its direction when `fixDir`. */
// FAKE: noinline: the game calls it out of line, and clang would inline it.
__attribute__((noinline)) HIDDEN void WalkMSecCore(ChrHandle handle, f32 msec, const math::Vec3& pos, math::RoundedNonuniformSpline* rnsPos,
                                                   bool height, bool alwaysWalk, const char* walkAnime, const char* runAnime, bool fixDir) {
    math::Vec3 target = pos;
    math::Vec3 dir(0.0f, 0.0f, 0.0f);
    f32 dist = 0.0f;
    if (as::Context::running()->isFirstCall()) {
        Chr* chr = handle.get();
        if (rnsPos == nullptr) {
            if (!height) {
                math::Vec3 p = pos;
                p.set_y(chr->m_Position.get_y());
                dist = math::Vec3Static::XZ_Distance(chr->m_Position, pos);
                math::Vec3 t;
                t = p - chr->m_Position;
                if (dist != 0.0f) {
                    t.XZ_Normalize();
                    dir._v = t._v;
                    if (!fixDir) {
                        chr->m_Dir = math::CalcDir(pos.get_x() - chr->m_Position.get_x(),
                                                   pos.get_z() - chr->m_Position.get_z());
                    }
                }
            } else {
                math::Vec3 cur = chr->m_Position;
                math::Vec3 n;
                n = pos - cur;
                f32 xzDist = math::Vec3Static::XZ_Distance(cur, pos);
                dist = n.Length();
                if (dist != 0.0f) {
                    n.Normalize();
                    dir._v = n._v;
                }
                if (xzDist != 0.0f && !fixDir) {
                    chr->m_Dir = math::CalcDir(pos.get_x() - chr->m_Position.get_x(),
                                               pos.get_z() - chr->m_Position.get_z());
                }
            }
        } else {
            if (height) {
                dist = rnsPos->getLength(14);
                dir = math::Vec3Static::Normalize(rnsPos->getVelocity(0.0f));
                if (!fixDir) {
                    chr->m_Dir = math::CalcDir(dir);
                }
            } else {
                FlattenPath(ChrHandle(chr), *rnsPos);
                dist = rnsPos->getLength(14);
                dir = math::Vec3Static::Normalize(rnsPos->getVelocity(0.0f));
                if (!fixDir) {
                    chr->m_Dir = math::CalcDir(dir);
                }
            }
            target = rnsPos->getPosition(1.0f);
        }
    }
    WalkMain(handle, target, rnsPos, dir, height, msec, dist, alwaysWalk, walkAnime, runAnime);
}

static Chr* LookupSerialFirst(const ChrHandle& handle);

/**
 * The walk core under the Walk* natives: walks `dist` to `pos` along `dir` (or along `rnsPos`, the direction
 * following the path), in `msec` or at the walk speed (msec 0), one step per frame of the field timer. The
 * first call keeps the target, the direction (or the path's length), the distance left and the speed in the
 * native works and starts the walk or run motion. When the distance is used up the character is put on the
 * target if it is near and the script resumes.
 */
HIDDEN void WalkMain(ChrHandle handle, math::Vec3 pos, math::RoundedNonuniformSpline* rnsPos, math::Vec3 dir,
                     bool height, f32 msec, f32 dist, bool alwaysWalk, const char* walkAnime,
                     const char* runAnime) {
    Chr* chr = LookupSerialFirst(handle);
    f32 posX = chr->m_Position.get_x();
    f32 posY = chr->m_Position.get_y();
    f32 posZ = chr->m_Position.get_z();
    if (as::Context::running()->isFirstCall()) {
        f32 targetX = pos.get_x();
        as::Context::current()->m_NativeWorks[3].setFloat(targetX);
        f32 targetY = pos.get_y();
        as::Context::current()->m_NativeWorks[4].setFloat(targetY);
        f32 targetZ = pos.get_z();
        as::Context::current()->m_NativeWorks[5].setFloat(targetZ);
        // FAKE: one pointer for the two variables that hold the direction, so that both ways share the
        // clearing at the end.
        as::Variable* dirWork;
        f32 dirVal;
        if (rnsPos != nullptr) {
            // A path keeps its length instead.
            dirWork = &as::Context::current()->m_NativeWork;
            dirVal = dist;
        } else {
            f32 dirX = dir.get_x();
            as::Context::current()->m_NativeWork.setFloat(dirX);
            f32 dirY = dir.get_y();
            as::Context::current()->m_NativeWork2.setFloat(dirY);
            dirVal = dir.get_z();
            dirWork = &as::Context::current()->m_NativeWorks[0];
        }
        dirWork->setFloat(dirVal);
        as::Context::current()->m_NativeWorks[1].setFloat(dist);
        // An empty walk name plays no motion at all.
        bool noAnime = walkAnime != nullptr && walkAnime[0] == '\0';
        f32 speed = msec <= 0.0f ? chr->m_MoveSpeed : dist / (msec / FRAME_TO_MSEC);
        as::Context::current()->m_NativeWorks[2].setFloat(speed);
        if (!chr->m_FixAnime && !noAnime) {
            f32 moveSpeed = chr->m_MoveSpeed;
            if (alwaysWalk) {
                const char* anime = walkAnime;
                if (anime == nullptr) {
                    if (chr->m_ModelLoads.hasAnime("歩き", chr->m_ModelLoads.m_ModelStyle, true)) {
                        chr->changeAnime("歩き", 0, 0.0f, false, false);
                    }
                } else {
                    chr->changeAnime(anime, 0, 0.0f, false, false);
                }
            } else if (chr->m_RunSpeed <= (speed < 0.0f ? moveSpeed : speed)) {
                const char* anime = runAnime;
                if (anime == nullptr) {
                    if (chr->m_ModelLoads.hasAnime("走り", chr->m_ModelLoads.m_ModelStyle, true)) {
                        chr->changeAnime("走り", 0, 0.0f, false, false);
                    }
                } else {
                    chr->changeAnime(anime, 0, 0.0f, false, false);
                }
            } else {
                // Below the run speed: the walk motion as well.
                const char* anime = walkAnime;
                if (anime == nullptr) {
                    if (chr->m_ModelLoads.hasAnime("歩き", chr->m_ModelLoads.m_ModelStyle, true)) {
                        chr->changeAnime("歩き", 0, 0.0f, false, false);
                    }
                } else {
                    chr->changeAnime(anime, 0, 0.0f, false, false);
                }
            }
        }
    }

    // The direction (or the path's length), the target and the speed.
    f32 dirX = as::Context::current()->m_NativeWork.getFloat();
    f32 dirY;
    f32 dirZ;
    f32 length = dirX;
    if (rnsPos == nullptr) {
        dirY = as::Context::current()->m_NativeWork2.getFloat();
        dirZ = as::Context::current()->m_NativeWorks[0].getFloat();
    }
    f32 targetX = as::Context::current()->m_NativeWorks[3].getFloat();
    f32 targetY = as::Context::current()->m_NativeWorks[4].getFloat();
    f32 targetZ = as::Context::current()->m_NativeWorks[5].getFloat();
    f32 speed = as::Context::current()->m_NativeWorks[2].getFloat();
    // FAKE: the game looks the running context up here and drops it.
    as::Context::current();

    f32 frames = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    // Where on the path the character is now.
    math::Vec3 pathPos(0.0f, 0.0f, 0.0f);
    if (rnsPos != nullptr) {
        f32 left = as::Context::current()->m_NativeWorks[1].getFloat();
        pathPos = rnsPos->getPosition((length - left) / length);
    }
    while (frames > 0.0f) {
        f32 left = as::Context::current()->m_NativeWorks[1].getFloat();
        f32 step = frames > 1.0f ? speed : speed * frames;
        f32 rest;
        if (left > step) {
            rest = left - step;
        } else {
            // The last step: only what is left.
            as::Context::current()->m_NativeWorks[2].refFloat() = left;
            rest = 0.0f;
            step = left;
        }
        as::Context::current()->m_NativeWorks[1].refFloat() = rest;

        f32 moveZ;
        f32 moveY;
        f32 moveX;
        if (rnsPos == nullptr) {
            moveX = dirX * step;
            moveY = dirY * step;
            moveZ = dirZ * step;
        } else {
            math::Vec3 next = rnsPos->getPosition((length - rest) / length);
            math::Vec3 move = next - pathPos;
            moveX = move.get_x();
            moveZ = move.get_z();
            math::Vec3 moveXZ = move;
            moveXZ.set_y(0.0f);
            if (moveXZ.LengthSquared() > 0.0f) {
                chr->m_Dir = math::CalcDir(moveX, moveZ);
            }
            pathPos = next;
            moveY = move.get_y();
        }
        posX += moveX;
        posY += moveY;
        posZ += moveZ;
        if (!height) {
            // On the ground the height is the character's own.
            chr->m_Position.set_x(posX);
            chr->m_Position.set_z(posZ);
        } else {
            f32 rise = posY - chr->m_Position.get_y();
            if (rise > 0.0f) {
                chr->m_RiseHeight += rise;
            }
            chr->m_Position = math::Vec3(posX, posY, posZ);
        }
        if (!(rest > 0.0f) || !(step > 0.0f)) {
            if (!height) {
                f32 dx = targetX - posX;
                f32 dz = targetZ - posZ;
                if (std::sqrt(dz * dz + dx * dx) < step + 0.005f) {
                    // Close enough: put it on the target.
                    chr->m_Position.set_x(targetX);
                    chr->m_Position.set_z(targetZ);
                }
            } else {
                if (math::Vec3(targetX - posX, targetY - posY, targetZ - posZ).Length() < step + 0.005f) {
                    chr->m_Position = math::Vec3(targetX, targetY, targetZ);
                }
            }
            // The script yields once more after the walk.
            as::Context::current()->end(as::NATIVE_SUSPEND);
            return;
        }
        frames -= 1.0f;
    }
    as::Context::current()->wait();
}

/** The position `dist` ahead of the character, and the direction it faces. */
HIDDEN void WalkDistanceCore(ChrHandle handle, bool alwaysWalk, const char* walkAnime, const char* runAnime,
                             f32 dist) {
    math::Vec3 dir;
    math::Vec3 pos;
    if (as::Context::running()->isFirstCall()) {
        Chr* chr = LookupSerialFirst(handle);
        f32 rad = chr->m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 sin = nn::util::SinEst(rad);
        f32 cos = nn::util::CosEst(rad);
        dir = math::Vec3(sin, 0.0f, -cos);
        pos = chr->m_Position + dir * dist;
    }
    WalkMain(handle, pos, nullptr, dir, false, 0.0f, dist, alwaysWalk, walkAnime, runAnime);
}

/** Lets a character walk straight on over a distance, in a set time. */
HIDDEN void WalkDistanceMSecCore(ChrHandle handle, f32 msec, f32 dist, bool alwaysWalk, const char* walkAnime,
                                 const char* runAnime) {
    math::Vec3 dir;
    math::Vec3 pos;
    if (as::Context::running()->isFirstCall()) {
        Chr* chr = LookupSerialFirst(handle);
        f32 rad = chr->m_Dir * (nn::util::detail::FloatPi / nn::util::detail::FloatDegree180);
        f32 sin = nn::util::SinEst(rad);
        f32 cos = nn::util::CosEst(rad);
        dir = math::Vec3(sin, 0.0f, -cos);
        pos = chr->m_Position + dir * dist;
    }
    WalkMain(handle, pos, nullptr, dir, false, msec, dist, alwaysWalk, walkAnime, runAnime);
}

/** The bits of a trail's `work` (InitTrail clears them; CheckStalledTrail counts 1 to 4). */
enum TrailWork {
    TRAIL_WORK_MOVING = 0x1,  // moving last frame: the stop range is trailR, else trailR + 1
    // Stalled this frame (blocked or riding), then the three frames before it.
    TRAIL_WORK_STALL_0 = 0x2,
    TRAIL_WORK_STALL_1 = 0x4,  // also set when the last steps came no closer
    TRAIL_WORK_STALL_2 = 0x8,
    TRAIL_WORK_STALL_3 = 0x10,
    // Moved this frame, then the two frames before it.
    TRAIL_WORK_MOVED_0 = 0x20,
    TRAIL_WORK_MOVED_1 = 0x40,
    TRAIL_WORK_MOVED_2 = 0x80,
};

/** The length of `v`, in every lane. */
// FAKE: Vec3::Length without the last read of a component, so that TrailCore reads it only after its test of
// the height.
static inline float32x4_t LengthLanes(const math::Vec3& v) {
    float32x2_t dot = nn::util::neon::VectorDot(v._v, v._v);
    return vsqrtq_f32(vcombine_f32(dot, dot));
}

/**
 * One frame of the TrailTo natives: steps the character toward `pos` (on the ground unless `height`) at
 * `speed` (the move speed when not positive) until it is within `trailR`, and plays its walk, run or stay
 * motion (the defaults when the names are null; none at all when the walk name is empty). The history of the
 * steps is kept in `work`. True while it still moves.
 */
HIDDEN bool TrailCore(ChrHandle handle, s32& work, math::Vec3 pos, bool height, bool alwaysWalk,
                      const char* walkAnime, const char* runAnime, const char* stayAnime, f32 speed,
                      f32 trailR) {
    // FAKE: the lookup is a call until the link, which keeps the way for a missing character before the copy
    // of the position.
    Chr* chr = static_cast<Chr*>(util::GetHandleObject(handle));
    math::Vec3 cur = chr->m_Position;
    math::Vec3 diff = pos - cur;
    math::Vec3 flat;
    if (height) {
        flat = diff;
    } else {
        flat = diff.XZ();
    }
    f32 dist = flat.Length();
    // FAKE: the game looks the running context up here and drops it.
    as::Context::current();
    f32 rate = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
    if (speed <= 0.0f) {
        speed = chr->m_MoveSpeed;
    }
    if (trailR < 0.0f) {
        trailR = 0.0f;
    }
    // A moving character stops at trailR, a standing one starts only beyond trailR + 1.
    f32 range = (work & TRAIL_WORK_MOVING) != 0 ? trailR : trailR + 1.0f;
    f32 step = 0.0f;
    bool moving = false;
    if (dist <= range) {
        speed = 0.0f;
    } else {
        f32 frameSpeed = rate * speed;
        math::Vec3 dir = flat / dist;
        chr->m_Dir = math::CalcDir(flat.get_x(), flat.get_z());
        step = dist - trailR;
        step = std::min(frameSpeed, step);
        math::Vec3 move = dir * step;
        f32 rest = dist - step;
        chr->m_Position = cur + move;
        // Both tests are computed, without a branch between them.
        if ((step > 0.0f) & (rest > trailR)) {
            work |= TRAIL_WORK_MOVING;
            moving = true;
        }
    }
    if (!moving) {
        work &= ~TRAIL_WORK_MOVING;
    }

    bool noAnime = walkAnime != nullptr && walkAnime[0] == '\0';
    if (!chr->m_FixAnime && !noAnime) {
        if (!(speed > 0.0f)) {
            if (stayAnime != nullptr) {
                chr->changeAnime(stayAnime, 0, 0.0f, false, false);
            } else if (chr->m_ModelLoads.hasAnime("静止", chr->m_ModelLoads.m_ModelStyle, true)) {
                chr->changeAnime("静止", 0, 0.0f, false, false);
            }
        } else {
            f32 moveSpeed = chr->m_MoveSpeed;
            moveSpeed = speed < 0.0f ? moveSpeed : speed;
            if (alwaysWalk) {
                if (walkAnime != nullptr) {
                    chr->changeAnime(walkAnime, 0, 0.0f, false, false);
                } else if (chr->m_ModelLoads.hasAnime("歩き", chr->m_ModelLoads.m_ModelStyle, true)) {
                    chr->changeAnime("歩き", 0, 0.0f, false, false);
                }
            } else if (chr->m_RunSpeed <= moveSpeed) {
                if (runAnime != nullptr) {
                    chr->changeAnime(runAnime, 0, 0.0f, false, false);
                } else if (chr->m_ModelLoads.hasAnime("走り", chr->m_ModelLoads.m_ModelStyle, true)) {
                    chr->changeAnime("走り", 0, 0.0f, false, false);
                }
            } else {
                if (walkAnime != nullptr) {
                    chr->changeAnime(walkAnime, 0, 0.0f, false, false);
                } else if (chr->m_ModelLoads.hasAnime("歩き", chr->m_ModelLoads.m_ModelStyle, true)) {
                    chr->changeAnime("歩き", 0, 0.0f, false, false);
                }
            }
        }
    }

    // Shifts the histories one frame on; bit 0 stays.
    u32 bits = static_cast<u32>(work);
    u32 next = (bits & 0xffffff00) | (bits & TRAIL_WORK_MOVING) | (moving ? TRAIL_WORK_MOVED_0 : 0) |
               (((bits >> 6) & 1) << 7) | (((bits >> 5) & 1) << 6) | (((bits >> 3) & 1) << 4) |
               (((bits >> 2) & 1) << 3) | (((bits >> 1) & 1) << 2);
    work = static_cast<s32>(next);
    if (moving && (step <= 0.0f || (chr->m_Ride != nullptr && chr->m_Ride->chr.get() != nullptr))) {
        work |= TRAIL_WORK_STALL_0;
    }
    // Moving for the last two frames: stalled too when the positions last set came no closer.
    if ((work & (TRAIL_WORK_MOVED_1 | TRAIL_WORK_MOVED_2 | TRAIL_WORK_STALL_1)) ==
        (TRAIL_WORK_MOVED_1 | TRAIL_WORK_MOVED_2)) {
        float32x4_t setLen;
        float32x4_t prevLen;
        if (height) {
            setLen = LengthLanes(chr->m_SetPos - pos);
            prevLen = LengthLanes(chr->m_SetPosPrev - pos);
        } else {
            setLen = LengthLanes((chr->m_SetPos - pos).XZ());
            prevLen = LengthLanes((chr->m_SetPosPrev - pos).XZ());
        }
        f32 setDist = vgetq_lane_f32(setLen, 0);
        f32 prevDist = vgetq_lane_f32(prevLen, 0);
        if (speed / 10.0f + setDist >= prevDist) {
            work |= TRAIL_WORK_STALL_1;
        }
    }
    as::Context::current()->done();
    return moving;
}

/** The character of `handle`, or null when it is gone. */
// FAKE: the unchecked lookup reading the serial first, as some natives' code does (see chr_direction.cpp).
static Chr* LookupSerialFirst(const ChrHandle& handle) {
    u64 serial = handle.m_Serial;
    util::HandleSlot* slots = util::g_HandleSlots[handle.m_Type];
    util::HandleSlot& slot = slots[handle.m_Index];
    Chr* chr = static_cast<Chr*>(slot.object);
    return slot.serial == serial ? chr : nullptr;
}

/**
 * On a native's first call, puts every node of `path` at the character's height (the paths of the walks that
 * keep to the ground).
 */
static void FlattenPath(ChrHandle handle, math::RoundedNonuniformSpline& path) {
    if (!as::Context::running()->isFirstCall()) {
        return;
    }
    Chr* chr = handle.operator->();
    std::vector<math::RoundedNonuniformSpline::Node>& nodes = path.getNodes();
    f32 y = chr->m_Position.get_y();
    size_t count = nodes.size();
    if (count == 0) {
        path.clearNodes();
        path.build();
        return;
    }
    // FAKE: an empty asm, so that the address of the memory manager is not read before the character's height.
    FAKE_BARRIER();
    std::vector<nn::util::Vector3f> points(count);
    for (size_t i = 0; i < count; i++) {
        points[i] = nodes[i].position;
        points[i].SetY(y);
    }
    path.clearNodes();
    for (size_t i = 0; i < count; i++) {
        path.addNode(reinterpret_cast<const math::Vec3&>(points[i]));
    }
    path.build();
}

/** How fast a character moves. */
static f32 GetMoveSpeed(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_MoveSpeed;
}

/** Sets how fast a character moves. */
static void SetMoveSpeed(ChrHandle handle, f32 spd) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_MoveSpeed = spd;
}

/** How fast a character gets faster. */
static f32 GetAccelSpeed(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_AccelSpeed;
}

/** Sets how fast a character gets faster. */
static void SetAccelSpeed(ChrHandle handle, f32 spd) {
    as::Context::current()->done();
    handle->m_AccelSpeed = spd;
}

/** The speed of a character in each direction. */
static math::Vec3 GetVelocity(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_Velocity;
}

/** Sets the speed of a character in each direction. */
static void SetVelocity(ChrHandle handle, const math::Vec3& v) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_Velocity.set_x(v.get_x());
    chr->m_Velocity.set_y(v.get_y());
    chr->m_Velocity.set_z(v.get_z());
}

/** The speed from which on a character runs. */
static f32 GetRunSpeed(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_RunSpeed;
}

/** Sets the speed from which on a character runs. */
static void SetRunSpeed(ChrHandle handle, f32 spd) {
    as::Context::current()->done();
    handle->m_RunSpeed = spd;
}

/** Moves a character to a place, in a set time, by the kind of move `type`. */
static void MovePos(ChrHandle handle, f32 tx, f32 ty, f32 tz, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, msec, type, ChrHandle(), pow);
}

/** Moves a character to a place, in a set time, with the timing of a spline. */
static void MovePos(ChrHandle handle, f32 tx, f32 ty, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, msec, rns, ChrHandle());
}

/** Moves a character to a place, in a set time, with the timing of a list of curves. */
static void MovePos(ChrHandle handle, f32 tx, f32 ty, f32 tz, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, msec, bezier_array, ChrHandle());
}

/** Moves a character to a place, in a set time, with the timing of a curve. */
static void MovePos(ChrHandle handle, f32 tx, f32 ty, f32 tz, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, msec, bezier, ChrHandle());
}

/** Moves a character to a place from `target`, in a set time, by the kind of move `type`. */
static void MovePos(ChrHandle handle, ChrHandle target, f32 tx, f32 ty, f32 tz, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, msec, type, target, pow);
}

/** Ends a character's jump or fall. */
static void CancelJumpFall(ChrHandle handle) {
    Chr* chr = LookupSerialFirst(handle);
    chr->setCheckToHitMapLower(true);
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | wld::chr::STATUS_GROUND;
    as::Context::current()->done();
}

/** Marks a character as jumping. */
static void SetFlgJump(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | wld::chr::STATUS_JUMP;
    as::Context::current()->done();
}

/** Marks a character as falling. */
static void SetFlgFall(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | wld::chr::STATUS_FALL;
    as::Context::current()->done();
}

/** Marks a character as standing on the ground. */
static void SetFlgOnGround(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | wld::chr::STATUS_GROUND;
    as::Context::current()->done();
}

/** Lets a character move faster. */
static void EnableSpeedup(ChrHandle handle) {
    handle->m_StyleFlags |= wld::chr::STYLE_SPEEDUP;
    as::Context::current()->done();
}

/** Ends EnableSpeedup. */
static void DisableSpeedup(ChrHandle handle) {
    handle->m_StyleFlags &= ~wld::chr::STYLE_SPEEDUP;
    as::Context::current()->done();
}

/** Lets a character move slower. */
static void EnableSlowdown(ChrHandle handle) {
    handle->m_StyleFlags |= wld::chr::STYLE_SLOWDOWN;
    as::Context::current()->done();
}

/** Ends EnableSlowdown. */
static void DisableSlowdown(ChrHandle handle) {
    handle->m_StyleFlags &= ~wld::chr::STYLE_SLOWDOWN;
    as::Context::current()->done();
}

/** Shows a character as one in the background. */
static void EnableBackGroundMode(ChrHandle handle) {
    handle->m_StyleFlags |= wld::chr::STYLE_BACKGROUND;
    if (wld::chr::StyleMode* pera = handle->m_Pera.get()) {
        pera->update();
    }
    as::Context::current()->done();
}

/** Ends EnableBackGroundMode. */
static void DisableBackGroundMode(ChrHandle handle) {
    handle->m_StyleFlags &= ~wld::chr::STYLE_BACKGROUND;
    if (wld::chr::StyleMode* pera = handle->m_Pera.get()) {
        pera->update();
    }
    as::Context::current()->done();
}

/** Shows a character made of dots. */
static void EnableDotMode(ChrHandle handle) {
    handle->m_StyleFlags |= wld::chr::STYLE_DOT;
    if (wld::chr::StyleMode* pera = handle->m_Pera.get()) {
        pera->update();
    }
    as::Context::current()->done();
}

/** Ends EnableDotMode. */
static void DisableDotMode(ChrHandle handle) {
    handle->m_StyleFlags &= ~wld::chr::STYLE_DOT;
    if (wld::chr::StyleMode* pera = handle->m_Pera.get()) {
        pera->update();
    }
    as::Context::current()->done();
}

/**
 * Lets a character follow a place up to the distance `trail_r`, at the speed `move_speed`, in height too,
 * with motions of its own; true while it moves.
 */
static bool TrailToSpeed_Height_Anime(ChrHandle handle, s32& work, f32 move_speed, const math::Vec3& pos,
                                      f32 trail_r, as::string walkAnime, as::string runAnime,
                                      as::string stayAnime, bool always_walk) {
    return TrailCore(handle, work, pos, true, always_walk, walkAnime.c_str(), runAnime.c_str(),
                     stayAnime.c_str(), move_speed, trail_r);
}

/**
 * Lets a character follow a place up to the distance `trail_r`, at the speed `move_speed`, in height too;
 * true while it moves.
 */
static bool TrailToSpeed_Height(ChrHandle handle, s32& work, f32 move_speed, const math::Vec3& pos,
                                f32 trail_r) {
    return TrailCore(handle, work, pos, true, false, nullptr, nullptr, nullptr, move_speed, trail_r);
}

/**
 * Lets a character follow a place up to the distance `trail_r`, at the speed `move_speed`, with motions of
 * its own; true while it moves.
 */
static bool TrailToSpeed_Anime(ChrHandle handle, s32& work, f32 move_speed, const math::Vec3& pos,
                               f32 trail_r, as::string walkAnime, as::string runAnime, as::string stayAnime,
                               bool always_walk) {
    return TrailCore(handle, work, pos, false, always_walk, walkAnime.c_str(), runAnime.c_str(),
                     stayAnime.c_str(), move_speed, trail_r);
}

/**
 * Lets a character follow a place up to the distance `trail_r`, at the speed `move_speed`; true while it
 * moves.
 */
static bool TrailToSpeed(ChrHandle handle, s32& work, f32 move_speed, const math::Vec3& pos, f32 trail_r) {
    return TrailCore(handle, work, pos, false, false, nullptr, nullptr, nullptr, move_speed, trail_r);
}

/**
 * Lets a character follow a place up to the distance `trail_r`, in height too, with motions of its own; true
 * while it moves.
 */
static bool TrailTo_Height_Anime(ChrHandle handle, s32& work, const math::Vec3& pos, f32 trail_r,
                                 as::string walkAnime, as::string runAnime, as::string stayAnime,
                                 bool always_walk) {
    return TrailCore(handle, work, pos, true, always_walk, walkAnime.c_str(), runAnime.c_str(),
                     stayAnime.c_str(), -1.0f, trail_r);
}

/** Lets a character follow a place up to the distance `trail_r`; true while it moves. */
static bool TrailTo(ChrHandle handle, s32& work, const math::Vec3& pos, f32 trail_r) {
    return TrailCore(handle, work, pos, false, false, nullptr, nullptr, nullptr, -1.0f, trail_r);
}

/**
 * Lets a character follow a place up to the distance `trail_r`, with motions of its own; true while it
 * moves.
 */
static bool TrailTo_Anime(ChrHandle handle, s32& work, const math::Vec3& pos, f32 trail_r,
                          as::string walkAnime, as::string runAnime, as::string stayAnime, bool always_walk) {
    return TrailCore(handle, work, pos, false, always_walk, walkAnime.c_str(), runAnime.c_str(),
                     stayAnime.c_str(), -1.0f, trail_r);
}

/** Lets a character follow a place up to the distance `trail_r`, in height too; true while it moves. */
static bool TrailTo_Height(ChrHandle handle, s32& work, const math::Vec3& pos, f32 trail_r) {
    return TrailCore(handle, work, pos, true, false, nullptr, nullptr, nullptr, -1.0f, trail_r);
}

/** Clears the history of steps that a TrailTo keeps in `work`. */
static void InitTrail(ChrHandle handle, s32& work) {
    as::Context::current()->done();
    work = 0;
}

/** Whether the character of a TrailTo is stuck: it stalled in two or more of the last four frames. */
static bool CheckStalledTrail(ChrHandle handle, s32& work) {
    return ((work >> 1) & 1) + ((work >> 2) & 1) + ((work >> 3) & 1) + ((work >> 4) & 1) > 1;
}

/**
 * The trail towards another character: TrailCore on the target's position, looked up after the natives'
 * animation names.
 */
static bool TrailToTarget(ChrHandle handle, s32& work, ChrHandle target, bool height, bool alwaysWalk,
                          const char* walkAnime, const char* runAnime, const char* stayAnime, f32 speed,
                          f32 trailR) {
    return TrailCore(handle, work, target.get()->m_Position, height, alwaysWalk, walkAnime, runAnime, stayAnime,
                     speed, trailR);
}

/** Lets a character follow a character up to the distance `trail_r`; true while it moves. */
static bool TrailTo(ChrHandle handle, s32& work, ChrHandle target, f32 trail_r) {
    return TrailToTarget(handle, work, target, false, false, nullptr, nullptr, nullptr, -1.0f, trail_r);
}

/**
 * Lets a character follow a character up to the distance `trail_r`, with motions of its own; true while it
 * moves.
 */
static bool TrailTo_Anime(ChrHandle handle, s32& work, ChrHandle target, f32 trail_r, as::string walkAnime,
                          as::string runAnime, as::string stayAnime, bool always_walk) {
    return TrailToTarget(handle, work, target, false, always_walk, walkAnime.c_str(), runAnime.c_str(),
                         stayAnime.c_str(), -1.0f, trail_r);
}

/** Lets a character follow a character up to the distance `trail_r`, in height too; true while it moves. */
static bool TrailTo_Height(ChrHandle handle, s32& work, ChrHandle target, f32 trail_r) {
    return TrailToTarget(handle, work, target, true, false, nullptr, nullptr, nullptr, -1.0f, trail_r);
}

/**
 * Lets a character follow a character up to the distance `trail_r`, in height too, with motions of its own;
 * true while it moves.
 */
static bool TrailTo_Height_Anime(ChrHandle handle, s32& work, ChrHandle target, f32 trail_r,
                                 as::string walkAnime, as::string runAnime, as::string stayAnime,
                                 bool always_walk) {
    return TrailToTarget(handle, work, target, true, always_walk, walkAnime.c_str(), runAnime.c_str(),
                         stayAnime.c_str(), -1.0f, trail_r);
}

/**
 * Lets a character follow a character up to the distance `trail_r`, at the speed `move_speed`; true while it
 * moves.
 */
static bool TrailToSpeed(ChrHandle handle, s32& work, f32 move_speed, ChrHandle target, f32 trail_r) {
    return TrailToTarget(handle, work, target, false, false, nullptr, nullptr, nullptr, move_speed, trail_r);
}

/**
 * Lets a character follow a character up to the distance `trail_r`, at the speed `move_speed`, with motions
 * of its own; true while it moves.
 */
static bool TrailToSpeed_Anime(ChrHandle handle, s32& work, f32 move_speed, ChrHandle target, f32 trail_r,
                               as::string walkAnime, as::string runAnime, as::string stayAnime,
                               bool always_walk) {
    const as::string* p = &runAnime;
    return TrailToTarget(handle, work, target, false,
                         ({
                             // FAKE: no code; uses both values here, so that they are kept until this point.
                             FAKE_VALUE2(always_walk, p);
                             always_walk;
                         }),
                         walkAnime.c_str(), p->c_str(), stayAnime.c_str(), move_speed, trail_r);
}

/**
 * Lets a character follow a character up to the distance `trail_r`, at the speed `move_speed`, in height
 * too; true while it moves.
 */
static bool TrailToSpeed_Height(ChrHandle handle, s32& work, f32 move_speed, ChrHandle target, f32 trail_r) {
    return TrailToTarget(handle, work, target, true, false, nullptr, nullptr, nullptr, move_speed, trail_r);
}

/**
 * Lets a character follow a character up to the distance `trail_r`, at the speed `move_speed`, in height
 * too, with motions of its own; true while it moves.
 */
static bool TrailToSpeed_Height_Anime(ChrHandle handle, s32& work, f32 move_speed, ChrHandle target,
                                      f32 trail_r, as::string walkAnime, as::string runAnime,
                                      as::string stayAnime, bool always_walk) {
    const as::string* p = &runAnime;
    return TrailToTarget(handle, work, target, true,
                         ({
                             // FAKE: no code; uses both values here, so that they are kept until this point.
                             FAKE_VALUE2(always_walk, p);
                             always_walk;
                         }),
                         walkAnime.c_str(), p->c_str(), stayAnime.c_str(), move_speed, trail_r);
}

/** Lets a character walk straight on over a distance, in a set time, with motions of its own. */
static void WalkDistanceMSec_Anime(ChrHandle handle, f32 move_msec, f32 dist, as::string walkAnime,
                                   as::string runAnime, bool always_walk) {
    WalkDistanceMSecCore(handle, move_msec, dist, always_walk, walkAnime.c_str(), runAnime.c_str());
}

/** Lets a character walk straight on over a distance, in a set time. */
static void WalkDistanceMSec(ChrHandle handle, f32 move_msec, f32 dist) {
    WalkDistanceMSecCore(handle, move_msec, dist, false, nullptr, nullptr);
}

/** Lets a character walk straight on over a distance, with motions of its own. */
static void WalkDistance_Anime(ChrHandle handle, f32 dist, as::string walkAnime, as::string runAnime,
                               bool always_walk) {
    WalkDistanceCore(handle, always_walk, walkAnime.c_str(), runAnime.c_str(), dist);
}

/** Lets a character walk straight on over a distance. */
static void WalkDistance(ChrHandle handle, f32 dist) {
    WalkDistanceCore(handle, false, nullptr, nullptr, dist);
}

/** Lets a character walk to a place, in a set time, without turning, with motions of its own. */
static void WalkToMSec_FixDir_Anime(ChrHandle handle, f32 move_msec, math::Vec3 pos, as::string walkAnime,
                                    as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, move_msec, pos, nullptr, false, always_walk, walkAnime.c_str(), runAnime.c_str(), true);
}

/** Lets a character walk to a place, in a set time, without turning. */
static void WalkToMSec_FixDir(ChrHandle handle, f32 move_msec, math::Vec3 pos) {
    WalkMSecCore(handle, move_msec, pos, nullptr, false, false, nullptr, nullptr, true);
}

/** Lets a character walk along the way `rnsPos`, in a set time, in height too, with motions of its own. */
static void WalkToMSec_Height_Anime(ChrHandle handle, f32 move_msec, math::RoundedNonuniformSpline& rnsPos,
                                    as::string walkAnime, as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, move_msec, math::Vec3Static::Zero(), &rnsPos, true, always_walk, walkAnime.c_str(),
                 runAnime.c_str(), false);
}

/** Lets a character walk along the way `rnsPos`, in a set time, in height too. */
static void WalkToMSec_Height(ChrHandle handle, f32 move_msec, math::RoundedNonuniformSpline& rnsPos) {
    WalkMSecCore(handle, move_msec, math::Vec3Static::Zero(), &rnsPos, true, false, nullptr, nullptr, false);
}

/** Lets a character walk to a place, in a set time, in height too, with motions of its own. */
static void WalkToMSec_Height_Anime(ChrHandle handle, f32 move_msec, const math::Vec3& pos,
                                    as::string walkAnime, as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, move_msec, pos, nullptr, true, always_walk, walkAnime.c_str(), runAnime.c_str(), false);
}

/** Lets a character walk to a place, in a set time, in height too. */
static void WalkToMSec_Height(ChrHandle handle, f32 move_msec, const math::Vec3& pos) {
    WalkMSecCore(handle, move_msec, pos, nullptr, true, false, nullptr, nullptr, false);
}

/** Lets a character walk along the way `rnsPos`, in a set time, with motions of its own. */
static void WalkToMSec_Anime(ChrHandle handle, f32 move_msec, math::RoundedNonuniformSpline& rnsPos,
                             as::string walkAnime, as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, move_msec, math::Vec3Static::Zero(), &rnsPos, false, always_walk, walkAnime.c_str(),
                 runAnime.c_str(), false);
}

/** Lets a character walk along the way `rnsPos`, in a set time. */
static void WalkToMSec(ChrHandle handle, f32 move_msec, math::RoundedNonuniformSpline& rnsPos) {
    WalkMSecCore(handle, move_msec, math::Vec3Static::Zero(), &rnsPos, false, false, nullptr, nullptr, false);
}

/** Lets a character walk to a place, in a set time, with motions of its own. */
static void WalkToMSec_Anime(ChrHandle handle, f32 move_msec, math::Vec3 pos, as::string walkAnime,
                             as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, move_msec, pos, nullptr, false, always_walk, walkAnime.c_str(), runAnime.c_str(), false);
}

/** Lets a character walk to a place, in a set time. */
static void WalkToMSec(ChrHandle handle, f32 move_msec, math::Vec3 pos) {
    WalkMSecCore(handle, move_msec, pos, nullptr, false, false, nullptr, nullptr, false);
}

/** Lets a character walk along the way `rnsPos`, in height too, with motions of its own. */
static void WalkTo_Height_Anime(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                                as::string walkAnime, as::string runAnime, bool always_walk) {
    WalkCore(handle, math::Vec3Static::Zero(), &rnsPos, true, always_walk, walkAnime.c_str(),
             runAnime.c_str());
}

/** Lets a character walk along the way `rnsPos`, in height too. */
static void WalkTo_Height(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos) {
    WalkCore(handle, math::Vec3Static::Zero(), &rnsPos, true, false, nullptr, nullptr);
}

/** Lets a character walk to a place, in height too, with motions of its own. */
static void WalkTo_Height_Anime(ChrHandle handle, const math::Vec3& pos, as::string walkAnime,
                                as::string runAnime, bool always_walk) {
    WalkCore(handle, pos, nullptr, true, always_walk, walkAnime.c_str(), runAnime.c_str());
}

/** Lets a character walk to a place, in height too. */
static void WalkTo_Height(ChrHandle handle, const math::Vec3& pos) {
    WalkCore(handle, pos, nullptr, true, false, nullptr, nullptr);
}

/** Lets a character walk along the way `rnsPos`. */
static void WalkTo(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos) {
    WalkCore(handle, math::Vec3Static::Zero(), &rnsPos, false, false, nullptr, nullptr);
}

/** Lets a character walk along the way `rnsPos`, with motions of its own. */
static void WalkTo_Anime(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, as::string walkAnime,
                         as::string runAnime, bool always_walk) {
    WalkCore(handle, math::Vec3Static::Zero(), &rnsPos, false, always_walk, walkAnime.c_str(),
             runAnime.c_str());
}

/** Lets a character walk to a place, with motions of its own. */
static void WalkTo_Anime(ChrHandle handle, const math::Vec3& pos, as::string walkAnime, as::string runAnime,
                         bool always_walk) {
    WalkCore(handle, pos, nullptr, false, always_walk, walkAnime.c_str(), runAnime.c_str());
}

/** Lets a character walk to a place. */
static void WalkTo(ChrHandle handle, const math::Vec3& pos) {
    WalkCore(handle, pos, nullptr, false, false, nullptr, nullptr);
}

/** Lets a character jump to a place, in a set time, and stop there. */
static void JumpToMSec_EventFall(ChrHandle handle, f32 move_msec, const math::Vec3& ePos, f32 _height) {
    JumpCore(handle, move_msec, _height, ePos, JUMP_TYPE_JUMP, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character jump to a place, in a set time, and fall on until it meets the ground. */
static void JumpToMSec_FreeFall(ChrHandle handle, f32 move_msec, const math::Vec3& ePos, f32 _height,
                                bool _safety_abyss) {
    JumpCore(handle, move_msec, _height, ePos, JUMP_TYPE_JUMP, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character jump to a place, in a set time. */
static void JumpToMSec(ChrHandle handle, f32 move_msec, const math::Vec3& ePos, f32 _height) {
    JumpCore(handle, move_msec, _height, ePos, JUMP_TYPE_JUMP, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character fall to a place, the second half of a jump, and stop there. */
static void JumpFallTo_EventFall(ChrHandle handle, math::Vec3& ePos) {
    JumpCore(handle, 0.0f, 0.0f, ePos, JUMP_TYPE_FALL, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character fall to a place, the second half of a jump, and fall on until it meets the ground. */
static void JumpFallTo_FreeFall(ChrHandle handle, math::Vec3& ePos, bool _safety_abyss) {
    JumpCore(handle, 0.0f, 0.0f, ePos, JUMP_TYPE_FALL, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character fall to a place, the second half of a jump. */
static void JumpFallTo(ChrHandle handle, math::Vec3& ePos) {
    JumpCore(handle, 0.0f, 0.0f, ePos, JUMP_TYPE_FALL, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character jump up to a place, the first half of a jump. */
static void JumpUpTo(ChrHandle handle, math::Vec3& ePos) {
    JumpCore(handle, 0.0f, 0.0f, ePos, JUMP_TYPE_UP, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character jump to a place, at a speed, and stop there. */
static void JumpTo_Speed_EventFall(ChrHandle handle, math::Vec3& ePos, f32 _height, f32 speed) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, false, true, speed, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/**
 * Lets a character jump to a place, at a speed, and fall on until it meets the ground, without meeting what
 * `ignore_flag` names. The two flags turn on the limits of the fall: below the height `abyss_y`, or more than
 * `abyss_y_dist` below the start.
 */
// The script declares both flags with the same name, _safety_y_dist_abyss.
static void JumpTo_Speed_FreeFall_SafetyAbyss_ColIgnoreFlag(ChrHandle handle, math::Vec3& ePos, f32 _height,
                                                            f32 speed, bool safety_abyss, bool safety_y_dist_abyss,
                                                            f32 abyss_y_dist, f32 abyss_y, u64 ignore_flag) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, true, safety_abyss, speed, safety_y_dist_abyss, abyss_y_dist,
             abyss_y, ignore_flag);
}

/** Lets a character jump to a place, at a speed, and fall on until it meets the ground. */
static void JumpTo_Speed_FreeFall(ChrHandle handle, math::Vec3& ePos, f32 _height, f32 speed,
                                  bool _safety_abyss) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, true, _safety_abyss, speed, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character jump to a place, at a speed. */
static void JumpTo_Speed(ChrHandle handle, math::Vec3& ePos, f32 _height, f32 speed) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, false, true, speed, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/**
 * Lets a character jump to a place, and fall on until it meets the ground, without meeting what
 * `ignore_flag` names.
 */
static void JumpTo_FreeFallIgnoreFlag(ChrHandle handle, math::Vec3& ePos, f32 _height, bool _safety_abyss,
                                      u64 ignore_flag) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             ignore_flag);
}

/** Lets a character jump to a place, and stop there. */
static void JumpTo_EventFall(ChrHandle handle, math::Vec3& ePos, f32 _height) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character jump to a place, and fall on until it meets the ground. */
static void JumpTo_FreeFall(ChrHandle handle, math::Vec3& ePos, f32 _height, bool _safety_abyss) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character jump to a place, without meeting what `ignore_flag` names. */
static void JumpTo_IgnoreFlag(ChrHandle handle, math::Vec3& ePos, f32 _height, u64 ignore_flag) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, false, true, 0.3f, false, 1000.0f, -1000.0f, ignore_flag);
}

/** Lets a character jump to a place. */
static void JumpTo(ChrHandle handle, math::Vec3& ePos, f32 _height) {
    JumpCore(handle, 0.0f, _height, ePos, JUMP_TYPE_JUMP, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character jump to a place, in a set time, without meeting what `ignore_flag` names. */
static void JumpToMSec_IgnoreFlag(ChrHandle handle, f32 move_msec, const math::Vec3& ePos, f32 _height,
                                  u64 ignore_flag) {
    JumpCore(handle, move_msec, _height, ePos, JUMP_TYPE_JUMP, false, true, 0.3f, false, 1000.0f, -1000.0f, ignore_flag);
}

/** Lets a character jump up to a place, the first half of a jump, in a set time. */
static void JumpUpToMSec(ChrHandle handle, f32 move_msec, const math::Vec3& ePos) {
    JumpCore(handle, move_msec, 0.0f, ePos, JUMP_TYPE_UP, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/**
 * Lets a character jump up to a place, the first half of a jump, in a set time, without meeting what
 * `ignore_flag` names.
 */
static void JumpUpToMSec_IgnoreFlag(ChrHandle handle, f32 move_msec, const math::Vec3& ePos,
                                    u64 ignore_flag) {
    JumpCore(handle, move_msec, 0.0f, ePos, JUMP_TYPE_UP, false, true, 0.3f, false, 1000.0f, -1000.0f, ignore_flag);
}

/** Lets a character fall to a place, the second half of a jump, in a set time. */
static void JumpFallToMSec(ChrHandle handle, f32 move_msec, const math::Vec3& ePos) {
    JumpCore(handle, move_msec, 0.0f, ePos, JUMP_TYPE_FALL, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/**
 * Lets a character fall to a place, the second half of a jump, in a set time, without meeting what
 * `ignore_flag` names.
 */
static void JumpFallToMSec_IgnoreFlag(ChrHandle handle, f32 move_msec, const math::Vec3& ePos,
                                      u64 ignore_flag) {
    JumpCore(handle, move_msec, 0.0f, ePos, JUMP_TYPE_FALL, false, true, 0.3f, false, 1000.0f, -1000.0f, ignore_flag);
}

/**
 * Lets a character fall to a place, the second half of a jump, in a set time, and fall on until it meets the
 * ground.
 */
static void JumpFallToMSec_FreeFall(ChrHandle handle, f32 move_msec, const math::Vec3& ePos,
                                    bool _safety_abyss) {
    JumpCore(handle, move_msec, 0.0f, ePos, JUMP_TYPE_FALL, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/** Lets a character fall to a place, the second half of a jump, in a set time, and stop there. */
static void JumpFallToMSec_EventFall(ChrHandle handle, f32 move_msec, const math::Vec3& ePos) {
    JumpCore(handle, move_msec, 0.0f, ePos, JUMP_TYPE_FALL, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

/**
 * Lets a character fall to a place, the second half of a jump, in a set time, and fall on until it meets the
 * ground, without meeting what `ignore_flag` names.
 */
static void JumpFallToMSec_FreeFallIgnoreFlag(ChrHandle handle, f32 move_msec, const math::Vec3& ePos,
                                              bool _safety_abyss, u64 ignore_flag) {
    JumpCore(handle, move_msec, 0.0f, ePos, JUMP_TYPE_FALL, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             ignore_flag);
}

/**
 * The time a move to the target takes at the character's move speed; 0 when it has none or the native was
 * called again.
 */
static f32 MoveMsec(ChrHandle handle, f32 tx, f32 ty, f32 tz) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return (math::Vec3(tx, ty, tz) - handle->m_Position).Length() / speed * FRAME_TO_MSEC;
}

/** The time a move along x to `tx` takes at the character's move speed; 0 when it has none or in a repeated call. */
static f32 MoveMsecX(ChrHandle handle, f32 tx) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return std::fabs(tx - handle->m_Position.get_x()) / speed * FRAME_TO_MSEC;
}

/** The time a move up or down to `ty` takes at the character's move speed; 0 when it has none or in a repeated call. */
static f32 MoveMsecY(ChrHandle handle, f32 ty) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return std::fabs(ty - handle->m_Position.get_y()) / speed * FRAME_TO_MSEC;
}

/** The time a move along z to `tz` takes at the character's move speed; 0 when it has none or in a repeated call. */
static f32 MoveMsecZ(ChrHandle handle, f32 tz) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return std::fabs(tz - handle->m_Position.get_z()) / speed * FRAME_TO_MSEC;
}

/**
 * The time a move to the target takes at the character's move speed; 0 when it has none or the native was
 * called again.
 */
static f32 MoveMsec(ChrHandle handle, math::Vec3 pos) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return (pos - handle->m_Position).Length() / speed * FRAME_TO_MSEC;
}

/**
 * The time a move to the target in the XZ plane takes at the character's move speed; 0 when it has none or
 * the native was called again.
 */
static f32 MoveMsecXZ(ChrHandle handle, math::Vec3 pos) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return (pos - handle->m_Position).XZ_Length() / speed * FRAME_TO_MSEC;
}

/**
 * The time a move along the spline takes at the character's move speed; 0 when it has none or the native was
 * called again.
 */
static f32 MoveMsec(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return rnsPos.getLength(14) / speed * FRAME_TO_MSEC;
}

/** Moves a character to a place, at its own speed, by the kind of move `type`. */
static void MovePos_Speed(ChrHandle handle, f32 tx, f32 ty, f32 tz, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, MoveMsec(handle, tx, ty, tz), type, ChrHandle(), pow);
}

/** Moves a character to a place, at its own speed, with the timing of a spline. */
static void MovePos_Speed(ChrHandle handle, f32 tx, f32 ty, f32 tz, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, MoveMsec(handle, tx, ty, tz), rns, ChrHandle());
}

/** Moves a character to a place, at its own speed, with the timing of a list of curves. */
static void MovePos_Speed(ChrHandle handle, f32 tx, f32 ty, f32 tz, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, MoveMsec(handle, tx, ty, tz), bezier_array, ChrHandle());
}

/** Moves a character to a place, at its own speed, with the timing of a curve. */
static void MovePos_Speed(ChrHandle handle, f32 tx, f32 ty, f32 tz, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XYZ, handle, nullptr, tx, ty, tz, MoveMsec(handle, tx, ty, tz), bezier, ChrHandle());
}

/** Moves a character to a place, at its own speed, by the kind of move `type`. */
static void MovePos_Speed(ChrHandle handle, const math::Vec3& pos, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsec(handle, pos), type,
                  ChrHandle(), pow);
}

/** Moves a character to a place, at its own speed, with the timing of a spline. */
static void MovePos_Speed(ChrHandle handle, const math::Vec3& pos, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsec(handle, pos), rns,
                    ChrHandle());
}

/** Moves a character to a place, at its own speed, with the timing of a list of curves. */
static void MovePos_Speed(ChrHandle handle, const math::Vec3& pos, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsec(handle, pos),
                        bezier_array, ChrHandle());
}

/** Moves a character to a place, at its own speed, with the timing of a curve. */
static void MovePos_Speed(ChrHandle handle, const math::Vec3& pos, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsec(handle, pos), bezier,
                    ChrHandle());
}

/** Moves a character along the way `rnsPos`, at its own speed, by the kind of move `type`. */
static void MovePos_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XYZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), type, ChrHandle(), pow);
}

/** Moves a character along the way `rnsPos`, at its own speed, with the timing of a spline. */
static void MovePos_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                          math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XYZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), rns, ChrHandle());
}

/** Moves a character along the way `rnsPos`, at its own speed, with the timing of a list of curves. */
static void MovePos_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XYZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), bezier_array, ChrHandle());
}

/** Moves a character along the way `rnsPos`, at its own speed, with the timing of a curve. */
static void MovePos_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                          math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XYZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), bezier, ChrHandle());
}

/** Moves a character to a place, only along x, at its own speed, by the kind of move `type`. */
static void MovePosX_Speed(ChrHandle handle, f32 tx, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_X, handle, nullptr, tx, 0.0f, 0.0f, MoveMsecX(handle, tx), type,
                  ChrHandle(), pow);
}

/** Moves a character to a place, only along x, at its own speed, with the timing of a spline. */
static void MovePosX_Speed(ChrHandle handle, f32 tx, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_X, handle, nullptr, tx, 0.0f, 0.0f, MoveMsecX(handle, tx), rns, ChrHandle());
}

/** Moves a character to a place, only along x, at its own speed, with the timing of a list of curves. */
static void MovePosX_Speed(ChrHandle handle, f32 tx, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_X, handle, nullptr, tx, 0.0f, 0.0f, MoveMsecX(handle, tx), bezier_array, ChrHandle());
}

/** Moves a character to a place, only along x, at its own speed, with the timing of a curve. */
static void MovePosX_Speed(ChrHandle handle, f32 tx, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_X, handle, nullptr, tx, 0.0f, 0.0f, MoveMsecX(handle, tx), bezier, ChrHandle());
}

/** Moves a character to a place, only up or down, at its own speed, by the kind of move `type`. */
static void MovePosY_Speed(ChrHandle handle, f32 ty, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_Y, handle, nullptr, 0.0f, ty, 0.0f, MoveMsecY(handle, ty), type,
                  ChrHandle(), pow);
}

/** Moves a character to a place, only up or down, at its own speed, with the timing of a spline. */
static void MovePosY_Speed(ChrHandle handle, f32 ty, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_Y, handle, nullptr, 0.0f, ty, 0.0f, MoveMsecY(handle, ty), rns, ChrHandle());
}

/** Moves a character to a place, only up or down, at its own speed, with the timing of a list of curves. */
static void MovePosY_Speed(ChrHandle handle, f32 ty, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_Y, handle, nullptr, 0.0f, ty, 0.0f, MoveMsecY(handle, ty), bezier_array, ChrHandle());
}

/** Moves a character to a place, only up or down, at its own speed, with the timing of a curve. */
static void MovePosY_Speed(ChrHandle handle, f32 ty, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_Y, handle, nullptr, 0.0f, ty, 0.0f, MoveMsecY(handle, ty), bezier, ChrHandle());
}

/** Moves a character to a place, only along z, at its own speed, by the kind of move `type`. */
static void MovePosZ_Speed(ChrHandle handle, f32 tz, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_Z, handle, nullptr, 0.0f, 0.0f, tz, MoveMsecZ(handle, tz), type, ChrHandle(),
                  pow);
}

/** Moves a character to a place, only along z, at its own speed, with the timing of a spline. */
static void MovePosZ_Speed(ChrHandle handle, f32 tz, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_Z, handle, nullptr, 0.0f, 0.0f, tz, MoveMsecZ(handle, tz), rns, ChrHandle());
}

/** Moves a character to a place, only along z, at its own speed, with the timing of a list of curves. */
static void MovePosZ_Speed(ChrHandle handle, f32 tz, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_Z, handle, nullptr, 0.0f, 0.0f, tz, MoveMsecZ(handle, tz), bezier_array, ChrHandle());
}

/** Moves a character to a place, only along z, at its own speed, with the timing of a curve. */
static void MovePosZ_Speed(ChrHandle handle, f32 tz, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_Z, handle, nullptr, 0.0f, 0.0f, tz, MoveMsecZ(handle, tz), bezier, ChrHandle());
}

/** Moves a character to a place, in a set time, by the kind of move `type`. */
static void MovePos(ChrHandle handle, const math::Vec3& pos, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, type, ChrHandle(), pow);
}

/** Moves a character to a place, in a set time, with the timing of a spline. */
static void MovePos(ChrHandle handle, const math::Vec3& pos, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, rns, ChrHandle());
}

/** Moves a character to a place, in a set time, with the timing of a list of curves. */
static void MovePos(ChrHandle handle, const math::Vec3& pos, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, bezier_array, ChrHandle());
}

/** Moves a character to a place, in a set time, with the timing of a curve. */
static void MovePos(ChrHandle handle, const math::Vec3& pos, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, bezier, ChrHandle());
}

/** Moves a character to a place from `target`, in a set time, by the kind of move `type`. */
static void MovePos(ChrHandle handle, ChrHandle target, const math::Vec3& pos, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XYZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, type, target, pow);
}

/** Moves a character along the way `rnsPos`, in a set time, by the kind of move `type`. */
static void MovePos(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XYZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, msec, type, ChrHandle(), pow);
}

/** Moves a character along the way `rnsPos`, in a set time, with the timing of a spline. */
static void MovePos(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                    math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XYZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, msec, rns, ChrHandle());
}

/** Moves a character along the way `rnsPos`, in a set time, with the timing of a list of curves. */
static void MovePos(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                    CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XYZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, msec, bezier_array, ChrHandle());
}

/** Moves a character along the way `rnsPos`, in a set time, with the timing of a curve. */
static void MovePos(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                    math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XYZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, msec, bezier, ChrHandle());
}

/** Moves a character to a place, only along x, in a set time, by the kind of move `type`. */
static void MovePosX(ChrHandle handle, f32 tx, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_X, handle, nullptr, tx, 0.0f, 0.0f, msec, type, ChrHandle(), pow);
}

/** Moves a character to a place, only up or down, in a set time, by the kind of move `type`. */
static void MovePosY(ChrHandle handle, f32 ty, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_Y, handle, nullptr, 0.0f, ty, 0.0f, msec, type, ChrHandle(), pow);
}

/** Moves a character to a place, only along x, in a set time, with the timing of a curve. */
static void MovePosX(ChrHandle handle, f32 tx, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_X, handle, nullptr, tx, 0.0f, 0.0f, msec, bezier, ChrHandle());
}

/** Moves a character to a place, only along x, in a set time, with the timing of a list of curves. */
static void MovePosX(ChrHandle handle, f32 tx, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_X, handle, nullptr, tx, 0.0f, 0.0f, msec, bezier_array, ChrHandle());
}

/** Moves a character to a place, only along x, in a set time, with the timing of a spline. */
static void MovePosX(ChrHandle handle, f32 tx, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_X, handle, nullptr, tx, 0.0f, 0.0f, msec, rns, ChrHandle());
}

/** Moves a character to a place, only up or down, in a set time, with the timing of a spline. */
static void MovePosY(ChrHandle handle, f32 ty, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_Y, handle, nullptr, 0.0f, ty, 0.0f, msec, rns, ChrHandle());
}

/** Moves a character to a place, only up or down, in a set time, with the timing of a list of curves. */
static void MovePosY(ChrHandle handle, f32 ty, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_Y, handle, nullptr, 0.0f, ty, 0.0f, msec, bezier_array, ChrHandle());
}

/** Moves a character to a place, only up or down, in a set time, with the timing of a curve. */
static void MovePosY(ChrHandle handle, f32 ty, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_Y, handle, nullptr, 0.0f, ty, 0.0f, msec, bezier, ChrHandle());
}

/** Moves a character to a place, only along z, in a set time, by the kind of move `type`. */
static void MovePosZ(ChrHandle handle, f32 tz, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_Z, handle, nullptr, 0.0f, 0.0f, tz, msec, type, ChrHandle(), pow);
}

/** Moves a character to a place, only along z, in a set time, with the timing of a spline. */
static void MovePosZ(ChrHandle handle, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_Z, handle, nullptr, 0.0f, 0.0f, tz, msec, rns, ChrHandle());
}

/** Moves a character to a place, only along z, in a set time, with the timing of a list of curves. */
static void MovePosZ(ChrHandle handle, f32 tz, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_Z, handle, nullptr, 0.0f, 0.0f, tz, msec, bezier_array, ChrHandle());
}

/** Moves a character to a place, only along z, in a set time, with the timing of a curve. */
static void MovePosZ(ChrHandle handle, f32 tz, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_Z, handle, nullptr, 0.0f, 0.0f, tz, msec, bezier, ChrHandle());
}

/** Moves a character to a place, without a change of height, in a set time, by the kind of move `type`. */
static void MovePosXZ(ChrHandle handle, f32 tx, f32 tz, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XZ, handle, nullptr, tx, 0.0f, tz, msec, type, ChrHandle(), pow);
}

/** Moves a character to a place, without a change of height, in a set time, with the timing of a spline. */
static void MovePosXZ(ChrHandle handle, f32 tx, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XZ, handle, nullptr, tx, 0.0f, tz, msec, rns, ChrHandle());
}

/**
 * Moves a character to a place, without a change of height, in a set time, with the timing of a list of
 * curves.
 */
static void MovePosXZ(ChrHandle handle, f32 tx, f32 tz, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XZ, handle, nullptr, tx, 0.0f, tz, msec, bezier_array, ChrHandle());
}

/** Moves a character to a place, without a change of height, in a set time, with the timing of a curve. */
static void MovePosXZ(ChrHandle handle, f32 tx, f32 tz, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XZ, handle, nullptr, tx, 0.0f, tz, msec, bezier, ChrHandle());
}

/** Moves a character to a place, without a change of height, in a set time, by the kind of move `type`. */
static void MovePosXZ(ChrHandle handle, const math::Vec3& pos, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, type,
                  ChrHandle(), pow);
}

/** Moves a character to a place, without a change of height, in a set time, with the timing of a spline. */
static void MovePosXZ(ChrHandle handle, const math::Vec3& pos, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, rns, ChrHandle());
}

/**
 * Moves a character to a place, without a change of height, in a set time, with the timing of a list of
 * curves.
 */
static void MovePosXZ(ChrHandle handle, const math::Vec3& pos, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, bezier_array, ChrHandle());
}

/** Moves a character to a place, without a change of height, in a set time, with the timing of a curve. */
static void MovePosXZ(ChrHandle handle, const math::Vec3& pos, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), msec, bezier, ChrHandle());
}

/**
 * Moves a character along the way `rnsPos`, without a change of height, in a set time, by the kind of move
 * `type`.
 */
static void MovePosXZ(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, msec, type, ChrHandle(), pow);
}

/**
 * Moves a character along the way `rnsPos`, without a change of height, in a set time, with the timing of a
 * spline.
 */
static void MovePosXZ(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                      math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, msec, rns, ChrHandle());
}

/**
 * Moves a character along the way `rnsPos`, without a change of height, in a set time, with the timing of a
 * list of curves.
 */
static void MovePosXZ(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                      CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, msec, bezier_array, ChrHandle());
}

/**
 * Moves a character along the way `rnsPos`, without a change of height, in a set time, with the timing of a
 * curve.
 */
static void MovePosXZ(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                      math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, msec, bezier, ChrHandle());
}

/** Moves a character to a place, without a change of height, at its own speed, by the kind of move `type`. */
static void MovePosXZ_Speed(ChrHandle handle, f32 tx, f32 tz, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XZ, handle, nullptr, tx, 0.0f, tz, MoveMsecXZ(handle, math::Vec3(tx, 0.0f, tz)),
                  type, ChrHandle(),
                  pow);
}

/**
 * Moves a character to a place, without a change of height, at its own speed, with the timing of a spline.
 */
static void MovePosXZ_Speed(ChrHandle handle, f32 tx, f32 tz, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XZ, handle, nullptr, tx, 0.0f, tz, MoveMsecXZ(handle, math::Vec3(tx, 0.0f, tz)), rns,
                    ChrHandle());
}

/**
 * Moves a character to a place, without a change of height, at its own speed, with the timing of a list of
 * curves.
 */
static void MovePosXZ_Speed(ChrHandle handle, f32 tx, f32 tz, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XZ, handle, nullptr, tx, 0.0f, tz, MoveMsecXZ(handle, math::Vec3(tx, 0.0f, tz)),
                        bezier_array, ChrHandle());
}

/** Moves a character to a place, without a change of height, at its own speed, with the timing of a curve. */
static void MovePosXZ_Speed(ChrHandle handle, f32 tx, f32 tz, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XZ, handle, nullptr, tx, 0.0f, tz, MoveMsecXZ(handle, math::Vec3(tx, 0.0f, tz)), bezier,
                    ChrHandle());
}

/** Moves a character to a place, without a change of height, at its own speed, by the kind of move `type`. */
static void MovePosXZ_Speed(ChrHandle handle, const math::Vec3& pos, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(),
                  MoveMsecXZ(handle, pos), type,
                  ChrHandle(), pow);
}

/**
 * Moves a character to a place, without a change of height, at its own speed, with the timing of a spline.
 */
static void MovePosXZ_Speed(ChrHandle handle, const math::Vec3& pos, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsecXZ(handle, pos), rns,
                    ChrHandle());
}

/**
 * Moves a character to a place, without a change of height, at its own speed, with the timing of a list of
 * curves.
 */
static void MovePosXZ_Speed(ChrHandle handle, const math::Vec3& pos, CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsecXZ(handle, pos),
                        bezier_array, ChrHandle());
}

/** Moves a character to a place, without a change of height, at its own speed, with the timing of a curve. */
static void MovePosXZ_Speed(ChrHandle handle, const math::Vec3& pos, math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XZ, handle, nullptr, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsecXZ(handle, pos), bezier,
                    ChrHandle());
}

/**
 * Moves a character along the way `rnsPos`, without a change of height, at its own speed, by the kind of
 * move `type`.
 */
static void MovePosXZ_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, s32 type, f32 pow) {
    MovePosByType(MOVE_POS_XZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), type,
                  ChrHandle(), pow);
}

/**
 * Moves a character along the way `rnsPos`, without a change of height, at its own speed, with the timing of
 * a spline.
 */
static void MovePosXZ_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                            math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(MOVE_POS_XZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), rns, ChrHandle());
}

/**
 * Moves a character along the way `rnsPos`, without a change of height, at its own speed, with the timing of
 * a list of curves.
 */
static void MovePosXZ_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                            CScriptArray& bezier_array) {
    MovePosByEasingList(MOVE_POS_XZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), bezier_array, ChrHandle());
}

/**
 * Moves a character along the way `rnsPos`, without a change of height, at its own speed, with the timing of
 * a curve.
 */
static void MovePosXZ_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                            math::bezier::EasingParam& bezier) {
    MovePosByEasing(MOVE_POS_XZ, handle, &rnsPos, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), bezier, ChrHandle());
}

/** VerticalJumpParam::m_Type: what decides how long the jump takes. Names invented. */
enum VerticalJumpType {
    VERTICAL_JUMP_SPEED = 0,  // its speed
    VERTICAL_JUMP_TIME = 1,   // a set time
};

/**
 * The state of a vertical jump (the VerticalJumpTo natives): where it goes, how high, and the easing curves
 * of its rise and fall. The natives keep it as the context's owned work memory (size 0x210) and
 * VerticalJump_core runs it.
 */
class VerticalJumpParam : public as::Context::WorkMemoryBase {
public:
    // FAKE: noinline: the game calls it out of line, and clang would inline it.
    __attribute__((noinline)) VerticalJumpParam() {}
    // Declared, so that the abort handler's parameters are copied into the std::function, not moved.
    ~VerticalJumpParam() {}

    /**
     * Starts a jump of `handle` to `endPos`: at the speed `move` (VERTICAL_JUMP_SPEED) or in `move` milliseconds
     * (VERTICAL_JUMP_TIME). The form curves ease out on the way up and in on the way down, as do the move curves.
     */
    void set(ChrHandle handle, s32 type, const math::Vec3& endPos, f32 move, f32 startAdjustBaseY,
             f32 endAdjustBaseY, f32 heightLimitMin, f32 heightLimitMax, f32 heightRate, s32 startFormCurveType,
             s32 endFormCurveType, s32 startMoveCurveType, s32 endMoveCurveType);

    math::Vec3 getEndPos() const { return m_EndPos; }
    math::Vec3 getControlPos() const { return m_ControlPos; }
    math::Vec3 getStartPos() const { return m_StartPos; }
    math::Vec3 getTopPos() const { return m_TopPos; }
    math::Vec3 getEndTopPos() const { return m_EndTopPos; }

    Chr* m_Chr;                            // 0x08
    math::Vec3 m_EndPos;                   // 0x10
    f32 m_StartAdjustBaseY;                // 0x20
    f32 m_EndAdjustBaseY;                  // 0x24
    s32 m_Type;                            // 0x28: VERTICAL_JUMP_*
    f32 m_Move;                            // 0x2c: the speed, or the time in milliseconds
    f32 m_HeightLimitMin;                  // 0x30
    f32 m_HeightLimitMax;                  // 0x34
    f32 m_HeightRate;                      // 0x38
    math::bezier::EasingParam m_StartForm; // 0x40
    math::bezier::EasingParam m_EndForm;   // 0x78
    math::bezier::EasingParam m_StartMove; // 0xb0
    math::bezier::EasingParam m_EndMove;   // 0xe8
    // The rates VerticalJump_core works out for the rise and the fall.
    f32 m_StartRate;                       // 0x120
    f32 m_EndRate;                         // 0x124
    f32 m_Speed;                           // 0x128
    math::Vec3 m_ControlPos;               // 0x130: the control point between the tops
    // What VerticalJump_core saves of the character's state before the jump and restores after.
    bool m_SavedState;                     // 0x140
    math::Vec3 m_StartPos;                 // 0x150
    math::Vec3 m_TopPos;                   // 0x160
    math::Vec3 m_EndTopPos;                // 0x170
    math::RoundedNonuniformSpline m_RisePath;  // 0x180
    math::RoundedNonuniformSpline m_FallPath;  // 0x198
    math::bezier::EasingParam m_HeightCurve;   // 0x1b0
    f32 m_RiseDist;                        // 0x1e8
    f32 m_FallDist;                        // 0x1ec
    f32 m_RiseTime;                        // 0x1f0
    f32 m_FallTime;                        // 0x1f4
    f32 m_HalfRiseTime;                    // 0x1f8
    f32 m_HalfFallTime;                    // 0x1fc
    f32 m_Elapsed;                         // 0x200
    bool m_IsFalling;                      // 0x204
    bool m_FallStarted;                    // 0x205
    // The rest of the 0x210 bytes is padding.
};
static_assert(sizeof(VerticalJumpParam) == 0x210, "VerticalJumpParam size");

/** Fills in the settings of a jump that goes straight up or down. */
// FAKE: noinline: the game calls it out of line, and clang would inline it.
__attribute__((noinline)) void VerticalJumpParam::set(ChrHandle handle, s32 type, const math::Vec3& endPos, f32 move, f32 startAdjustBaseY,
                                                      f32 endAdjustBaseY, f32 heightLimitMin, f32 heightLimitMax, f32 heightRate,
                                                      s32 startFormCurveType, s32 endFormCurveType, s32 startMoveCurveType,
                                                      s32 endMoveCurveType) {
    Chr* chr = handle.get();
    m_Move = move;
    m_Chr = chr;
    m_Type = type;
    m_EndPos.set_x(endPos.get_x());
    m_EndPos.set_y(endPos.get_y());
    m_EndPos.set_z(endPos.get_z());
    m_StartAdjustBaseY = startAdjustBaseY;
    m_EndAdjustBaseY = endAdjustBaseY;
    m_HeightLimitMin = heightLimitMin;
    m_HeightLimitMax = heightLimitMax;
    m_HeightRate = heightRate;
    m_StartForm.SetParam(startFormCurveType, math::bezier::EaseType_EaseOut);
    m_EndForm.SetParam(endFormCurveType, math::bezier::EaseType_EaseIn);
    m_StartMove.SetParam(startMoveCurveType, math::bezier::EaseType_EaseOut);
    m_EndMove.SetParam(endMoveCurveType, math::bezier::EaseType_EaseIn);
    m_HeightCurve.SetParam(math::bezier::CurveType_Linear, math::bezier::EaseType_Custom);
}

/** A number held between 0 and 1. */
static inline f32 Clamp01(f32 v) {
    if (v < 0.0f) {
        return 0.0f;
    }
    if (v > 1.0f) {
        return 1.0f;
    }
    return v;
}

/** Whether two places differ. */
static inline bool NotEqual(const math::Vec3& a, const math::Vec3& b) {
    return a.get_x() != b.get_x() || a.get_y() != b.get_y() || a.get_z() != b.get_z();
}

/** Whether two positions differ. */
// FAKE: every component is compared before the results are combined, for the two end nodes picked between
// locals; NotEqual moves the choice of the node to the end of the function.
static inline bool NotEqualAll(const math::Vec3& a, const math::Vec3& b) {
    const bool x = a.get_x() != b.get_x();
    const bool y = a.get_y() != b.get_y();
    const bool z = a.get_z() != b.get_z();
    return x || y || z;
}

/** Adds the nodes of the jump's two paths, the rise and the fall. */
static inline void AddPathNodes(VerticalJumpParam& param) {
    // The straight parts of the two paths: the rise below the tops, and the fall.
    math::Vec3 pos;
    math::Vec3 fallStart = param.getStartPos().XZ() + math::Vec3Static::UnitY() * param.getEndPos().get_y();
    math::Vec3 fallTop = param.getTopPos();
    math::Vec3 riseEnd = param.getEndPos().XZ() + math::Vec3Static::UnitY() * param.getStartPos().get_y();
    math::Vec3 riseTop = param.getEndTopPos();
    math::RoundedNonuniformSpline& risePath = param.m_RisePath;
    math::RoundedNonuniformSpline& fallPath = param.m_FallPath;

    {
        const math::Vec3* node = &param.m_StartPos;
        if (NotEqual(param.getStartPos(), param.m_TopPos)) {
            pos = param.getStartPos() * 1.0f + param.getTopPos() * 0.0f;
            node = &pos;
        }
        risePath.addNode(*node);
    }
    {
        const math::Vec3* node = &fallStart;
        if (NotEqualAll(fallStart, fallTop)) {
            pos = fallStart * 1.0f + fallTop * 0.0f;
            node = &pos;
        }
        fallPath.addNode(*node);
    }
    if (NotEqual(param.getStartPos(), param.m_TopPos)) {
        pos = param.getStartPos() * 0.5f + param.getTopPos() * 0.5f;
        risePath.addNode(pos);
    }
    if (NotEqual(fallStart, fallTop)) {
        pos = fallStart * 0.5f + fallTop * 0.5f;
        fallPath.addNode(pos);
    }
    if (NotEqual(param.getStartPos(), param.m_TopPos)) {
        pos = param.getStartPos() * 0.0f + param.getTopPos() * 1.0f;
        risePath.addNode(pos);
    }
    if (NotEqual(fallStart, fallTop)) {
        pos = fallStart * 0.0f + fallTop * 1.0f;
        fallPath.addNode(pos);
    }

    for (s32 i = 1; i < 10; ++i) {
        f32 t = static_cast<f32>(i);
        f32 h = math::bezier::Evaluate<float>(t, 9.0f, param.m_HeightCurve);
        f32 f1 = math::bezier::Evaluate<float>(t, 9.0f, param.m_StartForm);
        pos = math::Vec3(param.getTopPos().get_x() * (1.0f - h) + param.getControlPos().get_x() * h,
                         param.getTopPos().get_y() * (1.0f - f1) + param.getControlPos().get_y() * f1,
                         param.getTopPos().get_z() * (1.0f - h) + param.getControlPos().get_z() * h);
        risePath.addNode(pos);
        f32 f2 = 1.0f - math::bezier::Evaluate<float>(9.0f - t, 9.0f, param.m_EndForm);
        pos = math::Vec3(param.getTopPos().get_x() * (1.0f - h) + param.getControlPos().get_x() * h,
                         param.getTopPos().get_y() * (1.0f - f2) + param.getControlPos().get_y() * f2,
                         param.getTopPos().get_z() * (1.0f - h) + param.getControlPos().get_z() * h);
        fallPath.addNode(pos);
    }
    for (s32 i = 1; i < 9; ++i) {
        f32 t = static_cast<f32>(i);
        f32 h = math::bezier::Evaluate<float>(t, 9.0f, param.m_HeightCurve);
        f32 f1 = 1.0f - math::bezier::Evaluate<float>(9.0f - t, 9.0f, param.m_StartForm);
        pos = math::Vec3(param.getControlPos().get_x() * (1.0f - h) + param.getEndTopPos().get_x() * h,
                         param.getControlPos().get_y() * (1.0f - f1) + param.getEndTopPos().get_y() * f1,
                         param.getControlPos().get_z() * (1.0f - h) + param.getEndTopPos().get_z() * h);
        risePath.addNode(pos);
        f32 f2 = math::bezier::Evaluate<float>(t, 9.0f, param.m_EndForm);
        pos = math::Vec3(param.getControlPos().get_x() * (1.0f - h) + param.getEndTopPos().get_x() * h,
                         param.getControlPos().get_y() * (1.0f - f2) + param.getEndTopPos().get_y() * f2,
                         param.getControlPos().get_z() * (1.0f - h) + param.getEndTopPos().get_z() * h);
        fallPath.addNode(pos);
    }

    {
        const math::Vec3* node = &riseEnd;
        if (NotEqualAll(riseTop, riseEnd)) {
            pos = riseTop * 1.0f + riseEnd * 0.0f;
            node = &pos;
        }
        risePath.addNode(*node);
    }
    {
        const math::Vec3* node = &param.m_EndPos;
        if (NotEqual(param.getEndTopPos(), param.m_EndPos)) {
            pos = param.getEndTopPos() * 1.0f + param.getEndPos() * 0.0f;
            node = &pos;
        }
        fallPath.addNode(*node);
    }
    if (NotEqual(riseTop, riseEnd)) {
        pos = riseTop * 0.5f + riseEnd * 0.5f;
        risePath.addNode(pos);
    }
    if (NotEqual(param.getEndTopPos(), param.m_EndPos)) {
        pos = param.getEndTopPos() * 0.5f + param.getEndPos() * 0.5f;
        fallPath.addNode(pos);
    }
    if (NotEqual(riseTop, riseEnd)) {
        pos = riseTop * 0.0f + riseEnd * 1.0f;
        risePath.addNode(pos);
    }
    if (NotEqual(param.getEndTopPos(), param.m_EndPos)) {
        pos = param.getEndTopPos() * 0.0f + param.getEndPos() * 1.0f;
        fallPath.addNode(pos);
    }
}

static inline math::Vec3 GetPosition(const Chr* chr);

// FAKE: a helper of this project; the game's own name is not known. It is defined in src/as/context_work.cpp.
namespace as {
void SetAbortHandler(Context* context, const std::function<void()>& handler);
}

/** One step of a jump whose height and way follow curves of their own. */
HIDDEN void VerticalJump_core(VerticalJumpParam& param) {
    Chr* chr = param.m_Chr;
    if (as::Context::running()->isFirstCall()) {
        param.m_SavedState = chr->isCheckToHitMapLower();
        chr->setCheckToHitMapLower(false);
        as::Context* context = as::Context::current();
        as::SetAbortHandler(context, [chr, param]() {
            if (param.m_SavedState) {
                chr->setCheckToHitMapLower(true);
            }
        });
        param.m_StartPos = GetPosition(chr);
        if (param.m_EndPos == JUMP_STAY_POS) {
            param.m_EndPos = param.m_StartPos;
        }
        f32 dist = (param.m_EndPos - param.m_StartPos).XZ_Length();
        if (dist > 0.0f) {
            chr->m_Dir = math::AngleABf(param.m_StartPos, param.m_EndPos);
        }
        if (param.m_HeightLimitMin >= 0.0f && param.m_HeightLimitMax >= 0.0f &&
            param.m_HeightLimitMin > param.m_HeightLimitMax) {
            std::swap(param.m_HeightLimitMax, param.m_HeightLimitMin);
        }
        f32 maxH = param.m_HeightLimitMax;
        f32 minH = param.m_HeightLimitMin;
        f32 halfDist = dist * 0.5f;
        f32 jumpH = halfDist * param.m_HeightRate;
        if (maxH >= 0.0f && jumpH > maxH) {
            jumpH = maxH;
        }
        f32 startTopY = param.getStartPos().get_y() + (param.m_StartAdjustBaseY <= 0.0f ? 0.0f : param.m_StartAdjustBaseY);
        f32 endTopY = param.getEndPos().get_y() + (param.m_EndAdjustBaseY <= 0.0f ? 0.0f : param.m_EndAdjustBaseY);
        f32 topY = startTopY > endTopY ? startTopY : endTopY;
        if (minH >= 0.0f && jumpH < minH) {
            topY = (minH - jumpH) + topY;
        }
        param.m_TopPos = param.getStartPos().XZ() + math::Vec3Static::UnitY() * topY;
        param.m_EndTopPos = param.m_EndPos.XZ() + math::Vec3Static::UnitY() * topY;
        param.m_ControlPos = (param.m_TopPos + param.m_EndTopPos) / 2.0f + math::Vec3Static::UnitY() * jumpH;

        f32 riseDy = param.getControlPos().get_y() - param.getStartPos().get_y();
        f32 fallDy = param.getControlPos().get_y() - param.getEndPos().get_y();
        math::bezier::EasingParam ease(math::bezier::CurveType_Circular, math::bezier::EaseType_EaseOut);
        f32 rate = 0.0f;
        if (riseDy > 0.0f) {
            f32 t = std::min(halfDist / riseDy * 0.5f, 1.0f);
            rate = 1.0f - math::bezier::Evaluate<float>(t, 1.0f, ease);
        }
        param.m_StartRate = rate;
        rate = 0.0f;
        if (fallDy > 0.0f) {
            f32 t = std::min(halfDist / fallDy * 0.5f, 1.0f);
            rate = 1.0f - math::bezier::Evaluate<float>(t, 1.0f, ease);
        }
        param.m_EndRate = rate;
        f32 avg = param.m_StartRate * 0.5f + param.m_EndRate * 0.5f;
        param.m_StartRate = avg;
        param.m_EndRate = avg;

        AddPathNodes(param);
        param.m_RisePath.build();
        param.m_FallPath.build();
        param.m_RiseDist = param.m_RisePath.getDistance();
        param.m_FallDist = param.m_FallPath.getDistance();

        s32 type = param.m_Type;
        f32 move = param.m_Move;
        bool byTime = false;
        if (type == VERTICAL_JUMP_TIME) {
            if (move <= 0.0f) {
                param.m_Speed = 0.3f;
            } else {
                param.m_Speed = (param.m_RiseDist * 0.5f + param.m_FallDist * 0.5f) / (move / FRAME_TO_MSEC);
                byTime = true;
            }
        } else if (move <= 0.0f) {
            param.m_Speed = 0.3f;
        } else {
            param.m_Speed = move;
        }
        if (!byTime) {
            // A quarter of the way along each half.
            f32 riseUp = std::sqrt(riseDy * 0.25f);
            f32 rd = math::Vec3(halfDist * 0.25f, riseUp, 0.0f).Length();
            f32 fallUp = std::sqrt(fallDy * 0.25f);
            f32 fd = math::Vec3(halfDist * 0.25f, fallUp, 0.0f).Length();
            f32 sum = rd + fd;
            if (sum > 0.0f) {
                f32 s1 = rd <= 0.0f ? 0.0f : param.m_RiseDist * 0.5f * 0.25f / rd;
                f32 s2 = fd <= 0.0f ? 0.0f : param.m_FallDist * 0.5f * 0.25f / fd;
                f32 w = rd / sum;
                param.m_Speed *= s1 * w + (1.0f - w) * s2;
            }
        }

        f32 speedMs = (param.m_Speed * 60.0f) / 1000.0f;
        if (param.m_StartRate < 0.0f) {
            param.m_StartRate = 0.0f;
        } else if (param.m_StartRate > 1.0f) {
            param.m_StartRate = 1.0f;
        }
        if (param.m_EndRate < 0.0f) {
            param.m_EndRate = 0.0f;
        } else if (param.m_EndRate > 1.0f) {
            param.m_EndRate = 1.0f;
        }
        param.m_Elapsed = 0.0f;
        param.m_IsFalling = false;
        param.m_FallStarted = false;
        param.m_RiseTime = param.m_RiseDist / speedMs;
        param.m_FallTime = param.m_FallDist / speedMs;
        param.m_HalfRiseTime = param.m_RiseTime * 0.5f;
        param.m_HalfFallTime = param.m_FallTime * 0.5f;
        ChangeJumpAnime(chr, "ジャンプ");
        chr->playJumpSE();
    }

    as::Context::current();
    param.m_Elapsed += sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate * FRAME_TO_MSEC;
    math::Vec3 pos;
    if (!param.m_IsFalling) {
        param.m_IsFalling = !(param.m_Elapsed < param.m_HalfRiseTime);
        if (param.m_IsFalling) {
            goto fall;
        }
        f32 rate = math::bezier::Evaluate<float>(param.m_Elapsed, param.m_HalfRiseTime, param.m_StartMove) *
                   param.m_StartRate;
        rate += math::bezier::Evaluate<float>(param.m_Elapsed, param.m_HalfRiseTime, param.m_HeightCurve) *
                (1.0f - param.m_StartRate);
        rate *= 0.5f;
        pos = param.m_RisePath.getPosition(rate);
    } else {
    fall:
        if (!param.m_FallStarted) {
            param.m_FallStarted = true;
            param.m_Elapsed = (param.m_Elapsed * param.m_HalfFallTime) / param.m_HalfRiseTime;
            ChangeJumpAnime(chr, "ジャンプ下り");
        }
        if (param.m_Elapsed > param.m_FallTime) {
            param.m_Elapsed = param.m_FallTime;
        }
        f32 rate = math::bezier::Evaluate<float>(param.m_Elapsed - param.m_HalfFallTime,
                                                 param.m_FallTime - param.m_HalfFallTime, param.m_EndMove) *
                   param.m_EndRate;
        rate += math::bezier::Evaluate<float>(param.m_Elapsed - param.m_HalfFallTime,
                                              param.m_FallTime - param.m_HalfFallTime, param.m_HeightCurve) *
                (1.0f - param.m_EndRate);
        rate = rate * 0.5f + 0.5f;
        pos = param.m_FallPath.getPosition(rate);
    }
    chr->m_Position = pos;
    if (param.m_Elapsed < param.m_FallTime) {
        as::Context::running()->wait();
        return;
    }
    ChangeJumpAnime(chr, "静止");
    chr->playLanding(true);
    if (param.m_SavedState) {
        chr->setCheckToHitMapLower(true);
    }
    as::Context::current()->end(as::NATIVE_SUSPEND);
}

/**
 * On a native's first call: the context's work memory becomes a new jump to `endPos` of the kind `type`
 * (VERTICAL_JUMP_*) with the curves and limits given.
 */
// FAKE: always_inline: the game has it inlined, and clang would keep a call.
static __attribute__((always_inline)) inline void StartVerticalJump(const ChrHandle& handle, s32 type, const math::Vec3& endPos, f32 move, f32 startAdjustBaseY,
                                                                    f32 endAdjustBaseY, f32 heightLimitMin, f32 heightLimitMax, f32 heightRate,
                                                                    s32 startFormCurveType, s32 endFormCurveType, s32 startMoveCurveType,
                                                                    s32 endMoveCurveType) {
    if (!as::Context::running()->isFirstCall()) {
        return;
    }
    as::Context* context = as::Context::current();
    if (context->m_Owned != nullptr) {
        context->m_Owned->~WorkMemoryBase();
        as::PoolFree(context->m_Owned);
        context->m_Owned = nullptr;
    }
    VerticalJumpParam* param = new (as::PoolAlloc(sizeof(VerticalJumpParam))) VerticalJumpParam();
    context->m_Owned = param;
    static_cast<VerticalJumpParam*>(as::Context::running()->m_Owned)
        ->set(handle, type, endPos, move, startAdjustBaseY, endAdjustBaseY, heightLimitMin, heightLimitMax, heightRate,
              startFormCurveType, endFormCurveType, startMoveCurveType, endMoveCurveType);
}

/** Lets a character jump at a speed, on a way that follows curves. */
HIDDEN void VerticalJumpTo(ChrHandle handle, f32 speed, const math::Vec3& endPos, f32 adjustBaseY,
                           f32 heightLimitMin, f32 heightLimitMax, s32 formCurveType, s32 moveCurveType) {
    StartVerticalJump(handle, VERTICAL_JUMP_SPEED, endPos, speed, adjustBaseY, adjustBaseY, heightLimitMin, heightLimitMax, 1.0f,
                      formCurveType, formCurveType, moveCurveType, moveCurveType);
    VerticalJump_core(*static_cast<VerticalJumpParam*>(as::Context::running()->m_Owned));
}

/**
 * Lets a character jump at a speed, on a way that follows curves, with a base height and curves for the start and
 * the end each and a factor for the height.
 */
HIDDEN void VerticalJumpToEx(ChrHandle handle, f32 speed, const math::Vec3& endPos, f32 startAdjustBaseY,
                             f32 endAdjustBaseY, f32 heightLimitMin, f32 heightLimitMax, f32 heightRate,
                             s32 startFormCurveType, s32 endFormCurveType, s32 startMoveCurveType,
                             s32 endMoveCurveType) {
    StartVerticalJump(handle, VERTICAL_JUMP_SPEED, endPos, speed, startAdjustBaseY, endAdjustBaseY, heightLimitMin, heightLimitMax,
                      heightRate, startFormCurveType, endFormCurveType, startMoveCurveType, endMoveCurveType);
    VerticalJump_core(*static_cast<VerticalJumpParam*>(as::Context::running()->m_Owned));
}

/** Lets a character jump in a set time, on a way that follows curves. */
HIDDEN void VerticalJumpToMSec(ChrHandle handle, f32 msec, const math::Vec3& endPos, f32 adjustBaseY,
                               f32 heightLimitMin, f32 heightLimitMax, s32 formCurveType, s32 moveCurveType) {
    StartVerticalJump(handle, VERTICAL_JUMP_TIME, endPos, msec, adjustBaseY, adjustBaseY, heightLimitMin, heightLimitMax, 1.0f,
                      formCurveType, formCurveType, moveCurveType, moveCurveType);
    VerticalJump_core(*static_cast<VerticalJumpParam*>(as::Context::running()->m_Owned));
}

/**
 * Lets a character jump in a set time, on a way that follows curves, with a base height and curves for the start
 * and the end each and a factor for the height.
 */
HIDDEN void VerticalJumpToMSecEx(ChrHandle handle, f32 msec, const math::Vec3& endPos, f32 startAdjustBaseY,
                                 f32 endAdjustBaseY, f32 heightLimitMin, f32 heightLimitMax, f32 heightRate,
                                 s32 startFormCurveType, s32 endFormCurveType, s32 startMoveCurveType,
                                 s32 endMoveCurveType) {
    StartVerticalJump(handle, VERTICAL_JUMP_TIME, endPos, msec, startAdjustBaseY, endAdjustBaseY, heightLimitMin, heightLimitMax,
                      heightRate, startFormCurveType, endFormCurveType, startMoveCurveType, endMoveCurveType);
    VerticalJump_core(*static_cast<VerticalJumpParam*>(as::Context::running()->m_Owned));
}

/** Shows a character's motion at the start of a jump. */
HIDDEN void JumpSubFirst(ChrHandle handle) {
    Chr* chr = handle.get();
    ChangeJumpAnime(chr, "ジャンプ");
    chr->playJumpSE();
    as::Context::current()->done();
}

/** Shows a character's motion from the top of a jump on. */
HIDDEN void JumpSubTop(ChrHandle handle) {
    ChangeJumpAnime(handle.get(), "ジャンプ下り");
    as::Context::current()->done();
}

/** Shows a character's motion after the landing. */
HIDDEN void JumpSubLanding(ChrHandle handle) {
    Chr* chr = handle.get();
    ChangeJumpAnime(chr, "静止");
    chr->playLanding(true);
    as::Context::current()->done();
}

/** A character's place. */
static inline math::Vec3 GetPosition(const Chr* chr) {
    math::Vec3 pos;
    pos = chr->m_Position;
    return pos;
}

/** Sets a character's place. */
static inline void SetPosition(Chr* chr, const math::Vec3& pos) {
    chr->m_Position = pos;
}

/**
 * A flight of the character to `tpos` at the speed `spd` (or over `ms` milliseconds when the speed is 0),
 * along the direction to it unless `fixedDir`, walking or running ("歩き", "走り") by the character's speeds,
 * with a lift of `mode` and a sideways swing of `slide` at the height of a half sine over the flight, `type`
 * the interpolation of the move. Called once a frame until it is there; the first call keeps the direction
 * in the native work.
 */
// FAKE: noinline, so that it stays a call, as in the game.
__attribute__((noinline)) HIDDEN void _FlyPos(const ChrHandle& handle, const math::Vec3& tpos, f32 spd, f32 ms, bool fixedDir, f32 mode,
                                              f32 slide, s32 type, bool syncAnime) {
    Chr* chr = handle.get();
    // FAKE: keeps the compiler from dropping the argument; the game never reads it either.
    FAKE_USE_VOLATILE(syncAnime);
    wld::chr::Flight& fly = chr->m_Flight;
    if (as::Context::running()->isFirstCall()) {
        fly.start = chr->m_Position;
        math::Vec3 start = fly.start;
        f32 dir = math::AngleABf(start, tpos);
        fly.dir = dir;
        as::Context::current()->m_NativeWork.setFloat(dir);
        f32 dist = math::Vec3Static::Distance(start, tpos);
        bool stop = true;
        if (dist != 0.0f) {
            fly.distance = std::max(dist, 1.0f);
            f32 msFrames = ms / FRAME_TO_MSEC;
            f32 byDistance = dist / spd;
            fly.duration = ms != 0.0f ? msFrames : byDistance;
            fly.speed = ms != 0.0f ? dist / msFrames : spd;
            stop = fly.duration == 0.0f;
        }
        if (stop) {
            as::Context::current()->done();
            return;
        }
        fly.elapsed = 0.0f;
    }
    math::Vec3 pos = GetPosition(chr);
    f32 posX = pos.get_x();
    f32 posY = pos.get_y();
    f32 posZ = pos.get_z();
    f32 dir = as::Context::current()->m_NativeWork.getFloat();
    f32 moveSpeed = chr->m_MoveSpeed;
    if (!(chr->m_RunSpeed <= moveSpeed)) {
        if (chr->m_ModelLoads.hasAnime("歩き", chr->m_ModelLoads.m_ModelStyle, true)) {
            chr->changeAnime("歩き", 0, 0.0f, false, false);
        }
    } else {
        if (chr->m_ModelLoads.hasAnime("走り", chr->m_ModelLoads.m_ModelStyle, true)) {
            chr->changeAnime("走り", 0, 0.0f, false, false);
        }
    }
    f32 frames = chr->m_Owner->m_Clock->m_Frames;
    f32 toRad = nn::util::detail::FloatPi / nn::util::detail::FloatDegree180;
    while (frames > 0.0f) {
        math::Vec3 prev(posX, posY, posZ);
        f32 step = std::fmin(frames, 1.0f);
        fly.elapsed = fly.elapsed + step;
        f32 x = ::intplGetValue(type, fly.start.get_x(), tpos.get_x(), fly.elapsed, fly.duration);
        f32 y = ::intplGetValue(type, fly.start.get_y(), tpos.get_y(), fly.elapsed, fly.duration);
        f32 z = ::intplGetValue(type, fly.start.get_z(), tpos.get_z(), fly.elapsed, fly.duration);
        if (fly.elapsed >= fly.duration) {
            SetPosition(chr, math::Vec3(x, y, z));
            bool quickNext = as::Context::current()->m_NativeWork2.refBool();
            as::Context* context = as::Context::current();
            if (!quickNext) {
                context->end(as::NATIVE_SUSPEND);
            } else {
                context->done();
            }
            return;
        }
        f32 angle = fly.elapsed / fly.duration * 180.0f;
        f32 swing = nn::util::SinEst(toRad * angle);
        frames -= step;
        f32 lift = 0.0f;
        if (mode != 0.0f) {
            if (mode < 0.0f) {
                lift = swing * mode;
            } else if (mode > 0.0f) {
                lift = swing * mode;
            }
        }
        f32 side = slide == 0.0f ? 0.0f : swing * slide;
        f32 cosDir = nn::util::CosEst(dir * toRad);
        f32 cosSide = nn::util::CosEst((dir + 90.0f) * toRad);
        posX = x + cosDir * side;
        posY = y + lift;
        posZ = z - cosSide * side;
        fly.prevDelta = fly.delta;
        fly.delta = math::Vec3(posX, posY, posZ) - prev;
    }
    math::Vec3 to(posX, posY, posZ);
    math::Vec3 from = chr->m_Position;
    f32 angle = math::AngleABf(from, to);
    f32 heading = math::Vec3Static::XZ_Distance(from, to) >= 0.1f ? angle : chr->m_Dir;
    fly.dir = heading;
    if (!fixedDir) {
        chr->m_Dir = heading;
    }
    SetPosition(chr, to);
    as::Context::current()->wait();
}

/** Lets a character fly to a place at the speed `spd`. */
static void FlyPos(const ChrHandle& handle, const math::Vec3& tpos, f32 spd, bool fixedDir, f32 mode, f32 slide,
                   s32 type, bool syncAnime) {
    as::Context::current()->m_NativeWork2.refBool() = false;
    _FlyPos(handle, tpos, spd, 0.0f, fixedDir, mode, slide, type, syncAnime);
}

/** Lets a character fly to a place in a set time. */
static void FlyPosMsec(const ChrHandle& handle, const math::Vec3& tpos, f32 ms, bool fixedDir, f32 mode,
                       f32 slide, s32 type, bool syncAnime) {
    as::Context::current()->m_NativeWork2.refBool() = false;
    _FlyPos(handle, tpos, 0.0f, ms, fixedDir, mode, slide, type, syncAnime);
}

/** Lets a character fly to a place at a speed; the script goes on in the frame of the arrival. */
static void FlyPosQuickNext(const ChrHandle& handle, const math::Vec3& tpos, f32 spd, bool fixedDir, f32 mode,
                            f32 slide, s32 type, bool syncAnime) {
    as::Context::current()->m_NativeWork2.refBool() = true;
    _FlyPos(handle, tpos, spd, 0.0f, fixedDir, mode, slide, type, syncAnime);
}

/** Lets a character fly to a place in a set time; the script goes on in the frame of the arrival. */
static void FlyPosMsecQuickNext(const ChrHandle& handle, const math::Vec3& tpos, f32 ms, bool fixedDir, f32 mode,
                                f32 slide, s32 type, bool syncAnime) {
    as::Context::current()->m_NativeWork2.refBool() = true;
    _FlyPos(handle, tpos, 0.0f, ms, fixedDir, mode, slide, type, syncAnime);
}

static as::RegisterGlobalProperty s_JUMP_STAY_POS("chr", "math::Vec3 JUMP_STAY_POS", &JUMP_STAY_POS);
static as::RegisterGlobalFunction s_GetMoveSpeed("chr", asFUNCTION(GetMoveSpeed), "as_f32 GetMoveSpeed(Handle handle)");
static as::RegisterGlobalFunction s_SetMoveSpeed("chr", asFUNCTION(SetMoveSpeed), "void SetMoveSpeed(Handle handle, f32 spd)");
static as::RegisterGlobalFunction s_GetAccelSpeed("chr", asFUNCTION(GetAccelSpeed), "as_f32 GetAccelSpeed(Handle handle)");
static as::RegisterGlobalFunction s_SetAccelSpeed("chr", asFUNCTION(SetAccelSpeed), "void SetAccelSpeed(Handle handle, f32 spd)");
static as::RegisterGlobalFunction s_GetVelocity("chr", asFUNCTION(GetVelocity), "math::Vec3 GetVelocity(Handle handle)");
static as::RegisterGlobalFunction s_SetVelocity("chr", asFUNCTION(SetVelocity), "void SetVelocity(Handle handle, const math::Vec3& v)");
static as::RegisterGlobalFunction s_GetRunSpeed("chr", asFUNCTION(GetRunSpeed), "as_f32 GetRunSpeed(Handle handle)");
static as::RegisterGlobalFunction s_SetRunSpeed("chr", asFUNCTION(SetRunSpeed), "void SetRunSpeed(Handle handle, f32 spd)");
static as::RegisterGlobalFunction s_MovePos("chr", asFUNCTIONPR(MovePos, (ChrHandle, f32, f32, f32, f32, s32, f32), void), "void MovePos(Handle handle, f32 tx, f32 ty, f32 tz, f32 msec=0.0f, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePos2("chr", asFUNCTIONPR(MovePos, (ChrHandle, f32, f32, f32, f32, math::RoundedNonuniformSpline&), void), "void MovePos(Handle handle, f32 tx, f32 ty, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePos3("chr", asFUNCTIONPR(MovePos, (ChrHandle, f32, f32, f32, f32, CScriptArray&), void), "void MovePos(Handle handle, f32 tx, f32 ty, f32 tz, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePos4("chr", asFUNCTIONPR(MovePos, (ChrHandle, f32, f32, f32, f32, math::bezier::EasingParam&), void), "void MovePos(Handle handle, f32 tx, f32 ty, f32 tz, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePos5("chr", asFUNCTIONPR(MovePos, (ChrHandle, ChrHandle, f32, f32, f32, f32, s32, f32), void), "void MovePos(Handle handle, Handle target, f32 tx, f32 ty, f32 tz, f32 msec=0.0f, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePos_Speed("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, f32, f32, f32, s32, f32), void), "void MovePos_Speed(Handle handle, f32 tx, f32 ty, f32 tz, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePos_Speed2("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, f32, f32, f32, math::RoundedNonuniformSpline&), void), "void MovePos_Speed(Handle handle, f32 tx, f32 ty, f32 tz, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePos_Speed3("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, f32, f32, f32, CScriptArray&), void), "void MovePos_Speed(Handle handle, f32 tx, f32 ty, f32 tz, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePos_Speed4("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, f32, f32, f32, math::bezier::EasingParam&), void), "void MovePos_Speed(Handle handle, f32 tx, f32 ty, f32 tz, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePos6("chr", asFUNCTIONPR(MovePos, (ChrHandle, const math::Vec3&, f32, s32, f32), void), "void MovePos(Handle handle, const math::Vec3 & pos, f32 msec=0.0f, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePos7("chr", asFUNCTIONPR(MovePos, (ChrHandle, const math::Vec3&, f32, math::RoundedNonuniformSpline&), void), "void MovePos(Handle handle, const math::Vec3 & pos, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePos8("chr", asFUNCTIONPR(MovePos, (ChrHandle, const math::Vec3&, f32, CScriptArray&), void), "void MovePos(Handle handle, const math::Vec3 & pos, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePos9("chr", asFUNCTIONPR(MovePos, (ChrHandle, const math::Vec3&, f32, math::bezier::EasingParam&), void), "void MovePos(Handle handle, const math::Vec3 & pos, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePos10("chr", asFUNCTIONPR(MovePos, (ChrHandle, ChrHandle, const math::Vec3&, f32, s32, f32), void), "void MovePos(Handle handle, Handle target, const math::Vec3 & pos, f32 msec=0.0f, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePos11("chr", asFUNCTIONPR(MovePos, (ChrHandle, math::RoundedNonuniformSpline&, f32, s32, f32), void), "void MovePos(Handle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec=0.0f, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePos12("chr", asFUNCTIONPR(MovePos, (ChrHandle, math::RoundedNonuniformSpline&, f32, math::RoundedNonuniformSpline&), void), "void MovePos(Handle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePos13("chr", asFUNCTIONPR(MovePos, (ChrHandle, math::RoundedNonuniformSpline&, f32, CScriptArray&), void), "void MovePos(Handle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePos14("chr", asFUNCTIONPR(MovePos, (ChrHandle, math::RoundedNonuniformSpline&, f32, math::bezier::EasingParam&), void), "void MovePos(Handle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePos_Speed5("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, const math::Vec3&, s32, f32), void), "void MovePos_Speed(Handle handle, const math::Vec3 & pos, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePos_Speed6("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, const math::Vec3&, math::RoundedNonuniformSpline&), void), "void MovePos_Speed(Handle handle, const math::Vec3 & pos, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePos_Speed7("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, const math::Vec3&, CScriptArray&), void), "void MovePos_Speed(Handle handle, const math::Vec3 & pos, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePos_Speed8("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, const math::Vec3&, math::bezier::EasingParam&), void), "void MovePos_Speed(Handle handle, const math::Vec3 & pos, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePos_Speed9("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, math::RoundedNonuniformSpline&, s32, f32), void), "void MovePos_Speed(Handle handle, math::RoundedNonuniformSpline& rnsPos, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePos_Speed10("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void MovePos_Speed(Handle handle, math::RoundedNonuniformSpline& rnsPos, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePos_Speed11("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, math::RoundedNonuniformSpline&, CScriptArray&), void), "void MovePos_Speed(Handle handle, math::RoundedNonuniformSpline& rnsPos, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePos_Speed12("chr", asFUNCTIONPR(MovePos_Speed, (ChrHandle, math::RoundedNonuniformSpline&, math::bezier::EasingParam&), void), "void MovePos_Speed(Handle handle, math::RoundedNonuniformSpline& rnsPos, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosX("chr", asFUNCTIONPR(MovePosX, (ChrHandle, f32, f32, s32, f32), void), "void MovePosX(Handle handle, f32 tx, f32 msec=0.0f, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosX2("chr", asFUNCTIONPR(MovePosX, (ChrHandle, f32, f32, math::RoundedNonuniformSpline&), void), "void MovePosX(Handle handle, f32 tx, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosX3("chr", asFUNCTIONPR(MovePosX, (ChrHandle, f32, f32, CScriptArray&), void), "void MovePosX(Handle handle, f32 tx, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosX4("chr", asFUNCTIONPR(MovePosX, (ChrHandle, f32, f32, math::bezier::EasingParam&), void), "void MovePosX(Handle handle, f32 tx, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosX_Speed("chr", asFUNCTIONPR(MovePosX_Speed, (ChrHandle, f32, s32, f32), void), "void MovePosX_Speed(Handle handle, f32 tx, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosX_Speed2("chr", asFUNCTIONPR(MovePosX_Speed, (ChrHandle, f32, math::RoundedNonuniformSpline&), void), "void MovePosX_Speed(Handle handle, f32 tx, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosX_Speed3("chr", asFUNCTIONPR(MovePosX_Speed, (ChrHandle, f32, CScriptArray&), void), "void MovePosX_Speed(Handle handle, f32 tx, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosX_Speed4("chr", asFUNCTIONPR(MovePosX_Speed, (ChrHandle, f32, math::bezier::EasingParam&), void), "void MovePosX_Speed(Handle handle, f32 tx, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosY("chr", asFUNCTIONPR(MovePosY, (ChrHandle, f32, f32, s32, f32), void), "void MovePosY(Handle handle, f32 ty, f32 msec=0.0f, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosY2("chr", asFUNCTIONPR(MovePosY, (ChrHandle, f32, f32, math::RoundedNonuniformSpline&), void), "void MovePosY(Handle handle, f32 ty, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosY3("chr", asFUNCTIONPR(MovePosY, (ChrHandle, f32, f32, CScriptArray&), void), "void MovePosY(Handle handle, f32 ty, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosY4("chr", asFUNCTIONPR(MovePosY, (ChrHandle, f32, f32, math::bezier::EasingParam&), void), "void MovePosY(Handle handle, f32 ty, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosY_Speed("chr", asFUNCTIONPR(MovePosY_Speed, (ChrHandle, f32, s32, f32), void), "void MovePosY_Speed(Handle handle, f32 ty, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosY_Speed2("chr", asFUNCTIONPR(MovePosY_Speed, (ChrHandle, f32, math::RoundedNonuniformSpline&), void), "void MovePosY_Speed(Handle handle, f32 ty, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosY_Speed3("chr", asFUNCTIONPR(MovePosY_Speed, (ChrHandle, f32, CScriptArray&), void), "void MovePosY_Speed(Handle handle, f32 ty, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosY_Speed4("chr", asFUNCTIONPR(MovePosY_Speed, (ChrHandle, f32, math::bezier::EasingParam&), void), "void MovePosY_Speed(Handle handle, f32 ty, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosZ("chr", asFUNCTIONPR(MovePosZ, (ChrHandle, f32, f32, s32, f32), void), "void MovePosZ(Handle handle, f32 tz, f32 msec=0.0f, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosZ2("chr", asFUNCTIONPR(MovePosZ, (ChrHandle, f32, f32, math::RoundedNonuniformSpline&), void), "void MovePosZ(Handle handle, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosZ3("chr", asFUNCTIONPR(MovePosZ, (ChrHandle, f32, f32, CScriptArray&), void), "void MovePosZ(Handle handle, f32 tz, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosZ4("chr", asFUNCTIONPR(MovePosZ, (ChrHandle, f32, f32, math::bezier::EasingParam&), void), "void MovePosZ(Handle handle, f32 tz, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosZ_Speed("chr", asFUNCTIONPR(MovePosZ_Speed, (ChrHandle, f32, s32, f32), void), "void MovePosZ_Speed(Handle handle, f32 tz, int type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosZ_Speed2("chr", asFUNCTIONPR(MovePosZ_Speed, (ChrHandle, f32, math::RoundedNonuniformSpline&), void), "void MovePosZ_Speed(Handle handle, f32 tz, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosZ_Speed3("chr", asFUNCTIONPR(MovePosZ_Speed, (ChrHandle, f32, CScriptArray&), void), "void MovePosZ_Speed(Handle handle, f32 tz, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosZ_Speed4("chr", asFUNCTIONPR(MovePosZ_Speed, (ChrHandle, f32, math::bezier::EasingParam&), void), "void MovePosZ_Speed(Handle handle, f32 tz, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosXZ("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, f32, f32, f32, s32, f32), void), "void MovePosXZ(Handle handle, f32 tx, f32 tz, f32 msec=0.0f, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosXZ2("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, f32, f32, f32, math::RoundedNonuniformSpline&), void), "void MovePosXZ(Handle handle, f32 tx, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosXZ3("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, f32, f32, f32, CScriptArray&), void), "void MovePosXZ(Handle handle, f32 tx, f32 tz, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosXZ4("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, f32, f32, f32, math::bezier::EasingParam&), void), "void MovePosXZ(Handle handle, f32 tx, f32 tz, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, f32, f32, s32, f32), void), "void MovePosXZ_Speed(Handle handle, f32 tx, f32 tz, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed2("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, f32, f32, math::RoundedNonuniformSpline&), void), "void MovePosXZ_Speed(Handle handle, f32 tx, f32 tz, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed3("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, f32, f32, CScriptArray&), void), "void MovePosXZ_Speed(Handle handle, f32 tx, f32 tz, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed4("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, f32, f32, math::bezier::EasingParam&), void), "void MovePosXZ_Speed(Handle handle, f32 tx, f32 tz, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosXZ5("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, const math::Vec3&, f32, s32, f32), void), "void MovePosXZ(Handle handle, const math::Vec3 & pos, f32 msec=0.0f, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosXZ6("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, const math::Vec3&, f32, math::RoundedNonuniformSpline&), void), "void MovePosXZ(Handle handle, const math::Vec3 & pos, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosXZ7("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, const math::Vec3&, f32, CScriptArray&), void), "void MovePosXZ(Handle handle, const math::Vec3 & pos, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosXZ8("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, const math::Vec3&, f32, math::bezier::EasingParam&), void), "void MovePosXZ(Handle handle, const math::Vec3 & pos, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosXZ9("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, math::RoundedNonuniformSpline&, f32, s32, f32), void), "void MovePosXZ(Handle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec=0.0f, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosXZ10("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, math::RoundedNonuniformSpline&, f32, math::RoundedNonuniformSpline&), void), "void MovePosXZ(Handle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosXZ11("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, math::RoundedNonuniformSpline&, f32, CScriptArray&), void), "void MovePosXZ(Handle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosXZ12("chr", asFUNCTIONPR(MovePosXZ, (ChrHandle, math::RoundedNonuniformSpline&, f32, math::bezier::EasingParam&), void), "void MovePosXZ(Handle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed5("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, const math::Vec3&, s32, f32), void), "void MovePosXZ_Speed(Handle handle, const math::Vec3 & pos, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed6("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, const math::Vec3&, math::RoundedNonuniformSpline&), void), "void MovePosXZ_Speed(Handle handle, const math::Vec3 & pos, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed7("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, const math::Vec3&, CScriptArray&), void), "void MovePosXZ_Speed(Handle handle, const math::Vec3 & pos, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed8("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, const math::Vec3&, math::bezier::EasingParam&), void), "void MovePosXZ_Speed(Handle handle, const math::Vec3 & pos, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed9("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, math::RoundedNonuniformSpline&, s32, f32), void), "void MovePosXZ_Speed(Handle handle, math::RoundedNonuniformSpline& rnsPos, s32 type=math::MOVE_TYPE_LINEAR, f32 pow=1.0f)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed10("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, math::RoundedNonuniformSpline&, math::RoundedNonuniformSpline&), void), "void MovePosXZ_Speed(Handle handle, math::RoundedNonuniformSpline& rnsPos, math::RoundedNonuniformSpline& rns)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed11("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, math::RoundedNonuniformSpline&, CScriptArray&), void), "void MovePosXZ_Speed(Handle handle, math::RoundedNonuniformSpline& rnsPos, array<math::bezier::EasingParam>& bezier_array)");
static as::RegisterGlobalFunction s_MovePosXZ_Speed12("chr", asFUNCTIONPR(MovePosXZ_Speed, (ChrHandle, math::RoundedNonuniformSpline&, math::bezier::EasingParam&), void), "void MovePosXZ_Speed(Handle handle, math::RoundedNonuniformSpline& rnsPos, math::bezier::EasingParam& bezier)");
static as::RegisterGlobalFunction s_WalkTo("chr", asFUNCTIONPR(WalkTo, (ChrHandle, const math::Vec3&), void), "void WalkTo(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_WalkTo_Anime("chr", asFUNCTIONPR(WalkTo_Anime, (ChrHandle, const math::Vec3&, as::string, as::string, bool), void), "void WalkTo_Anime(Handle handle, const math::Vec3& pos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkTo2("chr", asFUNCTIONPR(WalkTo, (ChrHandle, math::RoundedNonuniformSpline&), void), "void WalkTo(Handle handle, math::RoundedNonuniformSpline& rnsPos)");
static as::RegisterGlobalFunction s_WalkTo_Anime2("chr", asFUNCTIONPR(WalkTo_Anime, (ChrHandle, math::RoundedNonuniformSpline&, as::string, as::string, bool), void), "void WalkTo_Anime(Handle handle, math::RoundedNonuniformSpline& rnsPos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkTo_Height("chr", asFUNCTIONPR(WalkTo_Height, (ChrHandle, const math::Vec3&), void), "void WalkTo_Height(Handle handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_WalkTo_Height_Anime("chr", asFUNCTIONPR(WalkTo_Height_Anime, (ChrHandle, const math::Vec3&, as::string, as::string, bool), void), "void WalkTo_Height_Anime(Handle handle, const math::Vec3& pos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkTo_Height2("chr", asFUNCTIONPR(WalkTo_Height, (ChrHandle, math::RoundedNonuniformSpline&), void), "void WalkTo_Height(Handle handle, math::RoundedNonuniformSpline& rnsPos)");
static as::RegisterGlobalFunction s_WalkTo_Height_Anime2("chr", asFUNCTIONPR(WalkTo_Height_Anime, (ChrHandle, math::RoundedNonuniformSpline&, as::string, as::string, bool), void), "void WalkTo_Height_Anime(Handle handle, math::RoundedNonuniformSpline& rnsPos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkToMSec("chr", asFUNCTIONPR(WalkToMSec, (ChrHandle, f32, math::Vec3), void), "void WalkToMSec(Handle handle, float move_msec, math::Vec3 pos)");
static as::RegisterGlobalFunction s_WalkToMSec_Anime("chr", asFUNCTIONPR(WalkToMSec_Anime, (ChrHandle, f32, math::Vec3, as::string, as::string, bool), void), "void WalkToMSec_Anime(Handle handle, float move_msec, math::Vec3 pos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkToMSec2("chr", asFUNCTIONPR(WalkToMSec, (ChrHandle, f32, math::RoundedNonuniformSpline&), void), "void WalkToMSec(Handle handle, float move_msec, math::RoundedNonuniformSpline& rnsPos)");
static as::RegisterGlobalFunction s_WalkToMSec_Anime2("chr", asFUNCTIONPR(WalkToMSec_Anime, (ChrHandle, f32, math::RoundedNonuniformSpline&, as::string, as::string, bool), void), "void WalkToMSec_Anime(Handle handle, float move_msec, math::RoundedNonuniformSpline& rnsPos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkToMSec_Height("chr", asFUNCTIONPR(WalkToMSec_Height, (ChrHandle, f32, const math::Vec3&), void), "void WalkToMSec_Height(Handle handle, float move_msec, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_WalkToMSec_Height_Anime("chr", asFUNCTIONPR(WalkToMSec_Height_Anime, (ChrHandle, f32, const math::Vec3&, as::string, as::string, bool), void), "void WalkToMSec_Height_Anime(Handle handle, float move_msec, const math::Vec3& pos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkToMSec_Height2("chr", asFUNCTIONPR(WalkToMSec_Height, (ChrHandle, f32, math::RoundedNonuniformSpline&), void), "void WalkToMSec_Height(Handle handle, float move_msec, math::RoundedNonuniformSpline& rnsPos)");
static as::RegisterGlobalFunction s_WalkToMSec_Height_Anime2("chr", asFUNCTIONPR(WalkToMSec_Height_Anime, (ChrHandle, f32, math::RoundedNonuniformSpline&, as::string, as::string, bool), void), "void WalkToMSec_Height_Anime(Handle handle, float move_msec, math::RoundedNonuniformSpline& rnsPos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkToMSec_FixDir("chr", asFUNCTION(WalkToMSec_FixDir), "void WalkToMSec_FixDir(Handle handle, float move_msec, math::Vec3 pos)");
static as::RegisterGlobalFunction s_WalkToMSec_FixDir_Anime("chr", asFUNCTION(WalkToMSec_FixDir_Anime), "void WalkToMSec_FixDir_Anime(Handle handle, float move_msec, math::Vec3 pos, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkDistance("chr", asFUNCTION(WalkDistance), "void WalkDistance(Handle handle, float dist)");
static as::RegisterGlobalFunction s_WalkDistance_Anime("chr", asFUNCTION(WalkDistance_Anime), "void WalkDistance_Anime(Handle handle, float dist, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_WalkDistanceMSec("chr", asFUNCTION(WalkDistanceMSec), "void WalkDistanceMSec(Handle handle, float move_msec, float dist)");
static as::RegisterGlobalFunction s_WalkDistanceMSec_Anime("chr", asFUNCTION(WalkDistanceMSec_Anime), "void WalkDistanceMSec_Anime(Handle handle, float move_msec, float dist, string walkAnime, string runAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_InitTrail("chr", asFUNCTION(InitTrail), "void InitTrail(Handle handle, s32 &work)");
static as::RegisterGlobalFunction s_CheckStalledTrail("chr", asFUNCTION(CheckStalledTrail), "bool CheckStalledTrail(Handle handle, s32 &work)");
static as::RegisterGlobalFunction s_TrailTo("chr", asFUNCTIONPR(TrailTo, (ChrHandle, s32& work, const math::Vec3&, f32), bool), "bool TrailTo(Handle handle, s32 &work, const math::Vec3& pos, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailTo_Anime("chr", asFUNCTIONPR(TrailTo_Anime, (ChrHandle, s32& work, const math::Vec3&, f32, as::string, as::string, as::string, bool), bool), "bool TrailTo_Anime(Handle handle, s32 &work, const math::Vec3& pos, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailTo2("chr", asFUNCTIONPR(TrailTo, (ChrHandle, s32& work, ChrHandle, f32), bool), "bool TrailTo(Handle handle, s32 &work, Handle target, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailTo_Anime2("chr", asFUNCTIONPR(TrailTo_Anime, (ChrHandle, s32& work, ChrHandle, f32, as::string, as::string, as::string, bool), bool), "bool TrailTo_Anime(Handle handle, s32 &work, Handle target, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailTo_Height("chr", asFUNCTIONPR(TrailTo_Height, (ChrHandle, s32& work, const math::Vec3&, f32), bool), "bool TrailTo_Height(Handle handle, s32 &work, const math::Vec3& pos, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailTo_Height_Anime("chr", asFUNCTIONPR(TrailTo_Height_Anime, (ChrHandle, s32& work, const math::Vec3&, f32, as::string, as::string, as::string, bool), bool), "bool TrailTo_Height_Anime(Handle handle, s32 &work, const math::Vec3& pos, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailTo_Height2("chr", asFUNCTIONPR(TrailTo_Height, (ChrHandle, s32& work, ChrHandle, f32), bool), "bool TrailTo_Height(Handle handle, s32 &work, Handle target, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailTo_Height_Anime2("chr", asFUNCTIONPR(TrailTo_Height_Anime, (ChrHandle, s32& work, ChrHandle, f32, as::string, as::string, as::string, bool), bool), "bool TrailTo_Height_Anime(Handle handle, s32 &work, Handle target, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailToSpeed("chr", asFUNCTIONPR(TrailToSpeed, (ChrHandle, s32& work, f32, const math::Vec3&, f32), bool), "bool TrailToSpeed(Handle handle, s32 &work, f32 move_speed, const math::Vec3& pos, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailToSpeed_Anime("chr", asFUNCTIONPR(TrailToSpeed_Anime, (ChrHandle, s32& work, f32, const math::Vec3&, f32, as::string, as::string, as::string, bool), bool), "bool TrailToSpeed_Anime(Handle handle, s32 &work, f32 move_speed, const math::Vec3& pos, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailToSpeed2("chr", asFUNCTIONPR(TrailToSpeed, (ChrHandle, s32& work, f32, ChrHandle, f32), bool), "bool TrailToSpeed(Handle handle, s32 &work, f32 move_speed, Handle target, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailToSpeed_Anime2("chr", asFUNCTIONPR(TrailToSpeed_Anime, (ChrHandle, s32& work, f32, ChrHandle, f32, as::string, as::string, as::string, bool), bool), "bool TrailToSpeed_Anime(Handle handle, s32 &work, f32 move_speed, Handle target, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailToSpeed_Height("chr", asFUNCTIONPR(TrailToSpeed_Height, (ChrHandle, s32& work, f32, const math::Vec3&, f32), bool), "bool TrailToSpeed_Height(Handle handle, s32 &work, f32 move_speed, const math::Vec3& pos, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailToSpeed_Height_Anime("chr", asFUNCTIONPR(TrailToSpeed_Height_Anime, (ChrHandle, s32& work, f32, const math::Vec3&, f32, as::string, as::string, as::string, bool), bool), "bool TrailToSpeed_Height_Anime(Handle handle, s32 &work, f32 move_speed, const math::Vec3& pos, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailToSpeed_Height2("chr", asFUNCTIONPR(TrailToSpeed_Height, (ChrHandle, s32& work, f32, ChrHandle, f32), bool), "bool TrailToSpeed_Height(Handle handle, s32 &work, f32 move_speed, Handle target, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailToSpeed_Height_Anime2("chr", asFUNCTIONPR(TrailToSpeed_Height_Anime, (ChrHandle, s32& work, f32, ChrHandle, f32, as::string, as::string, as::string, bool), bool), "bool TrailToSpeed_Height_Anime(Handle handle, s32 &work, f32 move_speed, Handle target, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_JumpTo("chr", asFUNCTION(JumpTo), "void JumpTo(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f)");
static as::RegisterGlobalFunction s_JumpTo_IgnoreFlag("chr", asFUNCTION(JumpTo_IgnoreFlag), "void JumpTo_IgnoreFlag(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, as_u64 ignore_flag=0)");
static as::RegisterGlobalFunction s_JumpTo_FreeFall("chr", asFUNCTION(JumpTo_FreeFall), "void JumpTo_FreeFall(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, bool _safety_abyss=true)");
static as::RegisterGlobalFunction s_JumpTo_EventFall("chr", asFUNCTION(JumpTo_EventFall), "void JumpTo_EventFall(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f)");
static as::RegisterGlobalFunction s_JumpTo_FreeFallIgnoreFlag("chr", asFUNCTION(JumpTo_FreeFallIgnoreFlag), "void JumpTo_FreeFallIgnoreFlag(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, bool _safety_abyss=true, as_u64 ignore_flag=0)");
static as::RegisterGlobalFunction s_JumpTo_Speed("chr", asFUNCTION(JumpTo_Speed), "void JumpTo_Speed(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, float speed = 0.3f)");
static as::RegisterGlobalFunction s_JumpTo_Speed_FreeFall("chr", asFUNCTION(JumpTo_Speed_FreeFall), "void JumpTo_Speed_FreeFall(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, float speed = 0.3f, bool _safety_abyss=true)");
static as::RegisterGlobalFunction s_JumpTo_Speed_FreeFall_SafetyAbyss_ColIgnoreFlag("chr", asFUNCTION(JumpTo_Speed_FreeFall_SafetyAbyss_ColIgnoreFlag), "void JumpTo_Speed_FreeFall_SafetyAbyss_ColIgnoreFlag(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, float speed = 0.3f, bool _safety_y_dist_abyss=true, bool _safety_y_dist_abyss=false, float abyss_y_dist=1000, float abyss_y=-1000, as_u64 ignore_flag=hit::COL_FLAG_IGNORE_NPC_MASK)");
static as::RegisterGlobalFunction s_JumpTo_Speed_EventFall("chr", asFUNCTION(JumpTo_Speed_EventFall), "void JumpTo_Speed_EventFall(Handle handle, math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, float speed = 0.3f)");
static as::RegisterGlobalFunction s_JumpUpTo("chr", asFUNCTION(JumpUpTo), "void JumpUpTo(Handle handle, math::Vec3 & ePos)");
static as::RegisterGlobalFunction s_JumpFallTo("chr", asFUNCTION(JumpFallTo), "void JumpFallTo(Handle handle, math::Vec3 & ePos)");
static as::RegisterGlobalFunction s_JumpFallTo_FreeFall("chr", asFUNCTION(JumpFallTo_FreeFall), "void JumpFallTo_FreeFall(Handle handle, math::Vec3 & ePos, bool _safety_abyss=true)");
static as::RegisterGlobalFunction s_JumpFallTo_EventFall("chr", asFUNCTION(JumpFallTo_EventFall), "void JumpFallTo_EventFall(Handle handle, math::Vec3 & ePos)");
static as::RegisterGlobalFunction s_JumpToMSec("chr", asFUNCTION(JumpToMSec), "void JumpToMSec(Handle handle, float move_msec, const math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f)");
static as::RegisterGlobalFunction s_JumpToMSec_FreeFall("chr", asFUNCTION(JumpToMSec_FreeFall), "void JumpToMSec_FreeFall(Handle handle, float move_msec, const math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, bool _safety_abyss=true)");
static as::RegisterGlobalFunction s_JumpToMSec_EventFall("chr", asFUNCTION(JumpToMSec_EventFall), "void JumpToMSec_EventFall(Handle handle, float move_msec, const math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f)");
static as::RegisterGlobalFunction s_JumpToMSec_IgnoreFlag("chr", asFUNCTION(JumpToMSec_IgnoreFlag), "void JumpToMSec_IgnoreFlag(Handle handle, float move_msec, const math::Vec3 & ePos=chr::JUMP_STAY_POS, float _height=0.0f, as_u64 ignore_flag=0)");
static as::RegisterGlobalFunction s_JumpUpToMSec("chr", asFUNCTION(JumpUpToMSec), "void JumpUpToMSec(Handle handle, float move_msec, const math::Vec3 & ePos)");
static as::RegisterGlobalFunction s_JumpUpToMSec_IgnoreFlag("chr", asFUNCTION(JumpUpToMSec_IgnoreFlag), "void JumpUpToMSec_IgnoreFlag(Handle handle, float move_msec, const math::Vec3 & ePos, as_u64 ignore_flag)");
static as::RegisterGlobalFunction s_JumpFallToMSec("chr", asFUNCTION(JumpFallToMSec), "void JumpFallToMSec(Handle handle, float move_msec, const math::Vec3 & ePos)");
static as::RegisterGlobalFunction s_JumpFallToMSec_IgnoreFlag("chr", asFUNCTION(JumpFallToMSec_IgnoreFlag), "void JumpFallToMSec_IgnoreFlag(Handle handle, float move_msec, const math::Vec3 & ePos, as_u64 ignore_flag=0)");
static as::RegisterGlobalFunction s_JumpFallToMSec_FreeFall("chr", asFUNCTION(JumpFallToMSec_FreeFall), "void JumpFallToMSec_FreeFall(Handle handle, float move_msec, const math::Vec3 & ePos, bool _safety_abyss=true)");
static as::RegisterGlobalFunction s_JumpFallToMSec_EventFall("chr", asFUNCTION(JumpFallToMSec_EventFall), "void JumpFallToMSec_EventFall(Handle handle, float move_msec, const math::Vec3 & ePos)");
static as::RegisterGlobalFunction s_JumpFallToMSec_FreeFallIgnoreFlag("chr", asFUNCTION(JumpFallToMSec_FreeFallIgnoreFlag), "void JumpFallToMSec_FreeFallIgnoreFlag(Handle handle, float move_msec, const math::Vec3 & ePos, bool _safety_abyss=true, as_u64 ignore_flag=0)");
static as::RegisterGlobalFunction s_VerticalJumpTo("chr", asFUNCTION(VerticalJumpTo), "void VerticalJumpTo(Handle handle, f32 speed = -1.0f, const math::Vec3 & end_pos=chr::JUMP_STAY_POS, f32 adjust_base_y = -1.0f, f32 height_limit_min = -1.0f, f32 height_limit_max = -1.0f, s32 bezier_form_curveType = math::bezier::CurveType_Quadratic, s32 bezier_move_curveType = math::bezier::CurveType_Quadratic)");
static as::RegisterGlobalFunction s_VerticalJumpToEx("chr", asFUNCTION(VerticalJumpToEx), "void VerticalJumpToEx(Handle handle, f32 speed = -1.0f, const math::Vec3 & end_pos=chr::JUMP_STAY_POS, f32 start_adjust_base_y = -1.0f, f32 end_adjust_base_y = -1.0f, f32 height_limit_min = -1.0f, f32 height_limit_max = -1.0f, f32 height_rate = 1.0f, s32 start_bezier_form_curveType = math::bezier::CurveType_Quadratic, s32 end_bezier_form_curveType = math::bezier::CurveType_Quadratic, s32 start_bezier_move_curveType = math::bezier::CurveType_Quadratic, s32 end_bezier_move_curveType = math::bezier::CurveType_Quadratic)");
static as::RegisterGlobalFunction s_VerticalJumpToMSec("chr", asFUNCTION(VerticalJumpToMSec), "void VerticalJumpToMSec(Handle handle, f32 move_msec, const math::Vec3 & end_pos=chr::JUMP_STAY_POS, f32 adjust_base_y = -1.0f, f32 height_limit_min = -1.0f, f32 height_limit_max = -1.0f, s32 bezier_form_curveType = math::bezier::CurveType_Quadratic, s32 bezier_move_curveType = math::bezier::CurveType_Quadratic)");
static as::RegisterGlobalFunction s_VerticalJumpToMSecEx("chr", asFUNCTION(VerticalJumpToMSecEx), "void VerticalJumpToMSecEx(Handle handle, f32 move_msec, const math::Vec3 & end_pos=chr::JUMP_STAY_POS, f32 start_adjust_base_y = -1.0f, f32 end_adjust_base_y = -1.0f, f32 height_limit_min = -1.0f, f32 height_limit_max = -1.0f, f32 height_rate = 1.0f, s32 start_bezier_form_curveType = math::bezier::CurveType_Quadratic, s32 end_bezier_form_curveType = math::bezier::CurveType_Quadratic, s32 start_bezier_move_curveType = math::bezier::CurveType_Quadratic, s32 end_bezier_move_curveType = math::bezier::CurveType_Quadratic)");
static as::RegisterGlobalFunction s_JumpSubFirst("chr", asFUNCTION(JumpSubFirst), "void JumpSubFirst(Handle handle)");
static as::RegisterGlobalFunction s_JumpSubTop("chr", asFUNCTION(JumpSubTop), "void JumpSubTop(Handle handle)");
static as::RegisterGlobalFunction s_JumpSubLanding("chr", asFUNCTION(JumpSubLanding), "void JumpSubLanding(Handle handle)");
static as::RegisterGlobalFunction s_EnableSpeedup("chr", asFUNCTION(EnableSpeedup), "void EnableSpeedup(Handle handle)");
static as::RegisterGlobalFunction s_DisableSpeedup("chr", asFUNCTION(DisableSpeedup), "void DisableSpeedup(Handle handle)");
static as::RegisterGlobalFunction s_EnableSlowdown("chr", asFUNCTION(EnableSlowdown), "void EnableSlowdown(Handle handle)");
static as::RegisterGlobalFunction s_DisableSlowdown("chr", asFUNCTION(DisableSlowdown), "void DisableSlowdown(Handle handle)");
static as::RegisterGlobalFunction s_EnableBackGroundMode("chr", asFUNCTION(EnableBackGroundMode), "void EnableBackGroundMode(Handle handle)");
static as::RegisterGlobalFunction s_DisableBackGroundMode("chr", asFUNCTION(DisableBackGroundMode), "void DisableBackGroundMode(Handle handle)");
static as::RegisterGlobalFunction s_EnableDotMode("chr", asFUNCTION(EnableDotMode), "void EnableDotMode(Handle handle)");
static as::RegisterGlobalFunction s_DisableDotMode("chr", asFUNCTION(DisableDotMode), "void DisableDotMode(Handle handle)");
static as::RegisterGlobalFunction s_CancelJumpFall("chr", asFUNCTION(CancelJumpFall), "void CancelJumpFall(Handle handle)");
static as::RegisterGlobalFunction s__FlyPos("chr", asFUNCTION(_FlyPos), "void _FlyPos(const Handle& handle, const math::Vec3& tpos, as_f32 spd, as_f32 ms, bool fixedDir, as_f32 mode, as_f32 slide, as_s32 type, bool syncAnime)");
static as::RegisterGlobalFunction s_FlyPos("chr", asFUNCTION(FlyPos), "void FlyPos(const Handle& handle, const math::Vec3& tpos, as_f32 spd, bool fixedDir, as_f32 mode, as_f32 slide, as_s32 type, bool syncAnime=true)");
static as::RegisterGlobalFunction s_FlyPosMsec("chr", asFUNCTION(FlyPosMsec), "void FlyPosMsec(const Handle& handle, const math::Vec3& tpos, as_f32 ms, bool fixedDir, as_f32 mode, as_f32 slide, as_s32 type, bool syncAnime=true)");
static as::RegisterGlobalFunction s_FlyPosQuickNext("chr", asFUNCTION(FlyPosQuickNext), "void FlyPosQuickNext(const Handle& handle, const math::Vec3& tpos, as_f32 spd, bool fixedDir, as_f32 mode, as_f32 slide, as_s32 type, bool syncAnime=true)");
static as::RegisterGlobalFunction s_FlyPosMsecQuickNext("chr", asFUNCTION(FlyPosMsecQuickNext), "void FlyPosMsecQuickNext(const Handle& handle, const math::Vec3& tpos, as_f32 ms, bool fixedDir, as_f32 mode, as_f32 slide, as_s32 type, bool syncAnime=true)");
static as::RegisterGlobalFunction s_SetFlgJump("chr", asFUNCTION(SetFlgJump), "void SetFlgJump(Handle handle)");
static as::RegisterGlobalFunction s_SetFlgFall("chr", asFUNCTION(SetFlgFall), "void SetFlgFall(Handle handle)");
static as::RegisterGlobalFunction s_SetFlgOnGround("chr", asFUNCTION(SetFlgOnGround), "void SetFlgOnGround(Handle handle)");
