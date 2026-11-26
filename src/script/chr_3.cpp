// The script namespace `chr`: moving characters (speeds, positions, jumps, rotations).

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/register.h"
#include "math/bezier.h"
#include "math/rounded_nonuniform_spline.h"
#include "math/vector.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// Milliseconds per frame at 60 frames a second.
static const f32 FRAME_TO_MSEC = 1000.0f / 60.0f;

// FAKE: the movement cores behind the MovePos natives (target position, duration, interpolation by
// type and power, a spline, an easing curve list or one easing curve); not decompiled yet.
HIDDEN void MovePosByType(s32 mode, ChrHandle handle, math::RoundedNonuniformSpline* rnsPos, s32 type, f32 x,
                          f32 y, f32 z, f32 msec, ChrHandle target, f32 pow);  // 0x710059b490
HIDDEN void MovePosBySpline(s32 mode, ChrHandle handle, math::RoundedNonuniformSpline* rnsPos,
                            math::RoundedNonuniformSpline& rns, f32 x, f32 y, f32 z, f32 msec, ChrHandle target);  // 0x710059cb00
HIDDEN void MovePosByEasingList(s32 mode, ChrHandle handle, math::RoundedNonuniformSpline* rnsPos,
                                CScriptArray& bezierArray, f32 x, f32 y, f32 z, f32 msec, ChrHandle target);  // 0x710059e250
HIDDEN void MovePosByEasing(s32 mode, ChrHandle handle, math::RoundedNonuniformSpline* rnsPos,
                            math::bezier::EasingParam& bezier, f32 x, f32 y, f32 z, f32 msec, ChrHandle target);  // 0x710059f6c0

// FAKE (HIDDEN): the jump core behind the JumpTo natives (type 0 a jump, 1 up, 2 a fall; free fall
// and the abyss safety checks); its name and parameter types are those of its lambda's mangled
// name. Not decompiled yet.
HIDDEN void Jump_core_new(ChrHandle handle, f32 msec, f32 height, const math::Vec3& pos, s32 type, bool freeFall,
                          bool safetyAbyss, f32 speed, bool safetyYDistAbyss, f32 abyssYDist, f32 abyssY,
                          u64 ignoreFlag);  // 0x710058f170

// FAKE: the JumpTo natives pass their handle through this copy (by value) to Jump_core_new;
// calling the core directly schedules the handle copy differently in the natives with more
// arguments of their own.
static void JumpCore(ChrHandle handle, f32 msec, f32 height, const math::Vec3& pos, s32 type, bool freeFall,
                     bool safetyAbyss, f32 speed, bool safetyYDistAbyss, f32 abyssYDist, f32 abyssY,
                     u64 ignoreFlag) {
    Jump_core_new(handle, msec, height, pos, type, freeFall, safetyAbyss, speed, safetyYDistAbyss, abyssYDist,
                  abyssY, ignoreFlag);
}

// hit::COL_FLAG_IGNORE_NPC_MASK: the collision flags a jump ignores by default.
static const u64 COL_FLAG_IGNORE_NPC_MASK = 0x210b6c084318b15;

// FAKE: the walk cores behind the Walk* natives (to a position or along a spline, in a time or at
// the walk speed, or over a distance; with their own walk and run motions); not decompiled yet.
HIDDEN void WalkCore(const ChrHandle& handle, const math::Vec3& pos, math::RoundedNonuniformSpline* rnsPos,
                     bool height, bool alwaysWalk, const char* walkAnime, const char* runAnime);  // 0x710058d950
HIDDEN void WalkMSecCore(ChrHandle handle, const math::Vec3& pos, math::RoundedNonuniformSpline* rnsPos,
                         bool height, bool alwaysWalk, const char* walkAnime, const char* runAnime, bool fixDir,
                         f32 msec);  // 0x710058e2e0

static Chr* LookupSerialFirst(const ChrHandle& handle);

// FAKE (HIDDEN): the walk core under the Walk* natives: walks to `pos` (or along `rnsPos`), facing
// `dir` when the walk has no direction of its own; in `msec` or at the walk speed (msec 0); not
// decompiled yet.
HIDDEN void WalkMain(ChrHandle handle, math::Vec3 pos, math::RoundedNonuniformSpline* rnsPos, math::Vec3 dir,
                     bool height, bool alwaysWalk, const char* walkAnime,
                     const char* runAnime, f32 msec, f32 dist);  // 0x710058c1f0

// The position `dist` ahead of the character, and the direction it faces.
HIDDEN void WalkDistanceCore(ChrHandle handle, bool alwaysWalk, const char* walkAnime, const char* runAnime,
                             f32 dist) {
    math::Vec3 pos;
    math::Vec3 dir;
    if (as::Context::running()->isFirstCall()) {
        Chr* chr = LookupSerialFirst(handle);
        f32 sin = nn::util::SinEst(nn::util::DegreeToRadian(chr->m_Dir));
        f32 cos = nn::util::CosEst(nn::util::DegreeToRadian(chr->m_Dir));
        dir = math::Vec3(sin, 0.0f, -cos);
        pos = chr->m_Position + dir * dist;
    }
    WalkMain(handle, pos, nullptr, dir, false, alwaysWalk, walkAnime, runAnime, 0.0f, dist);
}

HIDDEN void WalkDistanceMSecCore(ChrHandle handle, f32 msec, f32 dist, bool alwaysWalk, const char* walkAnime,
                                 const char* runAnime) {
    math::Vec3 pos;
    math::Vec3 dir;
    if (as::Context::running()->isFirstCall()) {
        Chr* chr = LookupSerialFirst(handle);
        f32 sin = nn::util::SinEst(nn::util::DegreeToRadian(chr->m_Dir));
        f32 cos = nn::util::CosEst(nn::util::DegreeToRadian(chr->m_Dir));
        dir = math::Vec3(sin, 0.0f, -cos);
        pos = chr->m_Position + dir * dist;
    }
    WalkMain(handle, pos, nullptr, dir, false, alwaysWalk, walkAnime, runAnime, msec, dist);
}

// FAKE: the trail core behind the TrailTo natives (follows a position within `trailR`, keeping its
// state in the script's `work`; speed -1 for the walk speed); not decompiled yet.
HIDDEN bool TrailCore(ChrHandle handle, s32& work, math::Vec3 pos, bool height, bool alwaysWalk,
                      const char* walkAnime, const char* runAnime, const char* stayAnime, f32 speed,
                      f32 trailR);  // 0x710058bba0

// FAKE: the unchecked lookup reading the serial first, as some natives' code does (see chr_4.cpp).
static Chr* LookupSerialFirst(const ChrHandle& handle) {
    u64 serial = handle.m_Serial;
    util::HandleSlot* slots = util::g_HandleSlots[handle.m_Type];
    util::HandleSlot& slot = slots[handle.m_Index];
    Chr* chr = static_cast<Chr*>(slot.object);
    return slot.serial == serial ? chr : nullptr;
}

static f32 GetMoveSpeed(ChrHandle handle) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    return chr->m_MoveSpeed;
}

static void SetMoveSpeed(ChrHandle handle, f32 spd) {
    Chr* chr = handle.get();
    as::Context::current()->done();
    chr->m_MoveSpeed = spd;
}

static f32 GetAccelSpeed(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_AccelSpeed;
}

static void SetAccelSpeed(ChrHandle handle, f32 spd) {
    as::Context::current()->done();
    handle->m_AccelSpeed = spd;
}

static math::Vec3 GetVelocity(ChrHandle handle) {
    as::Context::current()->done();
    return handle.get()->m_Velocity;
}

static void SetVelocity(ChrHandle handle, const math::Vec3& v) {
    as::Context::current()->done();
    Chr* chr = handle.operator->();
    chr->m_Velocity.set_x(v.get_x());
    chr->m_Velocity.set_y(v.get_y());
    chr->m_Velocity.set_z(v.get_z());
}

static f32 GetRunSpeed(ChrHandle handle) {
    as::Context::current()->done();
    return handle->m_RunSpeed;
}

static void SetRunSpeed(ChrHandle handle, f32 spd) {
    as::Context::current()->done();
    handle->m_RunSpeed = spd;
}

static void MovePos(ChrHandle handle, f32 tx, f32 ty, f32 tz, f32 msec, s32 type, f32 pow) {
    MovePosByType(0, handle, nullptr, type, tx, ty, tz, msec, ChrHandle(), pow);
}

static void MovePos(ChrHandle handle, f32 tx, f32 ty, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(0, handle, nullptr, rns, tx, ty, tz, msec, ChrHandle());
}

static void MovePos(ChrHandle handle, f32 tx, f32 ty, f32 tz, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(0, handle, nullptr, bezier_array, tx, ty, tz, msec, ChrHandle());
}

static void MovePos(ChrHandle handle, f32 tx, f32 ty, f32 tz, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(0, handle, nullptr, bezier, tx, ty, tz, msec, ChrHandle());
}

static void MovePos(ChrHandle handle, ChrHandle target, f32 tx, f32 ty, f32 tz, f32 msec, s32 type, f32 pow) {
    MovePosByType(0, handle, nullptr, type, tx, ty, tz, msec, target, pow);
}

static void CancelJumpFall(ChrHandle handle) {
    Chr* chr = LookupSerialFirst(handle);
    chr->setCheckToHitMapLower(true);
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | wld::chr::STATUS_GROUND;
    as::Context::current()->done();
}

static void SetFlgJump(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | wld::chr::STATUS_JUMP;
    as::Context::current()->done();
}

static void SetFlgFall(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | wld::chr::STATUS_FALL;
    as::Context::current()->done();
}

static void SetFlgOnGround(ChrHandle handle) {
    Chr* chr = handle.operator->();
    chr->m_StatusFlags = (chr->m_StatusFlags & ~wld::chr::STATUS_AIR_MASK) | wld::chr::STATUS_GROUND;
    as::Context::current()->done();
}

static void EnableSpeedup(ChrHandle handle) {
    handle->m_StyleFlags |= wld::chr::STYLE_SPEEDUP;
    as::Context::current()->done();
}

static void DisableSpeedup(ChrHandle handle) {
    handle->m_StyleFlags &= ~wld::chr::STYLE_SPEEDUP;
    as::Context::current()->done();
}

static void EnableSlowdown(ChrHandle handle) {
    handle->m_StyleFlags |= wld::chr::STYLE_SLOWDOWN;
    as::Context::current()->done();
}

static void DisableSlowdown(ChrHandle handle) {
    handle->m_StyleFlags &= ~wld::chr::STYLE_SLOWDOWN;
    as::Context::current()->done();
}

static void EnableBackGroundMode(ChrHandle handle) {
    handle->m_StyleFlags |= wld::chr::STYLE_BACKGROUND;
    if (wld::chr::StyleMode* pera = handle->m_Pera) {
        pera->update();
    }
    as::Context::current()->done();
}

static void DisableBackGroundMode(ChrHandle handle) {
    handle->m_StyleFlags &= ~wld::chr::STYLE_BACKGROUND;
    if (wld::chr::StyleMode* pera = handle->m_Pera) {
        pera->update();
    }
    as::Context::current()->done();
}

static void EnableDotMode(ChrHandle handle) {
    handle->m_StyleFlags |= wld::chr::STYLE_DOT;
    if (wld::chr::StyleMode* pera = handle->m_Pera) {
        pera->update();
    }
    as::Context::current()->done();
}

static void DisableDotMode(ChrHandle handle) {
    handle->m_StyleFlags &= ~wld::chr::STYLE_DOT;
    if (wld::chr::StyleMode* pera = handle->m_Pera) {
        pera->update();
    }
    as::Context::current()->done();
}

static bool TrailToSpeed_Height_Anime(ChrHandle handle, s32& work, f32 move_speed, const math::Vec3& pos,
                                      f32 trail_r, as::string walkAnime, as::string runAnime,
                                      as::string stayAnime, bool always_walk) {
    return TrailCore(handle, work, pos, true, always_walk, walkAnime.c_str(), runAnime.c_str(),
                     stayAnime.c_str(), move_speed, trail_r);
}

static bool TrailToSpeed_Height(ChrHandle handle, s32& work, f32 move_speed, const math::Vec3& pos,
                                f32 trail_r) {
    return TrailCore(handle, work, pos, true, false, nullptr, nullptr, nullptr, move_speed, trail_r);
}

static bool TrailToSpeed_Anime(ChrHandle handle, s32& work, f32 move_speed, const math::Vec3& pos,
                               f32 trail_r, as::string walkAnime, as::string runAnime, as::string stayAnime,
                               bool always_walk) {
    return TrailCore(handle, work, pos, false, always_walk, walkAnime.c_str(), runAnime.c_str(),
                     stayAnime.c_str(), move_speed, trail_r);
}

static bool TrailToSpeed(ChrHandle handle, s32& work, f32 move_speed, const math::Vec3& pos, f32 trail_r) {
    return TrailCore(handle, work, pos, false, false, nullptr, nullptr, nullptr, move_speed, trail_r);
}

static bool TrailTo_Height_Anime(ChrHandle handle, s32& work, const math::Vec3& pos, f32 trail_r,
                                 as::string walkAnime, as::string runAnime, as::string stayAnime,
                                 bool always_walk) {
    return TrailCore(handle, work, pos, true, always_walk, walkAnime.c_str(), runAnime.c_str(),
                     stayAnime.c_str(), -1.0f, trail_r);
}

static bool TrailTo(ChrHandle handle, s32& work, const math::Vec3& pos, f32 trail_r) {
    return TrailCore(handle, work, pos, false, false, nullptr, nullptr, nullptr, -1.0f, trail_r);
}

static bool TrailTo_Anime(ChrHandle handle, s32& work, const math::Vec3& pos, f32 trail_r,
                          as::string walkAnime, as::string runAnime, as::string stayAnime, bool always_walk) {
    return TrailCore(handle, work, pos, false, always_walk, walkAnime.c_str(), runAnime.c_str(),
                     stayAnime.c_str(), -1.0f, trail_r);
}

static bool TrailTo_Height(ChrHandle handle, s32& work, const math::Vec3& pos, f32 trail_r) {
    return TrailCore(handle, work, pos, true, false, nullptr, nullptr, nullptr, -1.0f, trail_r);
}

static void InitTrail(ChrHandle handle, s32& work) {
    as::Context::current()->done();
    work = 0;
}

// True when more than one of the trail's four stall bits (1 to 4 of `work`) is set.
static bool CheckStalledTrail(ChrHandle handle, s32& work) {
    return ((work >> 1) & 1) + ((work >> 2) & 1) + ((work >> 3) & 1) + ((work >> 4) & 1) > 1;
}

// The trail towards another character: TrailCore on the target's position, looked up after the
// natives' animation names.
static bool TrailToTarget(ChrHandle handle, s32& work, ChrHandle target, bool height, bool alwaysWalk,
                          const char* walkAnime, const char* runAnime, const char* stayAnime, f32 speed,
                          f32 trailR) {
    return TrailCore(handle, work, target.get()->m_Position, height, alwaysWalk, walkAnime, runAnime, stayAnime,
                     speed, trailR);
}

static bool TrailTo(ChrHandle handle, s32& work, ChrHandle target, f32 trail_r) {
    return TrailToTarget(handle, work, target, false, false, nullptr, nullptr, nullptr, -1.0f, trail_r);
}

static bool TrailTo_Anime(ChrHandle handle, s32& work, ChrHandle target, f32 trail_r, as::string walkAnime,
                          as::string runAnime, as::string stayAnime, bool always_walk) {
    return TrailToTarget(handle, work, target, false, always_walk, walkAnime.c_str(), runAnime.c_str(),
                         stayAnime.c_str(), -1.0f, trail_r);
}

static bool TrailTo_Height(ChrHandle handle, s32& work, ChrHandle target, f32 trail_r) {
    return TrailToTarget(handle, work, target, true, false, nullptr, nullptr, nullptr, -1.0f, trail_r);
}

static bool TrailTo_Height_Anime(ChrHandle handle, s32& work, ChrHandle target, f32 trail_r,
                                 as::string walkAnime, as::string runAnime, as::string stayAnime,
                                 bool always_walk) {
    return TrailToTarget(handle, work, target, true, always_walk, walkAnime.c_str(), runAnime.c_str(),
                         stayAnime.c_str(), -1.0f, trail_r);
}

static bool TrailToSpeed(ChrHandle handle, s32& work, f32 move_speed, ChrHandle target, f32 trail_r) {
    return TrailToTarget(handle, work, target, false, false, nullptr, nullptr, nullptr, move_speed, trail_r);
}

static bool TrailToSpeed_Anime(ChrHandle handle, s32& work, f32 move_speed, ChrHandle target, f32 trail_r,
                               as::string walkAnime, as::string runAnime, as::string stayAnime,
                               bool always_walk) {
    return TrailToTarget(handle, work, target, false, always_walk, walkAnime.c_str(), runAnime.c_str(),
                         stayAnime.c_str(), move_speed, trail_r);
}

static bool TrailToSpeed_Height(ChrHandle handle, s32& work, f32 move_speed, ChrHandle target, f32 trail_r) {
    return TrailToTarget(handle, work, target, true, false, nullptr, nullptr, nullptr, move_speed, trail_r);
}

static bool TrailToSpeed_Height_Anime(ChrHandle handle, s32& work, f32 move_speed, ChrHandle target,
                                      f32 trail_r, as::string walkAnime, as::string runAnime,
                                      as::string stayAnime, bool always_walk) {
    return TrailToTarget(handle, work, target, true, always_walk, walkAnime.c_str(), runAnime.c_str(),
                         stayAnime.c_str(), move_speed, trail_r);
}

static void WalkDistanceMSec_Anime(ChrHandle handle, f32 move_msec, f32 dist, as::string walkAnime,
                                   as::string runAnime, bool always_walk) {
    WalkDistanceMSecCore(handle, move_msec, dist, always_walk, walkAnime.c_str(), runAnime.c_str());
}

static void WalkDistanceMSec(ChrHandle handle, f32 move_msec, f32 dist) {
    WalkDistanceMSecCore(handle, move_msec, dist, false, nullptr, nullptr);
}

static void WalkDistance_Anime(ChrHandle handle, f32 dist, as::string walkAnime, as::string runAnime,
                               bool always_walk) {
    WalkDistanceCore(handle, always_walk, walkAnime.c_str(), runAnime.c_str(), dist);
}

static void WalkDistance(ChrHandle handle, f32 dist) {
    WalkDistanceCore(handle, false, nullptr, nullptr, dist);
}

static void WalkToMSec_FixDir_Anime(ChrHandle handle, f32 move_msec, math::Vec3 pos, as::string walkAnime,
                                    as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, pos, nullptr, false, always_walk, walkAnime.c_str(), runAnime.c_str(), true,
                 move_msec);
}

static void WalkToMSec_FixDir(ChrHandle handle, f32 move_msec, math::Vec3 pos) {
    WalkMSecCore(handle, pos, nullptr, false, false, nullptr, nullptr, true, move_msec);
}

static void WalkToMSec_Height_Anime(ChrHandle handle, f32 move_msec, math::RoundedNonuniformSpline& rnsPos,
                                    as::string walkAnime, as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, math::Vec3Static::Zero(), &rnsPos, true, always_walk, walkAnime.c_str(),
                 runAnime.c_str(), false, move_msec);
}

static void WalkToMSec_Height(ChrHandle handle, f32 move_msec, math::RoundedNonuniformSpline& rnsPos) {
    WalkMSecCore(handle, math::Vec3Static::Zero(), &rnsPos, true, false, nullptr, nullptr, false, move_msec);
}

static void WalkToMSec_Height_Anime(ChrHandle handle, f32 move_msec, const math::Vec3& pos,
                                    as::string walkAnime, as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, pos, nullptr, true, always_walk, walkAnime.c_str(), runAnime.c_str(), false,
                 move_msec);
}

static void WalkToMSec_Height(ChrHandle handle, f32 move_msec, const math::Vec3& pos) {
    WalkMSecCore(handle, pos, nullptr, true, false, nullptr, nullptr, false, move_msec);
}

static void WalkToMSec_Anime(ChrHandle handle, f32 move_msec, math::RoundedNonuniformSpline& rnsPos,
                             as::string walkAnime, as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, math::Vec3Static::Zero(), &rnsPos, false, always_walk, walkAnime.c_str(),
                 runAnime.c_str(), false, move_msec);
}

static void WalkToMSec(ChrHandle handle, f32 move_msec, math::RoundedNonuniformSpline& rnsPos) {
    WalkMSecCore(handle, math::Vec3Static::Zero(), &rnsPos, false, false, nullptr, nullptr, false, move_msec);
}

static void WalkToMSec_Anime(ChrHandle handle, f32 move_msec, math::Vec3 pos, as::string walkAnime,
                             as::string runAnime, bool always_walk) {
    WalkMSecCore(handle, pos, nullptr, false, always_walk, walkAnime.c_str(), runAnime.c_str(), false,
                 move_msec);
}

static void WalkToMSec(ChrHandle handle, f32 move_msec, math::Vec3 pos) {
    WalkMSecCore(handle, pos, nullptr, false, false, nullptr, nullptr, false, move_msec);
}

static void WalkTo_Height_Anime(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                                as::string walkAnime, as::string runAnime, bool always_walk) {
    WalkCore(handle, math::Vec3Static::Zero(), &rnsPos, true, always_walk, walkAnime.c_str(),
             runAnime.c_str());
}

static void WalkTo_Height(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos) {
    WalkCore(handle, math::Vec3Static::Zero(), &rnsPos, true, false, nullptr, nullptr);
}

static void WalkTo_Height_Anime(ChrHandle handle, const math::Vec3& pos, as::string walkAnime,
                                as::string runAnime, bool always_walk) {
    WalkCore(handle, pos, nullptr, true, always_walk, walkAnime.c_str(), runAnime.c_str());
}

static void WalkTo_Height(ChrHandle handle, const math::Vec3& pos) {
    WalkCore(handle, pos, nullptr, true, false, nullptr, nullptr);
}

static void WalkTo(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos) {
    WalkCore(handle, math::Vec3Static::Zero(), &rnsPos, false, false, nullptr, nullptr);
}

static void WalkTo_Anime(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, as::string walkAnime,
                         as::string runAnime, bool always_walk) {
    WalkCore(handle, math::Vec3Static::Zero(), &rnsPos, false, always_walk, walkAnime.c_str(),
             runAnime.c_str());
}

static void WalkTo_Anime(ChrHandle handle, const math::Vec3& pos, as::string walkAnime, as::string runAnime,
                         bool always_walk) {
    WalkCore(handle, pos, nullptr, false, always_walk, walkAnime.c_str(), runAnime.c_str());
}

static void WalkTo(ChrHandle handle, const math::Vec3& pos) {
    WalkCore(handle, pos, nullptr, false, false, nullptr, nullptr);
}

static void JumpToMSec_EventFall(ChrHandle handle, f32 move_msec, const math::Vec3& ePos, f32 _height) {
    JumpCore(handle, move_msec, _height, ePos, 0, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpToMSec_FreeFall(ChrHandle handle, f32 move_msec, const math::Vec3& ePos, f32 _height,
                                bool _safety_abyss) {
    JumpCore(handle, move_msec, _height, ePos, 0, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpToMSec(ChrHandle handle, f32 move_msec, const math::Vec3& ePos, f32 _height) {
    JumpCore(handle, move_msec, _height, ePos, 0, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpFallTo_EventFall(ChrHandle handle, math::Vec3& ePos) {
    JumpCore(handle, 0.0f, 0.0f, ePos, 2, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpFallTo_FreeFall(ChrHandle handle, math::Vec3& ePos, bool _safety_abyss) {
    JumpCore(handle, 0.0f, 0.0f, ePos, 2, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpFallTo(ChrHandle handle, math::Vec3& ePos) {
    JumpCore(handle, 0.0f, 0.0f, ePos, 2, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpUpTo(ChrHandle handle, math::Vec3& ePos) {
    JumpCore(handle, 0.0f, 0.0f, ePos, 1, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpTo_Speed_EventFall(ChrHandle handle, math::Vec3& ePos, f32 _height, f32 speed) {
    JumpCore(handle, 0.0f, _height, ePos, 0, false, true, speed, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

// The script declares both flags as _safety_y_dist_abyss.
static void JumpTo_Speed_FreeFall_SafetyAbyss_ColIgnoreFlag(ChrHandle handle, math::Vec3& ePos, f32 _height,
                                                            f32 speed, bool safety_abyss, bool safety_y_dist_abyss,
                                                            f32 abyss_y_dist, f32 abyss_y, u64 ignore_flag) {
    JumpCore(handle, 0.0f, _height, ePos, 0, true, safety_abyss, speed, safety_y_dist_abyss, abyss_y_dist,
                  abyss_y, ignore_flag);
}

static void JumpTo_Speed_FreeFall(ChrHandle handle, math::Vec3& ePos, f32 _height, f32 speed,
                                  bool _safety_abyss) {
    JumpCore(handle, 0.0f, _height, ePos, 0, true, _safety_abyss, speed, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpTo_Speed(ChrHandle handle, math::Vec3& ePos, f32 _height, f32 speed) {
    JumpCore(handle, 0.0f, _height, ePos, 0, false, true, speed, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpTo_FreeFallIgnoreFlag(ChrHandle handle, math::Vec3& ePos, f32 _height, bool _safety_abyss,
                                      u64 ignore_flag) {
    JumpCore(handle, 0.0f, _height, ePos, 0, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
                  ignore_flag);
}

static void JumpTo_EventFall(ChrHandle handle, math::Vec3& ePos, f32 _height) {
    JumpCore(handle, 0.0f, _height, ePos, 0, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpTo_FreeFall(ChrHandle handle, math::Vec3& ePos, f32 _height, bool _safety_abyss) {
    JumpCore(handle, 0.0f, _height, ePos, 0, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpTo_IgnoreFlag(ChrHandle handle, math::Vec3& ePos, f32 _height, u64 ignore_flag) {
    JumpCore(handle, 0.0f, _height, ePos, 0, false, true, 0.3f, false, 1000.0f, -1000.0f, ignore_flag);
}

static void JumpTo(ChrHandle handle, math::Vec3& ePos, f32 _height) {
    JumpCore(handle, 0.0f, _height, ePos, 0, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpToMSec_IgnoreFlag(ChrHandle handle, f32 move_msec, const math::Vec3& ePos, f32 _height,
                                  u64 ignore_flag) {
    JumpCore(handle, move_msec, _height, ePos, 0, false, true, 0.3f, false, 1000.0f, -1000.0f, ignore_flag);
}

static void JumpUpToMSec(ChrHandle handle, f32 move_msec, const math::Vec3& ePos) {
    JumpCore(handle, move_msec, 0.0f, ePos, 1, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpUpToMSec_IgnoreFlag(ChrHandle handle, f32 move_msec, const math::Vec3& ePos,
                                    u64 ignore_flag) {
    JumpCore(handle, move_msec, 0.0f, ePos, 1, false, true, 0.3f, false, 1000.0f, -1000.0f, ignore_flag);
}

static void JumpFallToMSec(ChrHandle handle, f32 move_msec, const math::Vec3& ePos) {
    JumpCore(handle, move_msec, 0.0f, ePos, 2, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpFallToMSec_IgnoreFlag(ChrHandle handle, f32 move_msec, const math::Vec3& ePos,
                                      u64 ignore_flag) {
    JumpCore(handle, move_msec, 0.0f, ePos, 2, false, true, 0.3f, false, 1000.0f, -1000.0f, ignore_flag);
}

static void JumpFallToMSec_FreeFall(ChrHandle handle, f32 move_msec, const math::Vec3& ePos,
                                    bool _safety_abyss) {
    JumpCore(handle, move_msec, 0.0f, ePos, 2, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpFallToMSec_EventFall(ChrHandle handle, f32 move_msec, const math::Vec3& ePos) {
    JumpCore(handle, move_msec, 0.0f, ePos, 2, false, true, 0.3f, false, 1000.0f, -1000.0f,
             COL_FLAG_IGNORE_NPC_MASK);
}

static void JumpFallToMSec_FreeFallIgnoreFlag(ChrHandle handle, f32 move_msec, const math::Vec3& ePos,
                                              bool _safety_abyss, u64 ignore_flag) {
    JumpCore(handle, move_msec, 0.0f, ePos, 2, true, _safety_abyss, 0.3f, false, 1000.0f, -1000.0f,
                  ignore_flag);
}

// The time a move to the target takes at the character's move speed; 0 when it has none or the
// native was called again.
static f32 MoveMsec(ChrHandle handle, f32 tx, f32 ty, f32 tz) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return (math::Vec3(tx, ty, tz) - handle->m_Position).Length() / speed * FRAME_TO_MSEC;
}

// The time a move to the target takes at the character's move speed; 0 when it has none or the
// native was called again.
static f32 MoveMsecX(ChrHandle handle, f32 tx) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return std::fabs(tx - handle->m_Position.get_x()) / speed * FRAME_TO_MSEC;
}

// The time a move to the target takes at the character's move speed; 0 when it has none or the
// native was called again.
static f32 MoveMsecY(ChrHandle handle, f32 ty) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return std::fabs(ty - handle->m_Position.get_y()) / speed * FRAME_TO_MSEC;
}

// The time a move to the target takes at the character's move speed; 0 when it has none or the
// native was called again.
static f32 MoveMsecZ(ChrHandle handle, f32 tz) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return std::fabs(tz - handle->m_Position.get_z()) / speed * FRAME_TO_MSEC;
}

// The time a move to the target takes at the character's move speed; 0 when it has none or the
// native was called again.
static f32 MoveMsec(ChrHandle handle, math::Vec3 pos) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return (pos - handle->m_Position).Length() / speed * FRAME_TO_MSEC;
}

// The time a move to the target in the XZ plane takes at the character's move speed; 0 when it
// has none or the native was called again.
static f32 MoveMsecXZ(ChrHandle handle, math::Vec3 pos) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return (pos - handle->m_Position).XZ_Length() / speed * FRAME_TO_MSEC;
}

// The time a move along the spline takes at the character's move speed; 0 when it has none or
// the native was called again.
static f32 MoveMsec(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos) {
    f32 speed = handle->m_MoveSpeed;
    if (speed <= 0.0f || !as::Context::running()->isFirstCall()) {
        return 0.0f;
    }
    return rnsPos.getLength(14) / speed * FRAME_TO_MSEC;
}

static void MovePos_Speed(ChrHandle handle, f32 tx, f32 ty, f32 tz, s32 type, f32 pow) {
    MovePosByType(0, handle, nullptr, type, tx, ty, tz, MoveMsec(handle, tx, ty, tz), ChrHandle(), pow);
}

static void MovePos_Speed(ChrHandle handle, f32 tx, f32 ty, f32 tz, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(0, handle, nullptr, rns, tx, ty, tz, MoveMsec(handle, tx, ty, tz), ChrHandle());
}

static void MovePos_Speed(ChrHandle handle, f32 tx, f32 ty, f32 tz, CScriptArray& bezier_array) {
    MovePosByEasingList(0, handle, nullptr, bezier_array, tx, ty, tz, MoveMsec(handle, tx, ty, tz),
                        ChrHandle());
}

static void MovePos_Speed(ChrHandle handle, f32 tx, f32 ty, f32 tz, math::bezier::EasingParam& bezier) {
    MovePosByEasing(0, handle, nullptr, bezier, tx, ty, tz, MoveMsec(handle, tx, ty, tz), ChrHandle());
}

static void MovePos_Speed(ChrHandle handle, const math::Vec3& pos, s32 type, f32 pow) {
    MovePosByType(0, handle, nullptr, type, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsec(handle, pos),
                  ChrHandle(), pow);
}

static void MovePos_Speed(ChrHandle handle, const math::Vec3& pos, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(0, handle, nullptr, rns, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsec(handle, pos),
                    ChrHandle());
}

static void MovePos_Speed(ChrHandle handle, const math::Vec3& pos, CScriptArray& bezier_array) {
    MovePosByEasingList(0, handle, nullptr, bezier_array, pos.get_x(), pos.get_y(), pos.get_z(),
                        MoveMsec(handle, pos), ChrHandle());
}

static void MovePos_Speed(ChrHandle handle, const math::Vec3& pos, math::bezier::EasingParam& bezier) {
    MovePosByEasing(0, handle, nullptr, bezier, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsec(handle, pos),
                    ChrHandle());
}

static void MovePos_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, s32 type, f32 pow) {
    MovePosByType(0, handle, &rnsPos, type, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), ChrHandle(), pow);
}

static void MovePos_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                          math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(0, handle, &rnsPos, rns, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), ChrHandle());
}

static void MovePos_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, CScriptArray& bezier_array) {
    MovePosByEasingList(0, handle, &rnsPos, bezier_array, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos),
                        ChrHandle());
}

static void MovePos_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                          math::bezier::EasingParam& bezier) {
    MovePosByEasing(0, handle, &rnsPos, bezier, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), ChrHandle());
}

static void MovePosX_Speed(ChrHandle handle, f32 tx, s32 type, f32 pow) {
    MovePosByType(2, handle, nullptr, type, tx, 0.0f, 0.0f, MoveMsecX(handle, tx), ChrHandle(), pow);
}

static void MovePosX_Speed(ChrHandle handle, f32 tx, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(2, handle, nullptr, rns, tx, 0.0f, 0.0f, MoveMsecX(handle, tx), ChrHandle());
}

static void MovePosX_Speed(ChrHandle handle, f32 tx, CScriptArray& bezier_array) {
    MovePosByEasingList(2, handle, nullptr, bezier_array, tx, 0.0f, 0.0f, MoveMsecX(handle, tx), ChrHandle());
}

static void MovePosX_Speed(ChrHandle handle, f32 tx, math::bezier::EasingParam& bezier) {
    MovePosByEasing(2, handle, nullptr, bezier, tx, 0.0f, 0.0f, MoveMsecX(handle, tx), ChrHandle());
}

static void MovePosY_Speed(ChrHandle handle, f32 ty, s32 type, f32 pow) {
    MovePosByType(3, handle, nullptr, type, 0.0f, ty, 0.0f, MoveMsecY(handle, ty), ChrHandle(), pow);
}

static void MovePosY_Speed(ChrHandle handle, f32 ty, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(3, handle, nullptr, rns, 0.0f, ty, 0.0f, MoveMsecY(handle, ty), ChrHandle());
}

static void MovePosY_Speed(ChrHandle handle, f32 ty, CScriptArray& bezier_array) {
    MovePosByEasingList(3, handle, nullptr, bezier_array, 0.0f, ty, 0.0f, MoveMsecY(handle, ty), ChrHandle());
}

static void MovePosY_Speed(ChrHandle handle, f32 ty, math::bezier::EasingParam& bezier) {
    MovePosByEasing(3, handle, nullptr, bezier, 0.0f, ty, 0.0f, MoveMsecY(handle, ty), ChrHandle());
}

static void MovePosZ_Speed(ChrHandle handle, f32 tz, s32 type, f32 pow) {
    MovePosByType(4, handle, nullptr, type, 0.0f, 0.0f, tz, MoveMsecZ(handle, tz), ChrHandle(), pow);
}

static void MovePosZ_Speed(ChrHandle handle, f32 tz, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(4, handle, nullptr, rns, 0.0f, 0.0f, tz, MoveMsecZ(handle, tz), ChrHandle());
}

static void MovePosZ_Speed(ChrHandle handle, f32 tz, CScriptArray& bezier_array) {
    MovePosByEasingList(4, handle, nullptr, bezier_array, 0.0f, 0.0f, tz, MoveMsecZ(handle, tz), ChrHandle());
}

static void MovePosZ_Speed(ChrHandle handle, f32 tz, math::bezier::EasingParam& bezier) {
    MovePosByEasing(4, handle, nullptr, bezier, 0.0f, 0.0f, tz, MoveMsecZ(handle, tz), ChrHandle());
}

static void MovePos(ChrHandle handle, const math::Vec3& pos, f32 msec, s32 type, f32 pow) {
    MovePosByType(0, handle, nullptr, type, pos.get_x(), pos.get_y(), pos.get_z(), msec, ChrHandle(), pow);
}

static void MovePos(ChrHandle handle, const math::Vec3& pos, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(0, handle, nullptr, rns, pos.get_x(), pos.get_y(), pos.get_z(), msec, ChrHandle());
}

static void MovePos(ChrHandle handle, const math::Vec3& pos, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(0, handle, nullptr, bezier_array, pos.get_x(), pos.get_y(), pos.get_z(), msec,
                        ChrHandle());
}

static void MovePos(ChrHandle handle, const math::Vec3& pos, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(0, handle, nullptr, bezier, pos.get_x(), pos.get_y(), pos.get_z(), msec, ChrHandle());
}

static void MovePos(ChrHandle handle, ChrHandle target, const math::Vec3& pos, f32 msec, s32 type, f32 pow) {
    MovePosByType(0, handle, nullptr, type, pos.get_x(), pos.get_y(), pos.get_z(), msec, target, pow);
}

static void MovePos(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, s32 type, f32 pow) {
    MovePosByType(0, handle, &rnsPos, type, 0.0f, 0.0f, 0.0f, msec, ChrHandle(), pow);
}

static void MovePos(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                    math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(0, handle, &rnsPos, rns, 0.0f, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePos(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                    CScriptArray& bezier_array) {
    MovePosByEasingList(0, handle, &rnsPos, bezier_array, 0.0f, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePos(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                    math::bezier::EasingParam& bezier) {
    MovePosByEasing(0, handle, &rnsPos, bezier, 0.0f, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePosX(ChrHandle handle, f32 tx, f32 msec, s32 type, f32 pow) {
    MovePosByType(2, handle, nullptr, type, tx, 0.0f, 0.0f, msec, ChrHandle(), pow);
}

static void MovePosY(ChrHandle handle, f32 ty, f32 msec, s32 type, f32 pow) {
    MovePosByType(3, handle, nullptr, type, 0.0f, ty, 0.0f, msec, ChrHandle(), pow);
}

static void MovePosX(ChrHandle handle, f32 tx, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(2, handle, nullptr, bezier, tx, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePosX(ChrHandle handle, f32 tx, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(2, handle, nullptr, bezier_array, tx, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePosX(ChrHandle handle, f32 tx, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(2, handle, nullptr, rns, tx, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePosY(ChrHandle handle, f32 ty, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(3, handle, nullptr, rns, 0.0f, ty, 0.0f, msec, ChrHandle());
}

static void MovePosY(ChrHandle handle, f32 ty, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(3, handle, nullptr, bezier_array, 0.0f, ty, 0.0f, msec, ChrHandle());
}

static void MovePosY(ChrHandle handle, f32 ty, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(3, handle, nullptr, bezier, 0.0f, ty, 0.0f, msec, ChrHandle());
}

static void MovePosZ(ChrHandle handle, f32 tz, f32 msec, s32 type, f32 pow) {
    MovePosByType(4, handle, nullptr, type, 0.0f, 0.0f, tz, msec, ChrHandle(), pow);
}

static void MovePosZ(ChrHandle handle, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(4, handle, nullptr, rns, 0.0f, 0.0f, tz, msec, ChrHandle());
}

static void MovePosZ(ChrHandle handle, f32 tz, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(4, handle, nullptr, bezier_array, 0.0f, 0.0f, tz, msec, ChrHandle());
}

static void MovePosZ(ChrHandle handle, f32 tz, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(4, handle, nullptr, bezier, 0.0f, 0.0f, tz, msec, ChrHandle());
}

static void MovePosXZ(ChrHandle handle, f32 tx, f32 tz, f32 msec, s32 type, f32 pow) {
    MovePosByType(1, handle, nullptr, type, tx, 0.0f, tz, msec, ChrHandle(), pow);
}

static void MovePosXZ(ChrHandle handle, f32 tx, f32 tz, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(1, handle, nullptr, rns, tx, 0.0f, tz, msec, ChrHandle());
}

static void MovePosXZ(ChrHandle handle, f32 tx, f32 tz, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(1, handle, nullptr, bezier_array, tx, 0.0f, tz, msec, ChrHandle());
}

static void MovePosXZ(ChrHandle handle, f32 tx, f32 tz, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(1, handle, nullptr, bezier, tx, 0.0f, tz, msec, ChrHandle());
}

static void MovePosXZ(ChrHandle handle, const math::Vec3& pos, f32 msec, s32 type, f32 pow) {
    MovePosByType(1, handle, nullptr, type, pos.get_x(), pos.get_y(), pos.get_z(), msec, ChrHandle(), pow);
}

static void MovePosXZ(ChrHandle handle, const math::Vec3& pos, f32 msec, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(1, handle, nullptr, rns, pos.get_x(), pos.get_y(), pos.get_z(), msec, ChrHandle());
}

static void MovePosXZ(ChrHandle handle, const math::Vec3& pos, f32 msec, CScriptArray& bezier_array) {
    MovePosByEasingList(1, handle, nullptr, bezier_array, pos.get_x(), pos.get_y(), pos.get_z(), msec,
                        ChrHandle());
}

static void MovePosXZ(ChrHandle handle, const math::Vec3& pos, f32 msec, math::bezier::EasingParam& bezier) {
    MovePosByEasing(1, handle, nullptr, bezier, pos.get_x(), pos.get_y(), pos.get_z(), msec, ChrHandle());
}

static void MovePosXZ(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec, s32 type, f32 pow) {
    MovePosByType(1, handle, &rnsPos, type, 0.0f, 0.0f, 0.0f, msec, ChrHandle(), pow);
}

static void MovePosXZ(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                      math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(1, handle, &rnsPos, rns, 0.0f, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePosXZ(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                      CScriptArray& bezier_array) {
    MovePosByEasingList(1, handle, &rnsPos, bezier_array, 0.0f, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePosXZ(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, f32 msec,
                      math::bezier::EasingParam& bezier) {
    MovePosByEasing(1, handle, &rnsPos, bezier, 0.0f, 0.0f, 0.0f, msec, ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, f32 tx, f32 tz, s32 type, f32 pow) {
    MovePosByType(1, handle, nullptr, type, tx, 0.0f, tz, MoveMsecXZ(handle, math::Vec3(tx, 0.0f, tz)),
                  ChrHandle(), pow);
}

static void MovePosXZ_Speed(ChrHandle handle, f32 tx, f32 tz, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(1, handle, nullptr, rns, tx, 0.0f, tz, MoveMsecXZ(handle, math::Vec3(tx, 0.0f, tz)),
                    ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, f32 tx, f32 tz, CScriptArray& bezier_array) {
    MovePosByEasingList(1, handle, nullptr, bezier_array, tx, 0.0f, tz,
                        MoveMsecXZ(handle, math::Vec3(tx, 0.0f, tz)), ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, f32 tx, f32 tz, math::bezier::EasingParam& bezier) {
    MovePosByEasing(1, handle, nullptr, bezier, tx, 0.0f, tz, MoveMsecXZ(handle, math::Vec3(tx, 0.0f, tz)),
                    ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, const math::Vec3& pos, s32 type, f32 pow) {
    MovePosByType(1, handle, nullptr, type, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsecXZ(handle, pos),
                  ChrHandle(), pow);
}

static void MovePosXZ_Speed(ChrHandle handle, const math::Vec3& pos, math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(1, handle, nullptr, rns, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsecXZ(handle, pos),
                    ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, const math::Vec3& pos, CScriptArray& bezier_array) {
    MovePosByEasingList(1, handle, nullptr, bezier_array, pos.get_x(), pos.get_y(), pos.get_z(),
                        MoveMsecXZ(handle, pos), ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, const math::Vec3& pos, math::bezier::EasingParam& bezier) {
    MovePosByEasing(1, handle, nullptr, bezier, pos.get_x(), pos.get_y(), pos.get_z(), MoveMsecXZ(handle, pos),
                    ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos, s32 type, f32 pow) {
    MovePosByType(1, handle, &rnsPos, type, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), ChrHandle(), pow);
}

static void MovePosXZ_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                            math::RoundedNonuniformSpline& rns) {
    MovePosBySpline(1, handle, &rnsPos, rns, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                            CScriptArray& bezier_array) {
    MovePosByEasingList(1, handle, &rnsPos, bezier_array, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos),
                        ChrHandle());
}

static void MovePosXZ_Speed(ChrHandle handle, math::RoundedNonuniformSpline& rnsPos,
                            math::bezier::EasingParam& bezier) {
    MovePosByEasing(1, handle, &rnsPos, bezier, 0.0f, 0.0f, 0.0f, MoveMsec(handle, rnsPos), ChrHandle());
}

// Script constants (registered by address).
static math::Vec3 JUMP_STAY_POS(0.0f, -1000000.0f, 0.0f);

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN void VerticalJumpTo(ChrHandle, f32, const math::Vec3&, f32, f32, f32, s32, s32);
HIDDEN void VerticalJumpToEx(ChrHandle, f32, const math::Vec3&, f32, f32, f32, f32, f32, s32, s32, s32, s32);
HIDDEN void VerticalJumpToMSec(ChrHandle, f32, const math::Vec3&, f32, f32, f32, s32, s32);
HIDDEN void VerticalJumpToMSecEx(ChrHandle, f32, const math::Vec3&, f32, f32, f32, f32, f32, s32, s32, s32,
                                 s32);
HIDDEN void JumpSubFirst(ChrHandle);
HIDDEN void JumpSubTop(ChrHandle);
HIDDEN void JumpSubLanding(ChrHandle);
HIDDEN void _FlyPos(const ChrHandle&, const math::Vec3&, f32, f32, bool, f32, f32, s32, bool);

// A flight at the speed `spd` or over `ms` milliseconds; the QuickNext natives let _FlyPos go
// straight on to the next move.
static void FlyPos(const ChrHandle& handle, const math::Vec3& tpos, f32 spd, bool fixedDir, f32 mode, f32 slide,
                   s32 type, bool syncAnime) {
    as::Context::current()->m_NativeWork2.refBool() = false;
    _FlyPos(handle, tpos, spd, 0.0f, fixedDir, mode, slide, type, syncAnime);
}

static void FlyPosMsec(const ChrHandle& handle, const math::Vec3& tpos, f32 ms, bool fixedDir, f32 mode,
                       f32 slide, s32 type, bool syncAnime) {
    as::Context::current()->m_NativeWork2.refBool() = false;
    _FlyPos(handle, tpos, 0.0f, ms, fixedDir, mode, slide, type, syncAnime);
}

static void FlyPosQuickNext(const ChrHandle& handle, const math::Vec3& tpos, f32 spd, bool fixedDir, f32 mode,
                            f32 slide, s32 type, bool syncAnime) {
    as::Context::current()->m_NativeWork2.refBool() = true;
    _FlyPos(handle, tpos, spd, 0.0f, fixedDir, mode, slide, type, syncAnime);
}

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
static as::RegisterGlobalFunction s_TrailTo("chr", asFUNCTIONPR(TrailTo, (ChrHandle, s32 &work, const math::Vec3&, f32), bool), "bool TrailTo(Handle handle, s32 &work, const math::Vec3& pos, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailTo_Anime("chr", asFUNCTIONPR(TrailTo_Anime, (ChrHandle, s32 &work, const math::Vec3&, f32, as::string, as::string, as::string, bool), bool), "bool TrailTo_Anime(Handle handle, s32 &work, const math::Vec3& pos, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailTo2("chr", asFUNCTIONPR(TrailTo, (ChrHandle, s32 &work, ChrHandle, f32), bool), "bool TrailTo(Handle handle, s32 &work, Handle target, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailTo_Anime2("chr", asFUNCTIONPR(TrailTo_Anime, (ChrHandle, s32 &work, ChrHandle, f32, as::string, as::string, as::string, bool), bool), "bool TrailTo_Anime(Handle handle, s32 &work, Handle target, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailTo_Height("chr", asFUNCTIONPR(TrailTo_Height, (ChrHandle, s32 &work, const math::Vec3&, f32), bool), "bool TrailTo_Height(Handle handle, s32 &work, const math::Vec3& pos, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailTo_Height_Anime("chr", asFUNCTIONPR(TrailTo_Height_Anime, (ChrHandle, s32 &work, const math::Vec3&, f32, as::string, as::string, as::string, bool), bool), "bool TrailTo_Height_Anime(Handle handle, s32 &work, const math::Vec3& pos, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailTo_Height2("chr", asFUNCTIONPR(TrailTo_Height, (ChrHandle, s32 &work, ChrHandle, f32), bool), "bool TrailTo_Height(Handle handle, s32 &work, Handle target, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailTo_Height_Anime2("chr", asFUNCTIONPR(TrailTo_Height_Anime, (ChrHandle, s32 &work, ChrHandle, f32, as::string, as::string, as::string, bool), bool), "bool TrailTo_Height_Anime(Handle handle, s32 &work, Handle target, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailToSpeed("chr", asFUNCTIONPR(TrailToSpeed, (ChrHandle, s32 &work, f32, const math::Vec3&, f32), bool), "bool TrailToSpeed(Handle handle, s32 &work, f32 move_speed, const math::Vec3& pos, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailToSpeed_Anime("chr", asFUNCTIONPR(TrailToSpeed_Anime, (ChrHandle, s32 &work, f32, const math::Vec3&, f32, as::string, as::string, as::string, bool), bool), "bool TrailToSpeed_Anime(Handle handle, s32 &work, f32 move_speed, const math::Vec3& pos, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailToSpeed2("chr", asFUNCTIONPR(TrailToSpeed, (ChrHandle, s32 &work, f32, ChrHandle, f32), bool), "bool TrailToSpeed(Handle handle, s32 &work, f32 move_speed, Handle target, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailToSpeed_Anime2("chr", asFUNCTIONPR(TrailToSpeed_Anime, (ChrHandle, s32 &work, f32, ChrHandle, f32, as::string, as::string, as::string, bool), bool), "bool TrailToSpeed_Anime(Handle handle, s32 &work, f32 move_speed, Handle target, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailToSpeed_Height("chr", asFUNCTIONPR(TrailToSpeed_Height, (ChrHandle, s32 &work, f32, const math::Vec3&, f32), bool), "bool TrailToSpeed_Height(Handle handle, s32 &work, f32 move_speed, const math::Vec3& pos, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailToSpeed_Height_Anime("chr", asFUNCTIONPR(TrailToSpeed_Height_Anime, (ChrHandle, s32 &work, f32, const math::Vec3&, f32, as::string, as::string, as::string, bool), bool), "bool TrailToSpeed_Height_Anime(Handle handle, s32 &work, f32 move_speed, const math::Vec3& pos, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
static as::RegisterGlobalFunction s_TrailToSpeed_Height2("chr", asFUNCTIONPR(TrailToSpeed_Height, (ChrHandle, s32 &work, f32, ChrHandle, f32), bool), "bool TrailToSpeed_Height(Handle handle, s32 &work, f32 move_speed, Handle target, f32 trail_r)");
static as::RegisterGlobalFunction s_TrailToSpeed_Height_Anime2("chr", asFUNCTIONPR(TrailToSpeed_Height_Anime, (ChrHandle, s32 &work, f32, ChrHandle, f32, as::string, as::string, as::string, bool), bool), "bool TrailToSpeed_Height_Anime(Handle handle, s32 &work, f32 move_speed, Handle target, f32 trail_r, string walkAnime, string runAnime, string stayAnime, bool always_walk = false)");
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
