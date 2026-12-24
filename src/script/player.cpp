// The script namespace `player`: Mario on the field (what he may do, his hammer, damage, game
// over and the side being played).

#include <algorithm>
#include <cmath>
#include <cstring>
#include <deque>
#include <numeric>
#include <string_view>
#include <vector>

#include "fake.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "as/string.h"
#include "collision/dbg/debug_flag.h"
#include "collision/hit/hit_info.h"
#include "global/c_collision_scene.h"
#include "gfx/models/default_obj.h"
#include "gfx/script_targets.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "script/danger_material.h"
#include "script/game.h"
#include "ui/hud/balloon.h"
#include "ui/manager.h"
#include "ui/hud/hud.h"
#include "version.h"
#include "wld/chr/pera_calculator.h"
#include "wld/chr/handle.h"
#include "wld/chr/hit_part.h"
#include "wld/fld/manager.h"
#include "wld/fld/mobj/mobj.h"
#include "wld/fld/npc/npc.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/handle.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/state.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/res.h"

using wld::fld::player::GetMario;
using wld::fld::player::Player;

/** The entry of wld::chr::s_jumpData named `name`, or null. */
static const wld::chr::JumpData* FindJumpData(const char* name) {
    const wld::chr::JumpData* data = static_cast<const wld::chr::JumpData*>(
        g_Wld->m_ChrData.getAs<wld::res::ResElf>()->getSymbol("wld::chr::s_jumpData"));
    if (data != nullptr) {
        for (;; data++) {
            if (data->name == nullptr) {
                data = nullptr;
                break;
            }
            if (std::strcmp(data->name, name) == 0) {
                break;
            }
        }
    }
    return data;
}

/** Whether ground of the material `kind` is no place for Mario to come back to. */
static inline bool IsRecoverDangerKind(u8 kind) {
    switch (kind) {
    case DANGER_MATERIAL_LAVA:
    case DANGER_MATERIAL_OIL:
    case DANGER_MATERIAL_THORN:
    case DANGER_MATERIAL_REALOIL:
    case DANGER_MATERIAL_WATERDEEP:
        return true;
    default:
        return false;
    }
}

/** Whether there is floor on the way from `start` down to `end`, looked for in steps of 5. */
// FAKE: always_inline: the game has the walk inlined in all five places. The hint on each result decides where
// the code for a hit stands: after the last step for the first walk, after the first step for the others.
template <bool ExpectHit>
static inline __attribute__((always_inline)) bool CheckFloorSegmentWalk(const math::Vec3& start, const math::Vec3& end,
                                                                        CollisionResult* result) {
    math::Vec3 dir = end - start;
    if (!dir.Normalize()) {
        dir = math::Vec3(0.0f, -1.0f, 0.0f);
    }
    CollisionSegment segment;
    segment.m_Start = start;
    segment.m_End = segment.m_Start;
    bool hit = false;
// Kept (possibly original): the loop is unrolled as in the game.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 11; i++) {
        if (!(segment.m_End.get_y() > end.get_y())) {
            break;
        }
        segment.m_End += dir * 5.0f;
        bool isHit = g_CollisionScene->checkSegment(result, segment, IsNotFloorFace);
        // FAKE: branch hint: it decides which side of the test comes first.
        if (ExpectHit ? __builtin_expect_with_probability(isHit, true, 0.53)
                      : __builtin_expect_with_probability(isHit, false, 0.5000002)) {
            hit = true;
            break;
        }
        segment.m_Start = segment.m_End;
        segment.m_Start -= dir * 0.1f;
    }
    return hit;
}

/** Whether the ground under `pos` is no place for Mario to come back to. */
bool CheckRecoverPos(math::Vec3 pos) {
    {
        CollisionResult result;
        math::Vec3 start;
        start = pos;
        math::Vec3 end;
        end = pos + math::Vec3(0.0f, -20.0f, 0.0f);
        if (!CheckFloorSegmentWalk<false>(start, end, &result)) {
            return false;
        }
        pos = result.m_Hit.m_Pos;
    }
    {
        CollisionResult result;
        math::Vec3 start;
        start = pos + math::Vec3(-0.5f, 0.0f, -0.5f);
        math::Vec3 end;
        end = pos + math::Vec3(-0.5f, -20.0f, -0.5f);
        if (CheckFloorSegmentWalk<true>(start, end, &result) && result.m_Hit.m_Pos.get_y() > pos.get_y()) {
            pos.set_y(result.m_Hit.m_Pos.get_y());
        }
    }
    {
        CollisionResult result;
        math::Vec3 start;
        start = pos + math::Vec3(0.5f, 0.0f, 0.5f);
        math::Vec3 end;
        end = pos + math::Vec3(0.5f, -20.0f, 0.5f);
        if (CheckFloorSegmentWalk<true>(start, end, &result) && result.m_Hit.m_Pos.get_y() > pos.get_y()) {
            pos.set_y(result.m_Hit.m_Pos.get_y());
        }
    }
    {
        CollisionResult result;
        math::Vec3 start;
        start = pos + math::Vec3(-0.5f, 0.0f, -0.5f);
        math::Vec3 end;
        end = pos + math::Vec3(0.5f, -20.0f, 0.5f);
        if (CheckFloorSegmentWalk<true>(start, end, &result) && result.m_Hit.m_Pos.get_y() > pos.get_y()) {
            pos.set_y(result.m_Hit.m_Pos.get_y());
        }
    }
    {
        CollisionResult result;
        math::Vec3 start;
        start = pos + math::Vec3(0.5f, 0.0f, 0.5f);
        math::Vec3 end;
        end = pos + math::Vec3(-0.5f, -20.0f, -0.5f);
        if (CheckFloorSegmentWalk<true>(start, end, &result) && result.m_Hit.m_Pos.get_y() > pos.get_y()) {
            pos.set_y(result.m_Hit.m_Pos.get_y());
        }
    }
    u8 kind = 0;
    {
        CollisionResult result;
        CollisionSegment segment;
        segment.m_Start = pos + math::Vec3(0.0f, 3.0f, 0.0f);
        segment.m_End = pos + math::Vec3(0.0f, 0.1f, 0.0f);
        if (g_CollisionScene->checkSegment(&result, segment, nullptr)) {
            FAKE_BARRIER();  // FAKE: a branch here, not a select of the kind.
            kind = static_cast<u8>(result.m_Hit.m_PartWord);
        }
    }
    if (IsRecoverDangerKind(kind)) {
        return true;
    }
    {
        CollisionResult result;
        CollisionSegment segment;
        segment.m_Start = pos + math::Vec3(0.0f, 1.5f, 0.0f);
        segment.m_End = pos + math::Vec3(0.0f, 0.1f, 0.0f);
        if (g_CollisionScene->checkSegment(&result, segment, nullptr) &&
            IsRecoverDangerKind(static_cast<u8>(result.m_Hit.m_PartWord))) {
            return true;
        }
    }
    {
        CollisionResult result;
        CollisionSegment segment;
        segment.m_Start = pos + math::Vec3(0.0f, 0.1f, 0.0f);
        segment.m_End = pos + math::Vec3(0.0f, -2.0f, 0.0f);
        if (g_CollisionScene->checkSegment(&result, segment, nullptr) &&
            IsRecoverDangerKind(static_cast<u8>(result.m_Hit.m_PartWord))) {
            return true;
        }
    }
    return false;
}

/** Whether the state is the start or end state of a mode (`start`, the end is next). */
// FAKE: a helper of its own; with `reload` the empty statement makes the compiler read the state's number
// again for the roll pair.
static inline bool IsModeState(wld::fld::player::State* state, wld::fld::player::PlayerStateId start,
                               bool reload = false) {
    if (state == nullptr) {
        return false;
    }
    if (reload) {
        // FAKE: no code; from here on the compiler may not use what it knew about `state`.
        FAKE_VALUE(state);
    }
    return state->m_Id == start || state->m_Id == start + 1;
}

/**
 * Whether the place Mario comes back to has to be checked: a fall is counted, or he is paper-thin or rolled up.
 */
// FAKE: invented helper, split out so the callers read the position at the call.
static bool IsRecoverCheckState(Player* player, bool reload = true) {
    return player->isCountedFall() || player->m_Pera->m_Type == wld::chr::PERA_SLIT ||
           IsModeState(player->m_StateManager->m_Current, wld::fld::player::STATE_SLIT_MODE_START) ||
           player->m_Pera->m_Type == wld::chr::PERA_ROLL ||
           IsModeState(player->m_StateManager->m_Current, wld::fld::player::STATE_ROLL_MODE_START, reload);
}

/** Whether Mario must not come back to `pos`. */
static bool IsNoRecoverPos(Player* player, const math::Vec3& pos) {
    if (IsRecoverCheckState(player)) {
        return CheckRecoverPos(pos);
    }
    return false;
}

// The stop and wait of the player.
namespace {

#if TTYD_VERSION >= 101
/** Whether the stop is for the damage or npc_encount event (1.0.1). */
inline bool IsEventStop(const char* name) {
    return name != nullptr && (std::strcmp(name, "npc_encount") == 0 || std::strcmp(name, "damage") == 0);
}
#endif

/**
 * Leaves the running damage or system control event, unless its script is the one that calls (then false).
 */
// FAKE: always_inline, invented helper: the game has it inlined in _StopPlayer, where the call is too rarely
// reached for clang to inline it on its own.
static inline __attribute__((always_inline)) bool LeaveDamageEvent(Player* mario) {
    if (mario->m_InDamageEvent || Player::isRunning(mario->m_DamageEvent) ||
        Player::isRunning(mario->m_SystemCtrlEvent)) {
        as::ContextHandle event = mario->getDamageEvent();
        as::Context* script = event.get();
        if (as::Context::current() == script) {
            return false;
        }
        mario->exitDamageEvent();
    }
    return true;
}

// The steps of _StopPlayer and _StopWaitPlayer (kept in the script's m_NativeWork).
static const s32 STOP_STEP_START = 0;
static const s32 STOP_STEP_END_ABILITY = 1;  // the ride or the partner's ability ends
static const s32 STOP_STEP_END_SHELL = 2;    // the partner's shell comes back
static const s32 STOP_STEP_FADE_OUT = 5;     // Mario fades out where he cannot stand (_StopPlayer)
static const s32 STOP_STEP_WAIT_DAMAGE = 5;  // the damage event ends (_StopWaitPlayer; nothing sets this step)
static const s32 STOP_STEP_FADE_IN = 6;      // and fades in at the last safe place
static const s32 STOP_STEP_REQUEST = 10;
static const s32 STOP_STEP_WAIT_STOP = 11;

/**
 * Requests the stop `name` (the context's own name when empty) once Mario stands where it can be requested
 * from; the script waits meanwhile. m_NativeWork is the step (STOP_STEP_*), m_NativeWork2 a timer of the
 * steps that wait.
 */
void _StopPlayer(as::Context* context, const char* name, bool wait_ground, bool no_move, s32 pri, bool wait_state,
                 bool no_hit, bool keepui, bool auto_fall, bool ride_off, bool no_reset) {
    s32& step = as::Context::current()->m_NativeWork.refInt();
    f32& timer = as::Context::current()->m_NativeWork2.refFloat();
#if TTYD_VERSION >= 101
    as::ContextHandle& waiting = as::Context::current()->m_NativeWorks[0].refHandle();
#else
    // 1.0.0 keeps it in the timer's own variable.
    as::ContextHandle& waiting = as::Context::current()->m_NativeWork2.refHandle();
#endif
    Player* mario = GetMario();
    wld::fld::party::Party* party = wld::fld::party::g_Manager->m_Following;
    // The menu and stick switches the stop holds while it walks the player to a stop, put back once it
    // has been requested or when the script is stopped first.
    static bool s_KeepMoveStickX;
    static bool s_KeepMoveStickY;
    static bool s_KeepMenuBy1;
    static bool s_KeepShortcutBy;
    // Where the player was put back (getRecoverPos) and where it stood as it was taken away.
    static math::Vec3 s_RecoverPos;
    static math::Vec3 s_StartPos;
    if (context->isFirstCall()) {
        step = STOP_STEP_START;
#if TTYD_VERSION >= 101
        // 1.0.1: a stop called from the damage or npc_encount event keeps the switches in the context (its
        // native work 1 to 4), not in the statics another stop may overwrite meanwhile.
        if (!IsEventStop(name)) {
            s_KeepMoveStickX = mario->m_DisableMoveStickXSys;
            s_KeepMoveStickY = mario->m_DisableMoveStickYSys;
            s_KeepMenuBy1 = mario->m_DisableMenuBy[1];
            s_KeepShortcutBy = mario->m_DisableShortcutBy;
        } else {
            context->m_NativeWorks[1].refBool() = mario->m_DisableMoveStickXSys;
            context->m_NativeWorks[2].refBool() = mario->m_DisableMoveStickYSys;
            context->m_NativeWorks[3].refBool() = mario->m_DisableMenuBy[1];
            context->m_NativeWorks[4].refBool() = mario->m_DisableShortcutBy;
        }
        mario->m_DisableMoveStickXSys = true;
        mario->m_DisableMoveStickYSys = true;
        mario->m_DisableMenuBy[1] = true;
        waiting = as::ContextHandle();
        // A stopped script puts the switches back (the menu switch twice).
        as::Context* current = as::Context::current();
        std::function<void()> onAbort = [mario, context, name] {
            // The last switch is put back after the branches, from where it was kept.
            bool* menu2;
            const bool* keep;
            if (IsEventStop(name)) {
                bool& stickX = mario->m_DisableMoveStickXSys;
                stickX = context->m_NativeWorks[1].refBool();
                bool& stickY = mario->m_DisableMoveStickYSys;
                stickY = context->m_NativeWorks[2].refBool();
                bool& menu = mario->m_DisableMenuBy[1];
                menu = context->m_NativeWorks[3].refBool();
                menu2 = &mario->m_DisableMenuBy[1];
                keep = &context->m_NativeWorks[4].refBool();
            } else {
                bool& stickX = mario->m_DisableMoveStickXSys;
                stickX = s_KeepMoveStickX;
                bool& stickY = mario->m_DisableMoveStickYSys;
                stickY = s_KeepMoveStickY;
                bool& menu = mario->m_DisableMenuBy[1];
                menu = s_KeepMenuBy1;
                menu2 = &mario->m_DisableMenuBy[1];
                keep = &s_KeepShortcutBy;
            }
            *menu2 = *keep;
        };
        current->m_AbortHandler = onAbort;
#else
        s_KeepMenuBy1 = mario->m_DisableMenuBy[1];
        s_KeepMoveStickX = mario->m_DisableMoveStickXSys;
        s_KeepMoveStickY = mario->m_DisableMoveStickYSys;
        mario->m_DisableMoveStickXSys = true;
        mario->m_DisableMoveStickYSys = true;
        s_KeepShortcutBy = mario->m_DisableShortcutBy;
        mario->m_DisableMenuBy[1] = true;
        waiting = as::ContextHandle();
        // A stopped script puts the switches back (the menu switch twice).
        as::Context* current = as::Context::current();
        std::function<void()> onAbort = [mario] {
            bool& stickX = mario->m_DisableMoveStickXSys;
            stickX = s_KeepMoveStickX;
            bool& stickY = mario->m_DisableMoveStickYSys;
            stickY = s_KeepMoveStickY;
            bool& menu = mario->m_DisableMenuBy[1];
            menu = s_KeepMenuBy1;
            bool& menu2 = mario->m_DisableMenuBy[1];
            menu2 = s_KeepShortcutBy;
        };
        current->m_AbortHandler = onAbort;
#endif
    }
    if (step == STOP_STEP_START) {
        // Ends the partner's ride or action; otherwise a player in a place it cannot stand in is
        // taken to the last safe place before the stop is requested.
        if (mario->isYoshiRide()) {
            if (!ride_off) {
                step = STOP_STEP_REQUEST;
            } else if (wld::fld::party::Party* following = wld::fld::party::g_Manager->m_Following) {
                following->cancelAction();
                step = STOP_STEP_END_ABILITY;
            } else {
                step = STOP_STEP_REQUEST;
            }
        } else if (mario->isBarrelLift()) {
            if (party != nullptr) {
                party->cancelAction();
                step = STOP_STEP_END_ABILITY;
            } else {
                step = STOP_STEP_REQUEST;
            }
        } else if (party != nullptr && party->m_PartyMemberType == pouch::PARTY_BARREL &&
                   mario->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_PARTY_ABILITY) {
            party->cancelAction();
            step = STOP_STEP_END_ABILITY;
        } else if ((mario->m_StatusFlags & wld::chr::STATUS_GROUND) == 0 && !no_reset &&
                   IsRecoverCheckState(mario, false) && CheckRecoverPos(mario->m_Position) &&
                   LeaveDamageEvent(mario)) {
            s_RecoverPos = mario->getRecoverPos();
            s_StartPos = mario->m_Position;
            mario->m_StateManager->change(wld::fld::player::STATE_STOP);
            mario->m_Position = s_StartPos;
            mario->startModelFadeOut();
            timer = 10.0f;
            step = STOP_STEP_FADE_OUT;
        } else {
            step = STOP_STEP_REQUEST;
        }
    } else if (step == STOP_STEP_END_ABILITY) {
        // The partner's command and cancel scripts end.
        bool busy = Player::isRunning(party->m_Command);
        if (Player::isRunning(party->m_CancelAction)) {
            busy = true;
        }
        if ((GetMario()->m_Flags->action &
             (wld::fld::player::ACTION_VIVIAN_HIDE | wld::fld::player::ACTION_KOURA_ATTACK)) == 0 &&
            !busy) {
            step = STOP_STEP_REQUEST;
        }
    } else if (step == STOP_STEP_FADE_OUT) {
        // Held where it was while it fades out; then put at the safe place.
        as::Context::current();
        timer -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        mario->m_Position = s_StartPos;
        if (timer <= 0.0f) {
            mario->m_StateManager->change(wld::fld::player::STATE_STAY);
            mario->m_Position = s_RecoverPos;
            mario->startModelFadeIn();
            timer = 10.0f;
            step++;
        }
    } else if (step == STOP_STEP_FADE_IN) {
        // Still held there until the time is over.
        as::Context::current();
        timer -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_FIELD].m_Rate;
        mario->m_Position = s_RecoverPos;
        if (timer <= 0.0f) {
            step = STOP_STEP_REQUEST;
        }
    }
    if (step != STOP_STEP_REQUEST) {
        as::Context::current()->wait();
        return;
    }
#if TTYD_VERSION >= 101
    {
        // Puts the switches back, as a stopped script does.
        const bool* keep;
        if (IsEventStop(name)) {
            mario->m_DisableMoveStickXSys = context->m_NativeWorks[1].refBool();
            mario->m_DisableMoveStickYSys = context->m_NativeWorks[2].refBool();
            mario->m_DisableMenuBy[1] = context->m_NativeWorks[3].refBool();
            keep = &context->m_NativeWorks[4].refBool();
        } else {
            mario->m_DisableMoveStickXSys = s_KeepMoveStickX;
            mario->m_DisableMoveStickYSys = s_KeepMoveStickY;
            mario->m_DisableMenuBy[1] = s_KeepMenuBy1;
            keep = &s_KeepShortcutBy;
        }
        mario->m_DisableMenuBy[1] = *keep;
    }
#else
    mario->m_DisableMoveStickXSys = s_KeepMoveStickX;
    mario->m_DisableMoveStickYSys = s_KeepMoveStickY;
    mario->m_DisableMenuBy[1] = s_KeepShortcutBy;
#endif
    mario = GetMario();
    if (name[0] == '\0') {
        name = as::Context::current()->m_Name;
    }
    mario->m_StopWait->requestStop(mario, name, as::ContextHandle(context), wait_ground, no_move, pri, wait_state,
                                   no_hit, keepui, auto_fall);
    as::Context::current()->done();
}

/**
 * Requests the stop `name` and waits until the player has stopped for it. As _StopPlayer, it first ends a
 * ride or the partner's ability, then requests the stop and waits for StopWait::isStop(); once stopped, with `stay_anim` and the player not in a pose of its own, the
 * still pose "静止" plays (blend 4) and the script continues. A stop under another name is requested again;
 * after two retries the player is put in its stop state for some of the names.
 */
void _StopWaitPlayer(as::Context* context, const char* name, bool wait_ground, bool no_move, s32 pri,
                     bool wait_state, bool no_hit, bool auto_fall, bool ride_off, bool stay_anim) {
    s32& step = as::Context::current()->m_NativeWork.refInt();
    as::ContextHandle& waiting = as::Context::current()->m_NativeWork2.refHandle();
    s32& retries = as::Context::current()->m_NativeWorks[0].refInt();
    if (context->isFirstCall()) {
        step = STOP_STEP_START;
        retries = 0;
        waiting.reset();
    }
    Player* mario = GetMario();
    wld::fld::party::Party* party = wld::fld::party::g_Manager->m_Following;
    if (step == STOP_STEP_START) {
        if (mario->isYoshiRide()) {
            if (ride_off && party != nullptr) {
                party->cancelAction();
                step = STOP_STEP_END_ABILITY;
            } else {
                step = STOP_STEP_REQUEST;
            }
        } else if (mario->isBarrelLift()) {
            if (party != nullptr) {
                party->cancelAction();
                step = STOP_STEP_END_ABILITY;
            } else {
                step = STOP_STEP_REQUEST;
            }
        } else if (party != nullptr && party->m_PartyMemberType == pouch::PARTY_BARREL &&
                   mario->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_PARTY_ABILITY) {
            party->cancelAction();
            step = STOP_STEP_END_ABILITY;
        } else {
            if ((mario->m_Flags->action &
                 (wld::fld::player::ACTION_KOURA_ATTACK_RET | wld::fld::player::ACTION_KOURA_ATTACK)) == 0) {
                step = STOP_STEP_REQUEST;
            } else {
                step = party != nullptr ? STOP_STEP_END_SHELL : STOP_STEP_REQUEST;
            }
        }
    } else if (step == STOP_STEP_END_ABILITY) {
        bool busy = Player::isRunning(party->m_Command);
        // The state is tested here, as isRunning does.
        as::Context* cancel = party->m_CancelAction.get();
        if (cancel != nullptr && cancel->m_State == as::Context::STATE_RUNNING) {
            busy = true;
        }
        Player* mario2 = GetMario();
        if ((mario2->m_Flags->action &
             (wld::fld::player::ACTION_VIVIAN_HIDE | wld::fld::player::ACTION_KOURA_ATTACK)) == 0 &&
            !busy && !Player::isRunning(party->m_SubCommand)) {
            wait_ground = false;
            step = STOP_STEP_REQUEST;
        }
    } else if (step == STOP_STEP_END_SHELL) {
        if (!Player::isRunning(party->m_SubCommand)) {
            step = STOP_STEP_REQUEST;
        }
    }
    if (step == STOP_STEP_WAIT_DAMAGE) {
        if (!mario->m_InDamageEvent && !Player::isRunning(mario->m_DamageEvent) &&
            !Player::isRunning(mario->m_SystemCtrlEvent)) {
            step = STOP_STEP_REQUEST;
        }
        // Waits a frame even once the damage event has ended.
        goto wait;
    }
    if (step == STOP_STEP_REQUEST) {
        Player* player = GetMario();
        const char* stopName = name;
        if (stopName[0] == '\0') {
            stopName = as::Context::current()->m_Name;
        }
        player->m_StopWait->requestStop(player, stopName, as::ContextHandle(context), wait_ground, no_move, pri,
                                        wait_state, no_hit, false, auto_fall);
        step = STOP_STEP_WAIT_STOP;
    }
    if (step == STOP_STEP_WAIT_STOP) {
        if (mario->m_StopWait->isStop()) {
            if (stay_anim && !mario->m_FixAnime && !Player::isRunning(mario->m_StayEvent) &&
                !mario->m_InDamageEvent && !Player::isRunning(mario->m_DamageEvent) &&
                !Player::isRunning(mario->m_SystemCtrlEvent) && !mario->isJabaraGrabAll() &&
                !(mario->m_StateManager->m_Current != nullptr &&
                  (mario->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_JABARA_GRAB ||
                   (mario->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_STOP &&
                    mario->m_StateManager->m_Prev != nullptr &&
                    mario->m_StateManager->m_Prev->m_Id == wld::fld::player::STATE_JABARA_GRAB)))) {
                mario->changeAnime("静止", 0, 4.0f, false, false);
            }
            as::Context::current()->done();
            return;
        }
        // After two more tries Mario is stopped at once for these names.
        if ((retries >= 2 &&
             (mario->m_StopWait->name == "BlockShine" || mario->m_StopWait->name == "item_get_event" ||
              mario->m_StopWait->name == "evt_switch")) ||
            (retries >= 2 && std::strcmp(name, "damage") == 0)) {
            mario->m_StateManager->change(wld::fld::player::STATE_STOP);
            as::Context::current()->done();
            return;
        }
        if (mario->m_StopWait->name != name) {
            Player* player = GetMario();
            const char* stopName = name;
            if (stopName[0] == '\0') {
                stopName = as::Context::current()->m_Name;
            }
            player->m_StopWait->requestStop(player, stopName, as::ContextHandle(context), wait_ground, no_move, pri,
                                            wait_state, no_hit, false, auto_fall);
            retries++;
        }
    }
wait:
    as::Context::current()->wait();
}

/**
 * Requests the stop `name` (again when another stop is under way) and returns whether the stop running is
 * someone else's: true at once (the script goes on) when the player stopped for another name, false once it
 * has stopped for this one (the still pose "静止" then plays).
 */
bool _WeakStopWaitPlayer(const as::string& name, bool wait_ground, bool no_move, s32 pri, bool wait_state,
                         bool no_hit, bool keepui, bool auto_fall) {
    as::Context* context = as::Context::current();
    Player* mario = GetMario();
    if (context->isFirstCall()) {
        mario->m_StopWait->requestStop(mario, std::string_view(name.c_str()), as::ContextHandle(),
                                       wait_ground, no_move, pri, wait_state, no_hit, keepui, auto_fall);
    }
    wld::fld::player::StopWait* stop = mario->m_StopWait.get();
    if (stop->isStop()) {
        std::string_view target(name.c_str());
        if (std::string_view(stop->name) != target ||
            (!stop->isStop() && !stop->request)) {
            as::Context::current()->done();
            return true;
        }
        if (!mario->m_FixAnime) {
            mario->changeAnime("静止", 0, 0.0f, false, false);
        }
        as::Context::current()->done();
        return false;
    }
    if (name != stop->name.c_str()) {
        const char* text = name.c_str();
        stop->requestStop(mario, std::string_view(text, strlen(text)), as::ContextHandle(), wait_ground, no_move,
                          pri, wait_state, no_hit, keepui, auto_fall);
    }
    as::Context::running()->wait();
    return false;
}

}  // namespace

/** Whether Mario was asked to stop. */
static bool IsStopRequest() {
    return GetMario()->m_StopWait->request;
}

/** Lets Mario stop without landing first. */
static void CancelStopWaitLanding() {
    GetMario()->m_StopWait->flags &= ~wld::fld::player::STOP_WAIT_LANDING;
    as::Context::current()->done();
}

/** Lets Mario access something right after his next stop. */
static void SetNextNoWaitAccess() {
    GetMario()->m_StopWait->nextNoWaitAccess = true;
}

/** Ends the game's own control of Mario. */
static void ResetSystemCtrl() {
    GetMario()->m_SystemCtrl->type = wld::fld::player::SYSTEM_CTRL_NONE;
    as::Context::current()->done();
}

/** How long Mario stands still before he falls asleep, in milliseconds. */
static f32 GetSleepMsec() {
    as::Context::current()->done();
    return wld::fld::player::g_Manager->m_DebugInfo.m_SleepMsec;
}

/** Keeps Mario from losing the game. */
static void DisableGameOver() {
    GetMario()->m_DisableGameOver = true;
    as::Context::current()->done();
}

/** Ends DisableGameOver. */
static void EnableGameOver() {
    GetMario()->m_DisableGameOver = false;
    as::Context::current()->done();
}

/** Lets Mario go on after a game over. */
static void ResetGameOver() {
    Player* mario = GetMario();
    mario->m_GameOver = false;
    mario->m_StatusFlags &= ~wld::chr::STATUS_NO_CTRL;
    as::Context::current()->done();
}

/** Starts the game over. */
static void GameOver() {
    GetMario()->m_GameOver = true;
    as::Context::current()->done();
}

/** Lets Mario keep the star while he is stopped. */
static void EnableKeepStar() {
    GetMario()->m_StopWait->keepStar = true;
    as::Context::current()->done();
}

/** Whether Mario stands on the ground. */
static bool IsGround() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return (mario->m_StatusFlags & wld::chr::STATUS_GROUND) != 0;
}

/** Turns the sound of the hammer on. */
static void EnableHammerSE() {
    GetMario()->m_HammerSE = true;
    as::Context::current()->done();
}

/** Turns the sound of the hammer off. */
static void DisableHammerSE() {
    GetMario()->m_HammerSE = false;
    as::Context::current()->done();
}

/** Turns the effect of the hammer on. */
static void EnableHammerEffect() {
    GetMario()->m_HammerEffect = true;
    as::Context::current()->done();
}

/** Turns the effect of the hammer off. */
static void DisableHammerEffect() {
    GetMario()->m_HammerEffect = false;
    as::Context::current()->done();
}

/** Sets the size of the hammer's effect. */
static void SetHammerEffectScale(f32 scale) {
    GetMario()->m_HammerEffectScale = scale;
    as::Context::current()->done();
}

/** Sets the hammer's effect back to its usual size. */
static void ResetHammerEffectScale() {
    GetMario()->m_HammerEffectScale = 1.0f;
    as::Context::current()->done();
}

/** Sets whether the stick does not move Mario from side to side. */
static void DisableMoveStickX(bool disable) {
    GetMario()->setDisableMoveStickX(disable);
    as::Context::current()->done();
}

/** Sets whether the stick does not move Mario to the back and front. */
static void DisableMoveStickY(bool disable) {
    GetMario()->setDisableMoveStickY(disable);
    as::Context::current()->done();
}

/** Whether the stick does not move Mario from side to side. */
static bool IsDisableMoveStickX() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isDisableMoveStickX();
}

/** Whether the stick does not move Mario to the back and front. */
static bool IsDisableMoveStickY() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isDisableMoveStickY();
}

/** Lets Mario swing the hammer only in the direction `dir`. */
static void LockHammerDir(f32 dir) {
    Player* mario = GetMario();
    mario->m_LockHammerDir = true;
    mario->m_HammerDir = dir;
    as::Context::current()->done();
}

/** Ends LockHammerDir. */
static void UnlockHammerDir() {
    GetMario()->m_LockHammerDir = false;
    as::Context::current()->done();
}

/** Lets Mario throw confetti only in the direction `dir`. */
static void LockConfettiDir(f32 dir) {
    Player* mario = GetMario();
    mario->m_LockConfettiDir = true;
    mario->m_ConfettiDir = dir;
    as::Context::current()->done();
}

/** Ends LockConfettiDir. */
static void UnlockConfettiDir() {
    GetMario()->m_LockConfettiDir = false;
    as::Context::current()->done();
}

/** Sets whether Mario cannot jump. */
static void DisableJump(bool disable) {
    GetMario()->setDisableJump(disable);
    as::Context::current()->done();
}

/** Sets whether Mario cannot access things. */
static void DisableAccess(bool disable) {
    GetMario()->setDisableAccess(disable);
    as::Context::current()->done();
}

/** Sets whether Mario cannot walk. */
static void DisableWalk(bool disable) {
    GetMario()->setDisableWalk(disable);
    as::Context::current()->done();
}

/** Sets whether Mario cannot use the hammer. */
static void DisableHammer(bool disable) {
    GetMario()->setDisableHammer(disable);
    as::Context::current()->done();
}

/** Sets whether the menu stays closed, and the shortcuts with it if asked for. */
static void DisableMenu(bool disable, bool with_shortcut, bool release_timer_equip) {
    GetMario()->setDisableMenu(disable, with_shortcut);
    as::Context::current()->done();
}

/** Sets whether the partners' menu stays closed. */
static void DisableMenuForParty(bool disable) {
    GetMario()->setDisableMenuForParty(disable);
    as::Context::current()->done();
}

/** Sets whether the help opens in any case. */
static void ForceEnableHelp(bool enabled) {
    GetMario()->setForceEnableHelp(enabled);
    as::Context::current()->done();
}

/** Sets whether a sound tells that the menu cannot open. */
static void EnableMenuStopSE(bool enabled) {
    GetMario()->setMenuStopSE(enabled);
    as::Context::current()->done();
}

/** Sets whether a sound tells that a shortcut does not work. */
static void EnableShortcutStopSE(bool enabled) {
    GetMario()->setShortcutStopSE(enabled);
    as::Context::current()->done();
}

/** Sets whether Mario cannot call a partner. */
static void DisableCallParty(bool disable) {
    GetMario()->setDisableCallParty(disable);
    as::Context::current()->done();
}

/** Sets whether the game does not change Mario's motion by itself. */
static void DisableSysAnime(bool disable) {
    GetMario()->setDisableSysAnime(disable);
    as::Context::current()->done();
}

/** Hides the item that follows Mario. */
static void DisableFollowItem() {
    GetMario()->m_DisableFollowItem = true;
    as::Context::current()->done();
}

/** Shows the item that follows Mario. */
static void EnableFollowItem() {
    GetMario()->m_DisableFollowItem = false;
    as::Context::current()->done();
}

/** Gives Mario the star's power. */
static void StarRequest() {
    GetMario()->m_StarRequest = true;
    as::Context::current()->done();
}

/** Whether Mario has the star's power. */
static bool IsStar() {
    as::Context::current()->done();
    return GetMario()->isStar();
}

/** Whether Mario blinks. */
static bool IsBlink() {
    as::Context::current()->done();
    return GetMario()->m_Blink.enabled;
}

/** The kind of the damage that makes Mario react now (DamageType_*, 0 for none). */
static s32 GetDamageType() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_DamageType;
}

/** Takes HP from Mario and nothing else; `hpLimit1` leaves him one. */
static void DamageOnlyHP(s32 damage, bool hpLimit1) {
    GetMario()->damageOnlyHP(damage, hpLimit1);
    as::Context::current()->done();
}

/** Whether the game controls Mario because he was hurt. */
static bool IsSystemCtrlTypeDamage() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SystemCtrl->type == wld::fld::player::SYSTEM_CTRL_DAMAGE;
}

/** Whether one of Mario's event flags `flg` is set. */
static bool EventFlgCheck(u32 flg) {
    as::Context::current()->done();
    return (GetMario()->m_Flags->event & flg) != 0;
}

/** Sets Mario's event flags `flg`. */
static void EventOn(u32 flg) {
    GetMario()->m_Flags->event |= flg;
    as::Context::current()->done();
}

/** Clears Mario's event flags `flg`. */
static void EventOff(u32 flg) {
    GetMario()->m_Flags->event &= ~flg;
    as::Context::current()->done();
}

/** How fast Mario walks. */
static f32 GetWalkSpeed() {
    f32 speed = GetMario()->getWalkSpeed();
    as::Context::current()->done();
    return speed * 0.5f;
}

/** How fast Mario runs. */
static f32 GetRunSpeed() {
    f32 speed = GetMario()->getRunSpeed();
    as::Context::current()->done();
    return speed * 0.5f;
}

/** Sets the push on Mario upwards. */
static void SetMovePowerY(f32 y) {
    GetMario()->m_MovePowerY = y;
    as::Context::current()->done();
}

/** Scales how fast the stick moves Mario. */
static void SetStickMoveScale(f32 scale) {
    GetMario()->m_StickMoveScale = scale;
    as::Context::current()->done();
}

/** Sets whether Mario cannot go to the left and to the right. */
static void SetDisableMoveX(bool negative, bool positive) {
    GetMario()->setDisableMoveX(negative, positive);
    as::Context::current()->done();
}

/** Takes no notice of the stick held up while the camera turns over. */
static void NoStickUp_ForCameraFlip() {
    GetMario()->m_NoStickUpAngle = 20.0f;
    as::Context::current()->done();
}

/** Sets whether Mario looks for walls. */
static void SetCheckToHitMapSide(bool enable) {
    GetMario()->setCheckToHitMapSide(enable);
    as::Context::current()->done();
}

/** Sets whether Mario looks for the ground. */
static void SetCheckToHitMapLower(bool enable) {
    GetMario()->setCheckToHitMapLower(enable);
    as::Context::current()->done();
}

/** Whether Mario stands still. */
static bool IsStay() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_STAY;
}

/** Whether Mario starts the hammer spin. */
static bool IsKaitenHammerStart() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_KAITEN_HAMMER_START;
}

/** Whether Mario swings the hammer in the spin. */
static bool IsKaitenHammerSwing() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_KAITEN_HAMMER_SWING;
}

/** Lets battles start again. */
static void OutsideFlgNoEncountOff() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside &= ~wld::fld::player::OUTSIDE_NO_ENCOUNT;
    }
    as::Context::current()->done();
}

/** Keeps battles from starting. */
static void OutsideFlgNoEncountOn() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside |= wld::fld::player::OUTSIDE_NO_ENCOUNT;
    }
    as::Context::current()->done();
}

/** Lets Mario pick up items again. */
static void OutsideFlgNoTouchItemOff() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside &= ~wld::fld::player::OUTSIDE_NO_TOUCH_ITEM;
    }
    as::Context::current()->done();
}

/** Keeps Mario from picking up items. */
static void OutsideFlgNoTouchItemOn() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside |= wld::fld::player::OUTSIDE_NO_TOUCH_ITEM;
    }
    as::Context::current()->done();
}

/** Sets whether Mario shows that he pushes something. */
static void UsePushAnime(bool pushanime) {
    GetMario()->setUsePushAnime(pushanime);
    as::Context::current()->done();
}

/** Sets whether Mario does not show that he is in danger. */
static void SetDisablePinchAnim(bool disable) {
    GetMario()->m_DisablePinchAnim = disable;
}

/** Lets Mario use the ground pound. */
static void EnableHipAttack() {
    GetMario()->m_StatusFlags &= ~wld::chr::STATUS_NO_HIP_ATTACK;
    as::Context::current()->done();
}

/** Keeps Mario from using the ground pound. */
static void DisableHipAttack() {
    GetMario()->m_StatusFlags |= wld::chr::STATUS_NO_HIP_ATTACK;
    as::Context::current()->done();
}

/** Whether Mario is where the partner cannot follow. */
static bool IsPartyNoFollowArea() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyNoFollowArea;
}

/** Whether Mario is where the partner must be brought to him. */
static bool IsPartyForceRecoverArea() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyForceRecoverArea;
}

/** Where the partner goes when it cannot follow. */
static math::Vec3 GetPartyNoFollowWarpPos() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyNoFollowWarpPos;
}

/** Where the partner is brought to. */
static math::Vec3 GetPartyForceRecoverWarpPos() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyForceRecoverWarpPos;
}

/** Plays the sound of Mario's stamp. */
static void PlayStampSE() {
    GetMario()->playStampSE();
    as::Context::current()->done();
}

/** Unknown: what this empty string is for; nothing reads it. */
static as::string s_Empty("");

// Constants that the scripts read.
static const s32 ACTION_JUMP = 1 << 0;
static const s32 ACTION_HAMMER = 1 << 1;
static const s32 ACTION_OTOTO = 1 << 2;
static const s32 ACTION_AWAWA = 1 << 3;
static const s32 ACTION_FIRST_ATTACK = 1 << 8;
static const s32 ACTION_MENU = 1 << 7;
static const s32 ACTION_VIVIAN_HIDE = 1 << 9;
static const s32 ACTION_KOURA_ATTACK = 1 << 11;
static const s32 ACTION_KOURA_ATTACK_HOLD = 1 << 12;
static const s32 ACTION_KOURA_ATTACK_RET = 1 << 13;
static const s32 ACTION_CLOUDA_WIND = 1 << 14;
static const s32 ACTION_BARREL_MOVE = 1 << 15;
static const s32 ACTION_YOSHI_RIDE_FALL = 1 << 16;
static const s32 EVENT_ENTER = 1 << 1;
static const s32 EVENT_EXIT = 1 << 2;
static const s32 EVENT_TALK = 1 << 3;
static const s32 EVENT_EVENT = 1 << 4;
static const s32 EVENT_ITEMGET = 1 << 7;
static const s32 EVENT_NO_CINEMA = 1 << 8;
static const s32 EVENT_CAMERA_NO_FOLLOW = 1 << 9;
static const s32 EVENT_BATTLE = 1 << 10;
static const s32 EVENT_CAMERA_NO_SHIFT = 1 << 11;
static const s32 EVENT_STEALTH = 1 << 12;
static const s32 EVENT_FIELD_STOP = 1 << 13;
static const s32 EVENT_NO_JUMP = 1 << 16;
static const s32 EVENT_SET_DAMAGE_PARAM = 1 << 20;
static const s32 EVENT_SET_DAMAGE_PARAM_REQUEST = 1 << 21;
static const s32 EVENT_NG_FALL_JUMP = 1 << 22;
static const s32 EVENT_BATTLE_NO_MUTEKI = 1 << 23;
static const s32 EVENT_FORCE_CINEMA = 1 << 25;
static const s32 EVENT_PARTY_COMMAND = 1 << 26;
static const s32 EVENT_PARTY_CHANGE = 1 << 27;
static const s32 StopPriority_System = 70;
static const s32 StopPriority_Event = 100;
static const s32 StopPriority_MapLink = 200;
static const s32 StopPriority_Stealth = 300;
static const s32 StopPriority_ItemGet = 400;
static const s32 StopPriority_Pepalyze = 600;
static const s32 StopPriority_Encount = 1024;
static const s32 StopPriority_Damage = 2048;
static const s32 DamageType_Yoko = 1;
static const s32 DamageType_EnemyToge = 2;
static const s32 DamageType_EnemyYokoToge = 3;
static const s32 DamageType_Toge = 4;
static const s32 DamageType_YokoToge = 5;
static const s32 DamageType_Electric = 9;
static const s32 DamageType_Fire = 6;
static const s32 DamageType_Water = 7;
static const s32 DamageType_Fall = 8;
static const s32 DamageType_EnemyFire = 10;
static const s32 StickState_Stay = 0;
static const s32 StickState_Walk = 1;
static const s32 StickState_Run = 2;

/** Whether Mario is stopped. */
static bool IsStop() {
    bool stop = GetMario()->m_StopWait->isStop();
    as::Context::current()->done();
    return stop;
}

/** Sets whether enemies do not see Mario. */
static void SetStealth(bool stealth) {
    Player* mario = GetMario();
    if (mario->m_StopWait->isStop()) {
        mario->m_Flags->event = (mario->m_Flags->event & ~EVENT_STEALTH) | (stealth ? EVENT_STEALTH : 0);
    }
    as::Context::current()->done();
}

/** Sets whether Mario keeps the hammer in his hands while he is stopped. */
static void HammerKeep(bool keep) {
    wld::fld::player::StopWait* stop = GetMario()->m_StopWait.get();
    stop->keepFlags = (stop->keepFlags & ~wld::fld::player::STOP_KEEP_HAMMER) |
                      (keep ? wld::fld::player::STOP_KEEP_HAMMER : 0);
    as::Context::current()->done();
}

/** Whether one of Mario's action flags `flg` is set. */
static bool ActionFlgCheck(s32 flg) {
    Player* mario = GetMario();
    bool set = mario != nullptr && (mario->m_Flags->action & flg) != 0;
    as::Context::current()->done();
    return set;
}

/** Sets or clears Mario's action flags `flg`. */
static void SetActionFlg(s32 flg, bool set) {
    if (Player* mario = GetMario()) {
        wld::fld::player::Flags* flags = mario->m_Flags.get();
        flags->action = !set ? flags->action & ~flg : flags->action | flg;
    }
    as::Context::current()->done();
}

/** The character that hurt Mario last. */
static wld::chr::ChrHandle GetDamageChr() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_DamageChr;
}

/** Sets where Mario comes back to. */
static void SetRecoverPos(const math::Vec3& pos) {
    as::Context::current()->done();
    GetMario()->m_RecoverPos = pos;
}

/** Whether Mario is in the background. */
static bool IsBackGround() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_BACKGROUND;
}

/** Whether Mario is made of dots. */
static bool IsDotMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_DOT;
}

/** Lets Mario enter the next map in his usual form. */
static void RequestEntryNormalMode() {
    as::Context::current()->done();
    pouch::g_PouchData->entryMode = 0;
}

/** Asks for the part of the story played by Mario. */
static void RequestMarioSide() {
    as::Context::current()->done();
    pouch::g_PouchData->requestSide = pouch::SIDE_MARIO;
}

/** Asks for the part of the story played by Peach. */
static void RequestPeachSide() {
    as::Context::current()->done();
    pouch::g_PouchData->requestSide = pouch::SIDE_PEACH;
}

/** Asks for the part of the story played by Bowser. */
static void RequestKoopaSide() {
    as::Context::current()->done();
    pouch::g_PouchData->requestSide = pouch::SIDE_KOOPA;
}

/** Whether Mario is the one played. */
static bool IsMarioSide() {
    as::Context::current()->done();
    return pouch::g_PouchData->side == pouch::SIDE_MARIO;
}

/** Whether Peach is the one played. */
static bool IsPeachSide() {
    as::Context::current()->done();
    return pouch::g_PouchData->side == pouch::SIDE_PEACH;
}

/** Whether Bowser is the one played. */
static bool IsKoopaSide() {
    as::Context::current()->done();
    return pouch::g_PouchData->side == pouch::SIDE_KOOPA;
}

/** Whether Mario uses the hammer spin. */
static bool IsKaitenHammer() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_KAITEN_HAMMER_START || state == wld::fld::player::STATE_KAITEN_HAMMER_SWING;
}

/** Whether Mario waits for the partner's ability. */
static bool IsPartyAbility() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    as::Context::current()->done();
    return mario->m_StateManager->m_Current->m_Id == wld::fld::player::STATE_PARTY_ABILITY;
}

/** Where Mario comes back to. */
static math::Vec3 GetRecoverPos() {
    as::Context::current()->done();
    return GetMario()->getRecoverPos();
}

/** Whether Mario can ask his partner for a hint. */
static bool IsEnableCallPartyHint() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isEnableCallPartyHint();
}

/** Sets the form of Bowser in his 2D stages. */
static void SetKoopa2DMode(s32 mode) {
    as::Context::current()->done();
    GetMario()->setKoopa2DMode(mode);
}

/** How big Bowser is in his 2D stages, at least 0. */
static s32 GetKoopa2DLevel() {
    as::Context::current()->done();
    return std::max(GetMario()->getKoopa2DLevel(), 0);
}

/** Gives Peach her usual size. */
static void SetPeachSizeNormal() {
    as::Context::current()->done();
    if (pouch::g_PouchData->side == pouch::SIDE_PEACH) {
        GetMario()->setPeachSizeNormal();
    }
}

/** Makes Peach big. */
static void SetPeachSizeBig() {
    as::Context::current()->done();
    if (pouch::g_PouchData->side == pouch::SIDE_PEACH) {
        GetMario()->setPeachSizeBig();
    }
}

/** Makes Peach small. */
static void SetPeachSizeSmall() {
    as::Context::current()->done();
    if (pouch::g_PouchData->side == pouch::SIDE_PEACH) {
        GetMario()->setPeachSizeSmall();
    }
}

/** Gives Yoshi under Mario his colour. */
static void ApplyYoshiColor() {
    if (Player* mario = GetMario()) {
        mario->applyYoshiColor();
    }
    as::Context::current()->done();
}

/** Stops the player under the name `stop_name`, with every option. */
static void CustomStop(const as::string& stop_name, bool wait, bool keepui, bool wait_ground, bool no_move, s32 pri,
                       bool wait_state, bool no_hit, bool auto_fall, bool ride_off, bool stay_anim, bool no_reset) {
    as::Context* context = as::Context::current();
    const char* name = stop_name.c_str();
    if (wait) {
        _StopWaitPlayer(context, name, wait_ground, no_move, pri, wait_state, no_hit, auto_fall, ride_off, stay_anim);
    } else {
        _StopPlayer(context, name, wait_ground, no_move, pri, wait_state, no_hit, keepui, auto_fall, ride_off, no_reset);
    }
}

/** Stops the player under the name `stop_name`, with every option; he keeps his form. */
static void CustomStopNoResetPlayer(const as::string& stop_name, bool wait, bool keepui, bool wait_ground, bool no_move,
                                    s32 pri, bool wait_state, bool no_hit, bool auto_fall, bool ride_off,
                                    bool stay_anim) {
    as::Context* context = as::Context::current();
    const char* name = stop_name.c_str();
    if (wait) {
        _StopWaitPlayer(context, name, wait_ground, no_move, pri, wait_state, no_hit, auto_fall, ride_off, stay_anim);
    } else {
        _StopPlayer(context, name, wait_ground, no_move, pri, wait_state, no_hit, keepui, auto_fall, ride_off, true);
    }
}

/** Stops the player for an event under the name `stop_name`. */
static void Stop(const as::string& stop_name) {
    _StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, false, true, true,
                false);
}

/** Stops the player for an event under the name `stop_name`; he keeps his form. */
static void StopNoResetPlayer(const as::string& stop_name) {
    _StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, false, true, true,
                true);
}

/** Stops the player for an event under the name `stop_name` and lets the partner's ability go on. */
static void StopNoCancelParty(const as::string& stop_name) {
    _StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, false, true, false,
                false);
}

/** Stops the player for an event and lets the partner's ability go on; the player keeps his form. */
static void StopNoCancelPartyNoResetPlayer(const as::string& stop_name) {
    _StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, false, true, false,
                true);
}

/** Stops the player for an event under the name `stop_name` and waits until he stands. */
static void StopWait(const as::string& stop_name) {
    _StopWaitPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, true,
                    true);
}

/** Stops the player for an event once he stands, and lets the partner's ability go on. */
static void StopWaitNoCancelParty(const as::string& stop_name) {
    _StopWaitPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, false,
                    true);
}

/** Tries to stop the player and waits; false when it could not. */
static bool WeakStopWait(const as::string& stop_name, bool wait_ground, bool no_move, s32 pri, bool wait_state,
                         bool no_hit, bool auto_fall) {
    return _WeakStopWaitPlayer(stop_name, wait_ground, no_move, pri, wait_state, no_hit, false, auto_fall);
}

/** Stops the player for an event under the name `stop_name` without hiding the status bar. */
static void StopKeepUI(const as::string& stop_name) {
    _StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, true, true,
                false);
}

/** Stops the player for an event without hiding the status bar; he keeps his form. */
static void StopKeepUINoResetPlayer(const as::string& stop_name) {
    _StopPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, true, true,
                true);
}

/** StopWait that leaves the status bar. */
static void StopWaitKeepUI(const as::string& stop_name) {
    _StopWaitPlayer(as::Context::current(), stop_name.c_str(), true, true, StopPriority_Event, true, true, true, true,
                    true);
}

/** WeakStopWait that leaves the status bar. */
static bool WeakStopWaitKeepUI(const as::string& stop_name, bool wait_ground, bool no_move, s32 pri, bool wait_state,
                               bool no_hit, bool auto_fall) {
    return _WeakStopWaitPlayer(stop_name, wait_ground, no_move, pri, wait_state, no_hit, true, auto_fall);
}

/** The name under which the player is stopped, or "". */
static as::string GetStopName() {
    wld::fld::player::StopWait* stop = GetMario()->m_StopWait.get();
    bool is_stop = stop->isStop();
    as::string name(stop->name.c_str());
    as::Context::current()->done();
    if (!is_stop) {
        return as::string("");
    }
    return name;
}

/** The name under which the player was asked to stop, or "". */
static as::string GetStopRequestName() {
    wld::fld::player::StopWait* stop = GetMario()->m_StopWait.get();
    bool request = stop->request;
    as::string name(stop->name.c_str());
    as::Context::current()->done();
    if (request) {
        return name;
    }
    return as::string("");
}

/** Whether the stop under `stop_name` has ended. */
static bool IsRestart(const as::string& stop_name) {
    Player* mario = GetMario();
    const char* name = stop_name.c_str();
    wld::fld::player::StopWait* stop = mario->m_StopWait.get();
    std::string_view view(name);
    if (std::string_view(stop->name) != view) {
        return false;
    }
    if (!stop->isStop() && !stop->request) {
        return false;
    }
    return true;
}

/** Ends the stop made under `stop_name`. */
static void Restart(const as::string& stop_name, bool return_status_flg) {
    as::Context* context = as::Context::current();
    if (Player* mario = GetMario()) {
        const char* name = stop_name.c_str();
        if (*name == '\0') {
            name = as::Context::current()->m_Name;
        }
        mario->m_StopWait->restart(mario, name, return_status_flg);
    }
    context->done();
}

/** Ends the stop made under `stop_name` as the script of `handle` ends. */
static void AutoRestart(const as::string& stop_name, as::ContextHandle handle) {
    if (handle.get() == nullptr) {
        // handle = as::ContextHandle(as::Context::current()), written out (constructor and operator=).
        // FAKE: the entry's address and its serial number are hidden from the optimiser, so that both are
        // read from the handle table step by step (the same as Manager::createContext).
        as::Context* context = as::Context::current();
        as::Context* ptr = nullptr;
        u32 slot;
        as::HandleEntry* entry;
        if (context != nullptr) {
            slot = context->m_HandleIndex;
            if (slot != as::HandlePtr::INVALID_INDEX) {
                entry = as::g_HandleTable + slot;
                // FAKE: no code; keeps the entry's address in a variable of its own.
                FAKE_VALUE(entry);
                if (entry->ptr == context) {
                    goto found;
                }
            }
        }
        handle.m_Serial = 0;
        handle.m_Index = as::HandlePtr::INVALID_INDEX;
        goto done;
    found:
        {
            u64 offset = slot * sizeof(as::HandleEntry);
            // FAKE: no code; both reads of the serial number then use this offset.
            FAKE_VALUE(offset);
            const u64* serial =
                reinterpret_cast<const u64*>(reinterpret_cast<const char*>(as::g_HandleTable) + offset);
            u64 value = *serial;
            handle.m_Serial = value;
            handle.m_Index = slot;
            if (entry->ptr != nullptr) {
                ptr = *serial == value ? static_cast<as::Context*>(entry->ptr) : nullptr;
            }
        }
    done:
        handle.m_Ptr = ptr;
    }
    Player* mario = GetMario();
    const char* name = stop_name.c_str();
    if (*name == '\0') {
        name = as::Context::current()->m_Name;
    }
    std::vector<wld::fld::player::StopRestart>& restarts = mario->m_StopWait->restarts;
    std::string_view view(name);
    as::ContextHandle copy(handle.get());
    for (std::vector<wld::fld::player::StopRestart>::iterator it = restarts.begin(), end = restarts.end();
         it != end; ++it) {
        if (it->name == view) {
            it->context = copy;
            it->mode = wld::fld::player::STOP_RESTART_AUTO;
        }
    }
    as::Context::current()->done();
}

/** Whether the player can answer to something on the map now. */
static bool IsEnableReaction() {
    as::Context::current()->done();
    if (!GetMario()->canAct()) {
        return false;
    }
    if (ui::hud::g_WinWork.flags & ui::hud::WIN_HIDDEN) {
        return true;
    }
    s32 timer = ui::hud::g_WinWork.openStep;
    if (timer != ui::hud::WIN_OPEN_STEP_CLOSED && timer < ui::hud::WIN_OPEN_STEP_USE_ITEM) {
        return false;
    }
    return !ui::hud::g_WinWork.openRequested;
}

/** Whether Mario shows that he has few HP left. */
static bool IsPinch() {
    as::Context::current()->done();
    if (GetMario()->m_StatusFlags & wld::chr::STATUS_NO_PINCH) {
        return false;
    }
    s16 hp = pouch::g_PouchData->hp;
    s16 maxHp = pouch::g_PouchData->maxHp;
    return hp < 6 && hp < maxHp;
}

/**
 * Whether nothing stands within 3 units around Mario, one unit up, in the eight directions 45 degrees apart.
 */
static bool CheckFreeSpace() {
    as::Context::current()->done();
    Player* mario = wld::fld::player::g_Manager->find("mario");
    math::Vec3 from = mario->m_Position + math::Vec3(0.0f, 1.0f, 0.0f);
    // The segment's start: assigned, so w is cleared once, outside the loop.
    math::Vec3 start;
    start = from;
    for (s32 i = 0; i < 8; i++) {
        f32 rad = nn::util::DegreeToRadian(45.0f * i);
        f32 sin = std::sin(rad);
        f32 cos = std::cos(rad);
        math::Vec3 offset(0.0f, 0.0f, 0.0f);
        offset.set_x(cos * 0.0f - sin * 3.0f);
        offset.set_z(sin * 0.0f + cos * 3.0f);
        math::Vec3 to;
        to = from + offset;
        CollisionSegment segment(start, to);
        CollisionResult result;
        if (g_CollisionScene->checkFloor(segment, &result)) {
            return false;
        }
    }
    return true;
}

/** Sets the script function that runs at the game over. */
static void SetGameOverFunc(const as::string& func_name) {
    Player* mario = GetMario();
    as::string decl;
    decl = "void ";
    decl += func_name;
    decl += "()";
    mario->m_GameOverFunc = decl.c_str();
    as::Context::current()->done();
}

/** Shows Mario's outline where something hides him. */
static void EnableSilhouette() {
    GetMario()->m_StopWait->silhouette = true;
    gfx::filters::Silhouette* silhouette = g_Wld->m_GfxObj->m_PlayerSilhouette;
    // Shown again: the silhouette fades in (as gfx::SetPlayerSilhouetteVisibility does).
    if ((silhouette->m_HideFlags & gfx::RenderObj::HIDE_MASK) != 0) {
        silhouette->m_FadeAlpha = 1.0f;
        silhouette->m_FadeTime = 0.0f;
        silhouette->m_FadeElapsed = 0.0f;
        silhouette->m_FadeState = 2;
    }
    silhouette->setHiddenByScript(false);
    as::Context::current()->done();
}

/** Hides Mario's outline. */
static void DisableSilhouette() {
    GetMario()->m_StopWait->silhouette = false;
    g_Wld->m_GfxObj->m_PlayerSilhouette->setHiddenByScript(true);
    as::Context::current()->done();
}

/**
 * Makes Mario fall with `fall_anime` ("落下" when empty) until he is three frames into the fall and below
 * `ground_y` under where he started, or on the ground, then plays `land_anime` ("静止" when empty) and ends on
 * the next call. With `move_xz` the stick moves him meanwhile. m_NativeWork is the step, m_NativeWork2 the
 * height he started at and m_NativeWorks[0] the frames of the fall.
 */
static void Fall(const as::string& fall_anime, const as::string& land_anime, f32 ground_y, bool move_xz) {
    Player* mario = wld::fld::player::g_Manager->find("mario");
    as::Context* context = as::Context::running();
    if (context->isFirstCall()) {
        const wld::chr::JumpData* jump = mario->m_Jump.data;
        std::memcpy(mario->m_Jump.params, jump->fallParams, sizeof(mario->m_Jump.params));
        mario->m_Jump.step = 0;
        mario->m_Jump.falling = true;
        if (!move_xz) {
            mario->m_MoveSpeed = 0.0f;
        }
        const char* anime = *fall_anime.c_str() == '\0' ? "落下" : fall_anime.c_str();
        mario->changeAnime(anime, 0, 0.0f, false, false);
        mario->m_StopWait->keepFlags |= wld::fld::player::STOP_KEEP_FALL;
        as::Context::current()->m_NativeWork.setInt(0);
        f32 startY = mario->m_Position.get_y();
        as::Context::current()->m_NativeWork2.setFloat(startY);
        as::Context::current()->m_NativeWorks[0].setFloat(0.0f);
        mario->getStateManager()->updateHeight();
        if (move_xz) {
            mario->getStateManager()->updateStickMove();
        }
        as::Context::running()->wait();
        return;
    }
    s32 step = as::Context::current()->m_NativeWork.getInt();
    f32 startY = as::Context::current()->m_NativeWork2.getFloat();
    if (step == 0) {
        mario->getStateManager()->updateHeight();
        if (move_xz) {
            mario->getStateManager()->updateStickMove();
        }
        f32& frames = as::Context::current()->m_NativeWorks[0].refFloat();
        frames += 1.0f;
        if (frames > 3.0f &&
            (mario->m_Position.get_y() < startY + ground_y ||
             (mario->m_HitPlaceFlags & collision::hit::HIT_PLACE_FLAG_ONGROUND) != 0)) {
            const char* anime = *land_anime.c_str() == '\0' ? "静止" : land_anime.c_str();
            mario->changeAnime(anime, 0, 0.0f, false, false);
            step = 1;
        } else {
            step = 0;
        }
        as::Context::running()->wait();
    } else if (step == 1) {
        mario->m_StopWait->keepFlags &= ~wld::fld::player::STOP_KEEP_FALL;
        as::Context::current()->done();
    }
    as::Context::current()->m_NativeWork.setInt(step);
}

/** Lets Mario's next jump be of the kind `jump_name`. */
static void ChangeJumpParamOnce(const as::string& jump_name) {
    Player* mario = GetMario();
    const char* name = jump_name.c_str();
    mario->m_Jump.data = FindJumpData(name);
    mario->m_JumpDataOnce = true;
    as::Context::current()->done();
}

/** Lets Mario jump. */
static void Jump() {
    GetMario()->m_StateManager->change(wld::fld::player::STATE_JUMP);
    as::Context::current()->done();
}

/** Lets the rolled-up Mario make a low jump. */
static void JumpRollLow() {
    Player* mario = GetMario();
    mario->m_Jump.data = FindJumpData("mario_rollmode_b");
    mario->m_JumpDataOnce = true;
    mario->m_StateManager->change(wld::fld::player::STATE_JUMP);
    as::Context::current()->done();
}

/** Lets Mario jump as from a springboard, up to `height`. */
static void JumpStandJump(f32 height) {
    Player* mario = GetMario();
    wld::fld::player::g_MoveWork.waterRange = height - 5.0f;
    mario->m_Jump.data = FindJumpData("mario_jumpstand");
    mario->m_JumpDataOnce = true;
#if TTYD_VERSION >= 101
    // 1.0.1: when Mario cannot jump (his state is locked or he is already jumping), no water range.
    if (!mario->m_StateManager->change(wld::fld::player::STATE_JUMP, false)) {
        wld::fld::player::g_MoveWork.waterRange = 0.0f;
    }
#else
    mario->m_StateManager->change(wld::fld::player::STATE_JUMP);
#endif
    as::Context::current()->done();
}

/** Lets Mario swing the hammer and waits for it. */
static void Hammer() {
    Player* mario = GetMario();
    if (as::Context::running()->isFirstCall()) {
        mario->m_StopWait->keepFlags |= wld::fld::player::STOP_KEEP_HAMMER_SWING;
    }
    as::Context* context;
    if (!(mario->m_StopWait->keepFlags & wld::fld::player::STOP_KEEP_HAMMER_SWING)) {
        mario->changeAnime("静止", 0, 0.0f, false, false);
        context = as::Context::running();
        context->m_ScriptContext->SetCustomInt(as::NATIVE_DONE);
    } else {
        context = as::Context::running();
        context->m_ScriptContext->SetCustomInt(as::NATIVE_SUSPEND);
    }
    context->m_AbortHandler = nullptr;
}

/** Ends the star's power. */
static void StarCancel() {
    Player* mario = GetMario();
    if (mario->isStar()) {
        mario->m_Star = false;
        mario->m_StarRequest = false;
        mario->m_StarTimer = 0;
        mario->m_ModelLoads.m_Model->getObj()->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_DEFAULT;
    }
    as::Context::current()->done();
}

/** Lets Mario blink for `frame` frames. */
static void StartBlink(s32 frame) {
    as::Context::current()->done();
    GetMario()->startBlink(frame);
}

/** Ends Mario's blinking. */
static void EndBlink() {
    as::Context::current()->done();
    GetMario()->endBlink();
}

// The collide mask of the field's ground tests (0x0210b6e080110b1d, the player's own mask
// outside the silhouette and plane modes).
static const u64 PLAYER_GROUND_COLLISION_MASK = 0x0210b6e080110b1d;

/** Whether Mario's damage event (or the one before it) still runs. */
static bool IsDamageEventBusy(Player* mario) {
    if (mario->m_InDamageEvent) {
        return true;
    }
    as::Context* event = mario->m_DamageEvent.get();
    return event != nullptr && event->m_State == as::Context::STATE_RUNNING;
}

/** Hurts Mario and runs the script function `func`. */
static void Damage(s32 damage, s32 type, s32 frame, f32 influence, wld::chr::ChrHandle obj, as::string& func,
                   bool direct, bool hpLimit1) {
    Player* mario = wld::fld::player::g_Manager->find("mario");
    if (IsDamageEventBusy(mario)) {
        as::Context::running()->wait();
        return;
    }
    const char* name = func.c_str();
    wld::chr::ChrHandle chr(obj);
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    mario->damage(damage, type, frame, influence, chr, name, nullptr, direct, hpLimit1, pos, -1.0f, -1.0f);
    as::Context::current()->done();
}

/** Hurts Mario and knocks him back in a direction. */
static void DamageKnockBack(s32 damage, s32 type, s32 frame, f32 knock_back_dir, f32 influence, bool direct,
                            bool hpLimit1) {
    Player* mario = wld::fld::player::g_Manager->find("mario");
    if (IsDamageEventBusy(mario)) {
        as::Context::running()->wait();
        return;
    }
    wld::chr::ChrHandle none;
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    mario->damage(damage, type, frame, influence, none, "player_damage_knockback", nullptr, direct, hpLimit1, pos,
                  -1.0f, knock_back_dir);
    as::Context::current()->done();
}

/**
 * Where the segment from `from` to `to` first meets a floor under Mario's collide mask (`to` when it meets
 * none).
 */
static math::Vec3 GetGroundPos(const math::Vec3& from, const math::Vec3& to) {
    as::Context::current()->done();
    Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    u64 mask = mario != nullptr ? mario->getCollisionMask() : PLAYER_GROUND_COLLISION_MASK;
    CollisionResult result;
    FaceFilter notFloor = [](const math::Vec3& normal) { f32 y = normal.get_y(); return collision::dbg::g_DebugFlag.m_FloorNormalY >= y; };
    bool hit = g_CollisionScene->checkSegment(&result, CollisionSegment(from, to), notFloor,
                                              mask);
    math::Vec3 out;
    unsigned long long a, b;
    if (hit) {
        std::memcpy(&a, &result.m_Hit.m_Pos, 8);
        std::memcpy(&b, reinterpret_cast<const char*>(&result.m_Hit.m_Pos) + 8, 8);
        // FAKE: no code; keeps a branch for the hit.
        FAKE_BARRIER_VOLATILE();
    } else {
        std::memcpy(&a, &to, 8);
        std::memcpy(&b, reinterpret_cast<const char*>(&to) + 8, 8);
    }
    std::memcpy(&out, &a, 8);
    std::memcpy(reinterpret_cast<char*>(&out) + 8, &b, 8);
    return out;
}

/** Hurts Mario and brings him back to `recover_pos`. */
static void DamageAndRecover(s32 damage, s32 type, math::Vec3 recover_pos, f32 recover_height, f32 influence,
                             bool direct, bool hpLimit1) {
    Player* mario = wld::fld::player::g_Manager->find("mario");
    if (IsDamageEventBusy(mario)) {
        as::Context::current()->done();
        return;
    }
    wld::chr::ChrHandle none;
    mario->damage(damage, type, 0, influence, none, "player_damage_and_recover", nullptr, direct, hpLimit1,
                  math::Vec3(recover_pos), recover_height, -1.0f);
    as::Context::current()->done();
}

/** Hurts Mario in Bowser's 2D stages and brings him back to `recover_pos`. */
static void DamageAndRecover2D(s32 damage, s32 type, math::Vec3 recover_pos, f32 recover_height, f32 influence,
                               bool direct, bool hpLimit1) {
    Player* mario = wld::fld::player::g_Manager->find("mario");
    if (IsDamageEventBusy(mario)) {
        as::Context::current()->done();
        return;
    }
    wld::chr::ChrHandle none;
    mario->damage(damage, type, 0, influence, none, "player_damage_and_recover_2d", nullptr, direct, hpLimit1,
                  math::Vec3(recover_pos), recover_height, -1.0f);
    as::Context::current()->done();
}

/** The mean of the positions in `q`. */
// FAKE: std::deque's begin and end written out, so that the test for an empty queue comes first.
static inline math::Vec3 AccumulateDequeVec3(const std::deque<math::Vec3>& q) {
    struct DequeRep {
        math::Vec3** first;
        math::Vec3** begin;
        math::Vec3** end;
        math::Vec3** end_cap;
        size_t start;
        size_t size;
    };
    const DequeRep* d = reinterpret_cast<const DequeRep*>(&q);
    math::Vec3** begin = d->begin;
    size_t start = d->start;
    math::Vec3** end_map = d->end;
    bool empty = (end_map == begin);
    math::Vec3** mp = begin + (start >> 8);
    const size_t* size_ptr;
    const math::Vec3* cur;
    const math::Vec3* end;
    if (!empty) {
        cur = *mp + (start & 255);
        size_t end_idx = d->size + start;
        size_ptr = &d->size;
        // FAKE: no code; from here on the compiler may not use what it knew about `size_ptr`.
        FAKE_VALUE(size_ptr);
        end = *(begin + (end_idx >> 8)) + (end_idx & 255);
    } else {
        size_ptr = reinterpret_cast<const size_t*>(
            __builtin_annotation(reinterpret_cast<uintptr_t>(&d->size), "fake"));
        cur = nullptr;
        end = nullptr;
    }
    math::Vec3 sum = math::Vec3::Zero();
    for (; cur != end;) {
        sum = sum + *cur;
        ++cur;
        if (cur - *mp == 256) {
            ++mp;
            cur = *mp;
        }
    }
    return sum / static_cast<f32>(*size_ptr);
}

/** The mean of Mario's positions of the last frames. */
static math::Vec3 GetAveragePos() {
    as::Context::current()->done();
    Player* mario = wld::fld::player::g_Manager->find("mario");
    return AccumulateDequeVec3(mario->m_PosHistory);
}

/** Whether `info` is a hit of Mario's feet on a mesh. */
static bool IsFootMeshHit(const collision::hit::HitInfo& info) {
    return info.m_Place == collision::hit::HIT_PLACE_ONGROUND && info.getType() == collision::hit::HIT_TYPE_MESH;
}

/** Whether the ground is under Mario's hit shape. */
static bool IsCollisionFootHit() {
    as::Context::current()->done();
    Player* mario = wld::fld::player::g_Manager->find("mario");
    if (mario != nullptr && mario->m_HitShape != nullptr) {
        const collision::hit::HitInfo* hit = mario->m_HitShape->m_HitInfos.find(
            [](const collision::hit::HitInfo& info) { return IsFootMeshHit(info); });
        if (hit != nullptr) {
            return true;
        }
    }
    return false;
}

/** Where Mario's feet touch a mesh; his position when they touch none. */
static math::Vec3 GetCollisionFootHitPos() {
    as::Context::current()->done();
    Player* mario = wld::fld::player::g_Manager->find("mario");
    if (mario == nullptr || mario->m_HitShape == nullptr) {
        return math::Vec3(0.0f, 0.0f, 0.0f);
    }
    const collision::hit::HitInfo* hit = mario->m_HitShape->m_HitInfos.find([](const collision::hit::HitInfo& info) {
        return IsFootMeshHit(info);
    });
    if (hit == nullptr) {
        return mario->m_Position;
    }
    const collision::result::ResultMeshHit* mesh = hit->GetResult<collision::result::ResultMeshHit>();
    if (mesh == nullptr) {
        return math::Vec3(0.0f, 0.0f, 0.0f);
    }
    return mesh->pos;
}

/**
 * The waiting character as an NPC handle (any other character gives an empty handle), as GetAccessWaitNpc,
 * converted to a character handle.
 */
static wld::chr::ChrHandle GetAccessWaitChara() {
    as::Context::current()->done();
    wld::chr::ChrHandle wait = wld::fld::player::g_Manager->m_Param->m_AccessWait;
    if (wld::chr::Chr* chr = wait.get()) {
        return wld::chr::ChrHandle(wld::fld::npc::NpcHandle(wld::chr::DynamicCast<wld::fld::npc::Npc>(chr)));
    }
    return wld::chr::ChrHandle(wld::fld::npc::NpcHandle());
}

/** The NPC Mario can access now. */
static wld::fld::npc::NpcHandle GetAccessWaitNpc() {
    as::Context::current()->done();
    wld::chr::ChrHandle wait = wld::fld::player::g_Manager->m_Param->m_AccessWait;
    if (wld::chr::Chr* chr = wait.get()) {
        return wld::fld::npc::NpcHandle(wld::chr::DynamicCast<wld::fld::npc::Npc>(chr));
    }
    return wld::fld::npc::NpcHandle();
}

/**
 * Reads the stick for Mario's state machine and returns the state it asks for. The stick counts for nothing
 * while walking is off, and not up and down in the background and in Bowser's 2D stages.
 */
static s32 CheckStickState() {
    Player* mario = wld::fld::player::g_Manager->find("mario");
    wld::fld::player::PlayerStateManager* states = mario->getStateManager();
    Player* owner = states->m_Player;
    wld::fld::player::PlayerKey& key = owner->getKey();
    bool noWalk = (key.keys.hold & wld::fld::player::KEY_WALK) == 0 || (key.disabled & wld::fld::player::KEY_WALK) != 0;
    bool inBackground = owner->isPeraType(wld::chr::PERA_BACKGROUND);
    bool koopa2D = owner->m_Koopa2D;
    bool noY = inBackground || koopa2D;
    s32 state = states->updateStick(noWalk, noY || noWalk);
    as::Context::current()->done();
    return state;
}

/** Hides the access balloon. */
static void EnableBalloonForceOff() {
    wld::fld::g_Manager->m_PlayerManager->m_Param->m_BalloonForceOff = true;
    ui::hud::Balloon* balloon = ui::g_Manager->m_Balloon;
    if (balloon->prepare()) {
        balloon->m_Model->setHiddenByScript(true);
    }
    as::Context::current()->done();
}

/** Moves Mario's picture back over his place, in `frame` frames. */
static void MoveDispOffsetToZero(f32 frame) {
    Player* mario = wld::fld::player::g_Manager->find("mario");
    mario->m_SystemCtrl->dispOffsetMove = math::Vec3::Zero();
    mario->m_SystemCtrl->dispOffsetTime = frame;
    if (frame <= 0.0f) {
        mario->m_SystemCtrl->dispOffsetPos = math::Vec3::Zero();
    }
    as::Context::current()->done();
}

/** Whether Mario is being hurt. */
static bool IsDamageEvent() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->m_InDamageEvent) {
        return true;
    }
    as::Context* context = mario->m_DamageEvent.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        return true;
    }
    context = mario->m_SystemCtrlEvent.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

/** Waits until Mario is no longer being hurt. */
static void WaitDamageEvent() {
    Player* mario = GetMario();
    bool busy;
    if (mario->m_InDamageEvent) {
        busy = true;
    } else {
        as::Context* context = mario->m_DamageEvent.get();
        if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
            busy = true;
        } else {
            context = mario->m_SystemCtrlEvent.get();
            busy = context != nullptr && context->m_State == as::Context::STATE_RUNNING;
        }
    }
    as::Context* context = as::Context::current();
    if (busy) {
        context->wait();
    } else {
        context->done();
    }
}

/** Ends what a hit made Mario do. */
static void ExitDamageEvent() {
    Player* mario = GetMario();
    if (mario->m_InDamageEvent) {
        mario->m_InDamageEvent = false;
        if (mario->m_DamageEvent.get() != nullptr) {
            mario->m_DamageType = 0;
            as::g_Manager->stopContext(mario->m_DamageEvent, true);
        }
        mario->m_InDamageEvent = false;
        mario->m_DamageType = 0;
        mario->m_DamageEvent.reset();
        mario->m_DamageChr.reset();
        mario->m_Flags->event &= ~EVENT_SET_DAMAGE_PARAM;
        // A damage parameter requested meanwhile takes effect now.
        if (mario->m_Flags->event & EVENT_SET_DAMAGE_PARAM_REQUEST) {
            mario->m_Flags->event &= ~EVENT_SET_DAMAGE_PARAM_REQUEST;
            mario->m_Flags->event |= EVENT_SET_DAMAGE_PARAM;
        }
    }
    as::Context::current()->done();
}

/** Waits while the game controls Mario because he was hurt. */
static void WaitSystemCtrlTypeDamage() {
    s32 type = GetMario()->m_SystemCtrl->type;
    as::Context* context = as::Context::current();
    if (type == wld::fld::player::SYSTEM_CTRL_DAMAGE) {
        context->wait();
    } else {
        context->done();
    }
}

/** The map object Mario can access now. */
static wld::fld::mobj::MobjHandle GetAccessWaitMobj() {
    as::Context::current()->done();
    wld::chr::ChrHandle wait = wld::fld::player::g_Manager->m_Param->m_AccessWait;
    if (wld::chr::Chr* chr = wait.get()) {
        return wld::fld::mobj::MobjHandle(wld::chr::DynamicCast<wld::fld::mobj::Mobj>(chr));
    }
    return wld::fld::mobj::MobjHandle();
}

/** The map object in front of Mario. */
static wld::chr::ChrHandle GetFrontMobj() {
    as::Context::current()->done();
    return wld::fld::player::g_Manager->m_Param->getFrontMobj();
}

/** Whether `obj` is what Mario can access now. */
static bool CheckAccessWaitObject(wld::chr::ChrHandle obj) {
    as::Context::current()->done();
    wld::fld::player::PlayerParam* param = wld::fld::player::g_Manager->m_Param.get();
    if (!param->m_AccessWaiting) {
        return false;
    }
    // FAKE: reads the handle's index before the first lookup.
    u32 index = obj.m_Index;
    FAKE_VALUE(index);
    return param->m_AccessWait.get() == obj.get();
}

/** The label of what the partner can tell about here. */
static as::string GetCaseMonoshiriLabel() {
    as::Context::current()->done();
    return as::string(wld::fld::player::g_Manager->m_Param->m_MonoshiriLabel.c_str());
}

/** Lets the stick move Mario only along the direction `dir`. */
static void SetStickLimit(f32 dir) {
    Player* mario = GetMario();
    f32 rad = nn::util::DegreeToRadian(-dir);
    f32 sin = std::sin(rad);
    f32 cos = std::cos(rad);
    mario->m_Key.keys.stickLocked = true;
    // The stick's up direction (0, 1) turned by -dir.
    mario->m_Key.keys.lockDirX = cos * 0.0f - sin;
    mario->m_Key.keys.lockDirY = sin * 0.0f + cos;
    as::Context::current()->done();
}

/** Whether Mario has run in more than a fifth of the last frames. */
static bool CheckRun() {
    Player* mario = GetMario();
    as::Context::current()->done();
    const std::deque<bool>& history = mario->m_RunHistory;
    f32 run = static_cast<f32>(std::accumulate(history.begin(), history.end(), static_cast<s64>(0)));
    return run / static_cast<f32>(history.size()) > 0.2f;
}

/** Whether `a` is lower than `b`, for sorting. */
static bool IsLower(const math::Vec3& a, const math::Vec3& b) {
    return a.get_y() < b.get_y();
}

/** How far Mario has just fallen. */
static f32 GetFallPower() {
    Player* mario = GetMario();
    as::Context::current()->done();
    const std::deque<math::Vec3>& history = mario->m_PosHistory;
    if (history.empty()) {
        return 0.0f;
    }
    std::deque<math::Vec3>::const_iterator low = std::min_element(history.begin(), history.end(), IsLower);
    std::deque<math::Vec3>::const_iterator high = std::max_element(history.begin(), history.end(), IsLower);
    return high->get_y() - low->get_y();
}

/** Sets the push on Mario along x and z. */
static void SetMovePower(f32 x, f32 z, bool forPaperModeGame) {
    Player* mario = GetMario();
    if (forPaperModeGame) {
        mario->m_MovePowerForPaperModeGame = true;
    } else {
        mario->m_MovePowerForPaperModeGame = false;
    }
    math::Vec3 power(x, 0.0f, z);
    // FAKE: no code; from here on the compiler may not use what it knew about `power._v`.
    FAKE_VALUE_FP(power._v);
    power.set_y(0.0f);
    FAKE_VALUE_FP(power._v);
    power.set_z(z);
    mario->m_MovePower._v = power._v;
    as::Context::current()->done();
}

/** The size of Bowser at `level` of his 2D stages. */
static f32 GetKoopa2DScale(s32 level) {
    as::Context::current()->done();
    GetMario();
    switch (level) {
    case 0:
        return 0.3f;
    case 1:
        return 1.0f;
    case 2:
        return 1.4f;
    case 3:
        return 3.1f;
    default:
        return 1.0f;
    }
}

/** The part hits: its shape (if any) collides and the part and its reaction are on. */
static bool IsPartHit(collision::hit::ShapeObj* part) {
    return (part->m_Owner == nullptr || part->m_Owner->isEnabled()) && part->m_Enabled && part->m_Active;
}

/** Whether Bowser breathes fire. */
static bool IsKoopaBreath() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    collision::hit::ShapeObj* breath = wld::chr::FindPart(mario->m_HitShape, "breath_hit");
    collision::hit::ShapeObj* root = wld::chr::FindPart(mario->m_HitShape, "breath_hit_nemoto");
    if (!breath->m_Active && !root->m_Active) {
        return false;
    }
    return IsPartHit(breath) || IsPartHit(root);
}

/** Ends Bowser's fire. */
static void ResetKoopaBreath() {
    as::Context::current()->done();
    if (Player* mario = GetMario()) {
        wld::fld::player::PlayerStateManager* states = mario->getStateManager();
        if (states->m_Current != nullptr && states->m_Current->m_Id == wld::fld::player::STATE_KOOPA_BREATH) {
            wld::fld::player::state::KoopaBreath* breath = static_cast<wld::fld::player::state::KoopaBreath*>(
                states->m_States[wld::fld::player::STATE_KOOPA_BREATH].get());
            mario->m_MoveSpeed = 0.0f;
            breath->reset(mario);
        }
    }
}

/** Whether Mario jumps. */
static bool IsJump() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    switch (mario->m_StateManager->m_Current->m_Id) {
    case wld::fld::player::STATE_JUMP:
    case wld::fld::player::STATE_FALL:
    case wld::fld::player::STATE_AIR_UP:
    case wld::fld::player::STATE_AIR_DOWN:
    case wld::fld::player::STATE_HIP_ATTACK:
    case wld::fld::player::STATE_JABARA_HIT_FALL:
        return true;
    default:
        return false;
    }
}

/** Whether Mario jumps as from a springboard. */
static bool IsJumpStandJump() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    return mario->isJumpStandData();
}

/** Whether Mario moves. */
static bool IsMoving() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    switch (state) {
    case wld::fld::player::STATE_WALK:
    case wld::fld::player::STATE_RUN:
    case wld::fld::player::STATE_JUMP:
    case wld::fld::player::STATE_FALL:
    case wld::fld::player::STATE_AIR_UP:
    case wld::fld::player::STATE_AIR_DOWN:
    case wld::fld::player::STATE_HIP_ATTACK:
    case wld::fld::player::STATE_JABARA_HIT_FALL:
        return true;
    default:
        return false;
    }
}

/** Shows the access balloon again. */
static void DisableBalloonForceOff() {
    wld::fld::g_Manager->m_PlayerManager->m_Param->m_BalloonForceOff = false;
    as::Context::current()->done();
}

/** Whether Mario is in the air over a place he must not come back to. */
static bool IsNoGroundNoRecverPos() {
    Player* mario = GetMario();
    bool result = false;
    if (!(mario->m_StatusFlags & wld::chr::STATUS_GROUND)) {
        if (IsRecoverCheckState(mario)) {
            result = CheckRecoverPos(mario->m_Position);
        }
    }
    as::Context::current()->done();
    return result;
}

/** Whether Mario is at a place he must not come back to. */
static bool IsNoRecverPos() {
    Player* mario = GetMario();
    bool result = false;
    if (IsRecoverCheckState(mario)) {
        result = CheckRecoverPos(mario->m_Position);
    }
    as::Context::current()->done();
    return result;
}

/** Whether Mario must not come back to `pos`. */
static bool CheckNoRecverPos(const math::Vec3& pos) {
    bool result = IsNoRecoverPos(GetMario(), pos);
    as::Context::current()->done();
    return result;
}

/** How often Mario has fallen off an edge. */
static s32 GetMugenFallCount() {
    s32 count = wld::fld::player::g_MoveWork.fallCount;
    as::Context::current()->done();
    return count;
}

/** Counts one more fall off an edge. */
static void AddMugenFallCount() {
    wld::fld::player::g_MoveWork.fallCount++;
    as::Context::current()->done();
}

static as::RegisterGlobalProperty s_ACTION_JUMP("player", "const as_s32 ACTION_JUMP", &ACTION_JUMP);
static as::RegisterGlobalProperty s_ACTION_HAMMER("player", "const as_s32 ACTION_HAMMER", &ACTION_HAMMER);
static as::RegisterGlobalProperty s_ACTION_OTOTO("player", "const as_s32 ACTION_OTOTO", &ACTION_OTOTO);
static as::RegisterGlobalProperty s_ACTION_AWAWA("player", "const as_s32 ACTION_AWAWA", &ACTION_AWAWA);
static as::RegisterGlobalProperty s_ACTION_FIRST_ATTACK("player", "const as_s32 ACTION_FIRST_ATTACK", &ACTION_FIRST_ATTACK);
static as::RegisterGlobalProperty s_ACTION_MENU("player", "const as_s32 ACTION_MENU", &ACTION_MENU);
static as::RegisterGlobalProperty s_ACTION_VIVIAN_HIDE("player", "const as_s32 ACTION_VIVIAN_HIDE", &ACTION_VIVIAN_HIDE);
static as::RegisterGlobalProperty s_ACTION_KOURA_ATTACK("player", "const as_s32 ACTION_KOURA_ATTACK", &ACTION_KOURA_ATTACK);
static as::RegisterGlobalProperty s_ACTION_KOURA_ATTACK_HOLD("player", "const as_s32 ACTION_KOURA_ATTACK_HOLD", &ACTION_KOURA_ATTACK_HOLD);
static as::RegisterGlobalProperty s_ACTION_KOURA_ATTACK_RET("player", "const as_s32 ACTION_KOURA_ATTACK_RET", &ACTION_KOURA_ATTACK_RET);
static as::RegisterGlobalProperty s_ACTION_CLOUDA_WIND("player", "const as_s32 ACTION_CLOUDA_WIND", &ACTION_CLOUDA_WIND);
static as::RegisterGlobalProperty s_ACTION_BARREL_MOVE("player", "const as_s32 ACTION_BARREL_MOVE", &ACTION_BARREL_MOVE);
static as::RegisterGlobalProperty s_ACTION_YOSHI_RIDE_FALL("player", "const as_s32 ACTION_YOSHI_RIDE_FALL", &ACTION_YOSHI_RIDE_FALL);
static as::RegisterGlobalProperty s_EVENT_ENTER("player", "const as_s32 EVENT_ENTER", &EVENT_ENTER);
static as::RegisterGlobalProperty s_EVENT_EXIT("player", "const as_s32 EVENT_EXIT", &EVENT_EXIT);
static as::RegisterGlobalProperty s_EVENT_TALK("player", "const as_s32 EVENT_TALK", &EVENT_TALK);
static as::RegisterGlobalProperty s_EVENT_EVENT("player", "const as_s32 EVENT_EVENT", &EVENT_EVENT);
static as::RegisterGlobalProperty s_EVENT_ITEMGET("player", "const as_s32 EVENT_ITEMGET", &EVENT_ITEMGET);
static as::RegisterGlobalProperty s_EVENT_NO_CINEMA("player", "const as_s32 EVENT_NO_CINEMA", &EVENT_NO_CINEMA);
static as::RegisterGlobalProperty s_EVENT_CAMERA_NO_FOLLOW("player", "const as_s32 EVENT_CAMERA_NO_FOLLOW", &EVENT_CAMERA_NO_FOLLOW);
static as::RegisterGlobalProperty s_EVENT_BATTLE("player", "const as_s32 EVENT_BATTLE", &EVENT_BATTLE);
static as::RegisterGlobalProperty s_EVENT_CAMERA_NO_SHIFT("player", "const as_s32 EVENT_CAMERA_NO_SHIFT", &EVENT_CAMERA_NO_SHIFT);
static as::RegisterGlobalProperty s_EVENT_STEALTH("player", "const as_s32 EVENT_STEALTH", &EVENT_STEALTH);
static as::RegisterGlobalProperty s_EVENT_FIELD_STOP("player", "const as_s32 EVENT_FIELD_STOP", &EVENT_FIELD_STOP);
static as::RegisterGlobalProperty s_EVENT_NO_JUMP("player", "const as_s32 EVENT_NO_JUMP", &EVENT_NO_JUMP);
static as::RegisterGlobalProperty s_EVENT_SET_DAMAGE_PARAM("player", "const as_s32 EVENT_SET_DAMAGE_PARAM", &EVENT_SET_DAMAGE_PARAM);
static as::RegisterGlobalProperty s_EVENT_SET_DAMAGE_PARAM_REQUEST("player", "const as_s32 EVENT_SET_DAMAGE_PARAM_REQUEST", &EVENT_SET_DAMAGE_PARAM_REQUEST);
static as::RegisterGlobalProperty s_EVENT_NG_FALL_JUMP("player", "const as_s32 EVENT_NG_FALL_JUMP", &EVENT_NG_FALL_JUMP);
static as::RegisterGlobalProperty s_EVENT_BATTLE_NO_MUTEKI("player", "const as_s32 EVENT_BATTLE_NO_MUTEKI", &EVENT_BATTLE_NO_MUTEKI);
static as::RegisterGlobalProperty s_EVENT_FORCE_CINEMA("player", "const as_s32 EVENT_FORCE_CINEMA", &EVENT_FORCE_CINEMA);
static as::RegisterGlobalProperty s_EVENT_PARTY_COMMAND("player", "const as_s32 EVENT_PARTY_COMMAND", &EVENT_PARTY_COMMAND);
static as::RegisterGlobalProperty s_EVENT_PARTY_CHANGE("player", "const as_s32 EVENT_PARTY_CHANGE", &EVENT_PARTY_CHANGE);
static as::RegisterGlobalProperty s_StopPriority_System("player", "const as_s32 StopPriority_System", &StopPriority_System);
static as::RegisterGlobalProperty s_StopPriority_Event("player", "const as_s32 StopPriority_Event", &StopPriority_Event);
static as::RegisterGlobalProperty s_StopPriority_MapLink("player", "const as_s32 StopPriority_MapLink", &StopPriority_MapLink);
static as::RegisterGlobalProperty s_StopPriority_Stealth("player", "const as_s32 StopPriority_Stealth", &StopPriority_Stealth);
static as::RegisterGlobalProperty s_StopPriority_ItemGet("player", "const as_s32 StopPriority_ItemGet", &StopPriority_ItemGet);
static as::RegisterGlobalProperty s_StopPriority_Pepalyze("player", "const as_s32 StopPriority_Pepalyze", &StopPriority_Pepalyze);
static as::RegisterGlobalProperty s_StopPriority_Encount("player", "const as_s32 StopPriority_Encount", &StopPriority_Encount);
static as::RegisterGlobalProperty s_StopPriority_Damage("player", "const as_s32 StopPriority_Damage", &StopPriority_Damage);
static as::RegisterGlobalProperty s_DamageType_Yoko("player", "const as_s32 DamageType_Yoko", &DamageType_Yoko);
static as::RegisterGlobalProperty s_DamageType_EnemyToge("player", "const as_s32 DamageType_EnemyToge", &DamageType_EnemyToge);
static as::RegisterGlobalProperty s_DamageType_EnemyYokoToge("player", "const as_s32 DamageType_EnemyYokoToge", &DamageType_EnemyYokoToge);
static as::RegisterGlobalProperty s_DamageType_Toge("player", "const as_s32 DamageType_Toge", &DamageType_Toge);
static as::RegisterGlobalProperty s_DamageType_YokoToge("player", "const as_s32 DamageType_YokoToge", &DamageType_YokoToge);
static as::RegisterGlobalProperty s_DamageType_Electric("player", "const as_s32 DamageType_Electric", &DamageType_Electric);
static as::RegisterGlobalProperty s_DamageType_Fire("player", "const as_s32 DamageType_Fire", &DamageType_Fire);
static as::RegisterGlobalProperty s_DamageType_Water("player", "const as_s32 DamageType_Water", &DamageType_Water);
static as::RegisterGlobalProperty s_DamageType_Fall("player", "const as_s32 DamageType_Fall", &DamageType_Fall);
static as::RegisterGlobalProperty s_DamageType_EnemyFire("player", "const as_s32 DamageType_EnemyFire", &DamageType_EnemyFire);
static as::RegisterGlobalProperty s_StickState_Stay("player", "const as_s32 StickState_Stay", &StickState_Stay);
static as::RegisterGlobalProperty s_StickState_Walk("player", "const as_s32 StickState_Walk", &StickState_Walk);
static as::RegisterGlobalProperty s_StickState_Run("player", "const as_s32 StickState_Run", &StickState_Run);
static as::RegisterGlobalFunction s_CustomStop("player", asFUNCTION(CustomStop), "void CustomStop(const ::string& stop_name, bool wait, bool keepui, bool wait_ground=true, bool no_move=true, int pri=player::StopPriority_Event, bool wait_state=true, bool no_hit=true, bool auto_fall=true, bool ride_off=true, bool stay_anim=true, bool no_reset=false)");
static as::RegisterGlobalFunction s_CustomStopNoResetPlayer("player", asFUNCTION(CustomStopNoResetPlayer), "void CustomStopNoResetPlayer(const ::string& stop_name, bool wait, bool keepui, bool wait_ground=true, bool no_move=true, int pri=player::StopPriority_Event, bool wait_state=true, bool no_hit=true, bool auto_fall=true, bool ride_off=true, bool stay_anim=true)");
static as::RegisterGlobalFunction s_Stop("player", asFUNCTION(Stop), "void Stop(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopNoResetPlayer("player", asFUNCTION(StopNoResetPlayer), "void StopNoResetPlayer(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopNoCancelParty("player", asFUNCTION(StopNoCancelParty), "void StopNoCancelParty(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopNoCancelPartyNoResetPlayer("player", asFUNCTION(StopNoCancelPartyNoResetPlayer), "void StopNoCancelPartyNoResetPlayer(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopWait("player", asFUNCTION(StopWait), "void StopWait(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopWaitNoCancelParty("player", asFUNCTION(StopWaitNoCancelParty), "void StopWaitNoCancelParty(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_WeakStopWait("player", asFUNCTION(WeakStopWait), "bool WeakStopWait(const ::string& stop_name=\"\", bool wait_ground=true, bool no_move=true, int pri=player::StopPriority_Damage, bool wait_state=true, bool no_hit=true, bool auto_fall=true)");
static as::RegisterGlobalFunction s_StopKeepUI("player", asFUNCTION(StopKeepUI), "void StopKeepUI(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopKeepUINoResetPlayer("player", asFUNCTION(StopKeepUINoResetPlayer), "void StopKeepUINoResetPlayer(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_StopWaitKeepUI("player", asFUNCTION(StopWaitKeepUI), "void StopWaitKeepUI(const ::string& stop_name=\"\")");
static as::RegisterGlobalFunction s_WeakStopWaitKeepUI("player", asFUNCTION(WeakStopWaitKeepUI), "bool WeakStopWaitKeepUI(const ::string& stop_name=\"\", bool wait_ground=true, bool no_move=true, int pri=player::StopPriority_Damage, bool wait_state=true, bool no_hit=true, bool auto_fall=true)");
static as::RegisterGlobalFunction s_IsStop("player", asFUNCTION(IsStop), "bool IsStop()");
static as::RegisterGlobalFunction s_IsStopRequest("player", asFUNCTION(IsStopRequest), "bool IsStopRequest()");
static as::RegisterGlobalFunction s_GetStopName("player", asFUNCTION(GetStopName), "string GetStopName()");
static as::RegisterGlobalFunction s_GetStopRequestName("player", asFUNCTION(GetStopRequestName), "string GetStopRequestName()");
static as::RegisterGlobalFunction s_CancelStopWaitLanding("player", asFUNCTION(CancelStopWaitLanding), "void CancelStopWaitLanding()");
static as::RegisterGlobalFunction s_SetNextNoWaitAccess("player", asFUNCTION(SetNextNoWaitAccess), "void SetNextNoWaitAccess()");
static as::RegisterGlobalFunction s_IsRestart("player", asFUNCTION(IsRestart), "bool IsRestart(const ::string& stop_name)");
static as::RegisterGlobalFunction s_Restart("player", asFUNCTION(Restart), "void Restart(const ::string& stop_name=\"\", bool return_status_flg = true)");
static as::RegisterGlobalFunction s_AutoRestart("player", asFUNCTION(AutoRestart), "void AutoRestart (const ::string& stop_name=\"\", as::ContextHandle handle=as::ContextHandle())");
static as::RegisterGlobalFunction s_ResetSystemCtrl("player", asFUNCTION(ResetSystemCtrl), "void ResetSystemCtrl()");
static as::RegisterGlobalFunction s_IsEnableReaction("player", asFUNCTION(IsEnableReaction), "bool IsEnableReaction()");
static as::RegisterGlobalFunction s_IsPinch("player", asFUNCTION(IsPinch), "bool IsPinch()");
static as::RegisterGlobalFunction s_CheckFreeSpace("player", asFUNCTION(CheckFreeSpace), "bool CheckFreeSpace()");
static as::RegisterGlobalFunction s_GetSleepMsec("player", asFUNCTION(GetSleepMsec), "f32 GetSleepMsec()");
static as::RegisterGlobalFunction s_DisableGameOver("player", asFUNCTION(DisableGameOver), "void DisableGameOver()");
static as::RegisterGlobalFunction s_EnableGameOver("player", asFUNCTION(EnableGameOver), "void EnableGameOver()");
static as::RegisterGlobalFunction s_ResetGameOver("player", asFUNCTION(ResetGameOver), "void ResetGameOver()");
static as::RegisterGlobalFunction s_SetGameOverFunc("player", asFUNCTION(SetGameOverFunc), "void SetGameOverFunc(const as::string& func_name)");
static as::RegisterGlobalFunction s_GameOver("player", asFUNCTION(GameOver), "void GameOver()");
static as::RegisterGlobalFunction s_EnableSilhouette("player", asFUNCTION(EnableSilhouette), "void EnableSilhouette()");
static as::RegisterGlobalFunction s_DisableSilhouette("player", asFUNCTION(DisableSilhouette), "void DisableSilhouette()");
static as::RegisterGlobalFunction s_EnableKeepStar("player", asFUNCTION(EnableKeepStar), "void EnableKeepStar()");
static as::RegisterGlobalFunction s_SetStealth("player", asFUNCTION(SetStealth), "void SetStealth(bool stealth)");
static as::RegisterGlobalFunction s_IsGround("player", asFUNCTION(IsGround), "bool IsGround()");
static as::RegisterGlobalFunction s_EnableHammerSE("player", asFUNCTION(EnableHammerSE), "void EnableHammerSE()");
static as::RegisterGlobalFunction s_DisableHammerSE("player", asFUNCTION(DisableHammerSE), "void DisableHammerSE()");
static as::RegisterGlobalFunction s_EnableHammerEffect("player", asFUNCTION(EnableHammerEffect), "void EnableHammerEffect()");
static as::RegisterGlobalFunction s_DisableHammerEffect("player", asFUNCTION(DisableHammerEffect), "void DisableHammerEffect()");
static as::RegisterGlobalFunction s_SetHammerEffectScale("player", asFUNCTION(SetHammerEffectScale), "void SetHammerEffectScale(float scale)");
static as::RegisterGlobalFunction s_ResetHammerEffectScale("player", asFUNCTION(ResetHammerEffectScale), "void ResetHammerEffectScale()");
static as::RegisterGlobalFunction s_Fall("player", asFUNCTION(Fall), "void Fall(const string& fall_anime, const string& land_anime, f32 ground_y=-1000.0f, bool move_xz=false)");
static as::RegisterGlobalFunction s_ChangeJumpParamOnce("player", asFUNCTION(ChangeJumpParamOnce), "void ChangeJumpParamOnce(const string& jump_name)");
static as::RegisterGlobalFunction s_Jump("player", asFUNCTION(Jump), "void Jump(void)");
static as::RegisterGlobalFunction s_JumpRollLow("player", asFUNCTION(JumpRollLow), "void JumpRollLow(void)");
static as::RegisterGlobalFunction s_JumpStandJump("player", asFUNCTION(JumpStandJump), "void JumpStandJump(float height)");
static as::RegisterGlobalFunction s_Hammer("player", asFUNCTION(Hammer), "void Hammer(void)");
static as::RegisterGlobalFunction s_HammerKeep("player", asFUNCTION(HammerKeep), "void HammerKeep(bool is_keep)");
static as::RegisterGlobalFunction s_DisableMoveStickX("player", asFUNCTION(DisableMoveStickX), "void DisableMoveStickX(bool disable)");
static as::RegisterGlobalFunction s_DisableMoveStickY("player", asFUNCTION(DisableMoveStickY), "void DisableMoveStickY(bool disable)");
static as::RegisterGlobalFunction s_IsDisableMoveStickX("player", asFUNCTION(IsDisableMoveStickX), "bool IsDisableMoveStickX()");
static as::RegisterGlobalFunction s_IsDisableMoveStickY("player", asFUNCTION(IsDisableMoveStickY), "bool IsDisableMoveStickY()");
static as::RegisterGlobalFunction s_LockHammerDir("player", asFUNCTION(LockHammerDir), "void LockHammerDir(f32 dir)");
static as::RegisterGlobalFunction s_UnlockHammerDir("player", asFUNCTION(UnlockHammerDir), "void UnlockHammerDir(void)");
static as::RegisterGlobalFunction s_LockConfettiDir("player", asFUNCTION(LockConfettiDir), "void LockConfettiDir(f32 dir)");
static as::RegisterGlobalFunction s_UnlockConfettiDir("player", asFUNCTION(UnlockConfettiDir), "void UnlockConfettiDir(void)");
static as::RegisterGlobalFunction s_DisableJump("player", asFUNCTION(DisableJump), "void DisableJump(bool disable)");
static as::RegisterGlobalFunction s_DisableAccess("player", asFUNCTION(DisableAccess), "void DisableAccess(bool disable)");
static as::RegisterGlobalFunction s_DisableWalk("player", asFUNCTION(DisableWalk), "void DisableWalk(bool disable)");
static as::RegisterGlobalFunction s_DisableHammer("player", asFUNCTION(DisableHammer), "void DisableHammer(bool disable)");
static as::RegisterGlobalFunction s_DisableMenu("player", asFUNCTION(DisableMenu), "void DisableMenu(bool disable, bool with_shortcut = true, bool release_timer_equip = true)");
static as::RegisterGlobalFunction s_DisableMenuForParty("player", asFUNCTION(DisableMenuForParty), "void DisableMenuForParty(bool disable)");
static as::RegisterGlobalFunction s_ForceEnableHelp("player", asFUNCTION(ForceEnableHelp), "void ForceEnableHelp(bool enabled)");
static as::RegisterGlobalFunction s_EnableMenuStopSE("player", asFUNCTION(EnableMenuStopSE), "void EnableMenuStopSE(bool enabled)");
static as::RegisterGlobalFunction s_EnableShortcutStopSE("player", asFUNCTION(EnableShortcutStopSE), "void EnableShortcutStopSE(bool enabled)");
static as::RegisterGlobalFunction s_DisableCallParty("player", asFUNCTION(DisableCallParty), "void DisableCallParty(bool disable)");
static as::RegisterGlobalFunction s_DisableSysAnime("player", asFUNCTION(DisableSysAnime), "void DisableSysAnime(bool disable)");
static as::RegisterGlobalFunction s_DisableFollowItem("player", asFUNCTION(DisableFollowItem), "void DisableFollowItem()");
static as::RegisterGlobalFunction s_EnableFollowItem("player", asFUNCTION(EnableFollowItem), "void EnableFollowItem()");
static as::RegisterGlobalFunction s_StarRequest("player", asFUNCTION(StarRequest), "void StarRequest()");
static as::RegisterGlobalFunction s_StarCancel("player", asFUNCTION(StarCancel), "void StarCancel()");
static as::RegisterGlobalFunction s_IsStar("player", asFUNCTION(IsStar), "bool IsStar()");
static as::RegisterGlobalFunction s_IsBlink("player", asFUNCTION(IsBlink), "bool IsBlink()");
static as::RegisterGlobalFunction s_StartBlink("player", asFUNCTION(StartBlink), "void StartBlink(int count)");
static as::RegisterGlobalFunction s_EndBlink("player", asFUNCTION(EndBlink), "void EndBlink()");
static as::RegisterGlobalFunction s_ActionFlgCheck("player", asFUNCTION(ActionFlgCheck), "bool ActionFlgCheck(int flag)");
static as::RegisterGlobalFunction s_SetActionFlg("player", asFUNCTION(SetActionFlg), "void SetActionFlg(int flag, bool set)");
static as::RegisterGlobalFunction s_GetDamageType("player", asFUNCTION(GetDamageType), "int GetDamageType()");
static as::RegisterGlobalFunction s_GetDamageChr("player", asFUNCTION(GetDamageChr), "chr::Handle GetDamageChr()");
static as::RegisterGlobalFunction s_Damage("player", asFUNCTION(Damage), "void Damage(int damage, int type, int frame, f32 influence=1.0f, chr::Handle obj = chr::Handle(), string& func=\"player_damage_event\", bool direct=false, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_DamageKnockBack("player", asFUNCTION(DamageKnockBack), "void DamageKnockBack(int damage, int type, int frame, f32 knock_back_dir, f32 influence=1.0f, bool direct=false, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_GetRecoverPos("player", asFUNCTION(GetRecoverPos), "math::Vec3 GetRecoverPos()");
static as::RegisterGlobalFunction s_SetRecoverPos("player", asFUNCTION(SetRecoverPos), "void SetRecoverPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetGroundPos("player", asFUNCTION(GetGroundPos), "math::Vec3 GetGroundPos(const math::Vec3& start, const math::Vec3& end)");
static as::RegisterGlobalFunction s_DamageAndRecover("player", asFUNCTION(DamageAndRecover), "void DamageAndRecover(int damage, int type, math::Vec3 recover_pos, f32 recover_height=-1.0f, f32 influence=1.0f, bool direct=false, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_DamageAndRecover2D("player", asFUNCTION(DamageAndRecover2D), "void DamageAndRecover2D(int damage, int type, math::Vec3 recover_pos, f32 recover_height, f32 influence=1.0f, bool direct=false, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_DamageOnlyHP("player", asFUNCTION(DamageOnlyHP), "void DamageOnlyHP (int damage, bool hpLimit1=false)");
static as::RegisterGlobalFunction s_IsDamageEvent("player", asFUNCTION(IsDamageEvent), "bool IsDamageEvent(void)");
static as::RegisterGlobalFunction s_WaitDamageEvent("player", asFUNCTION(WaitDamageEvent), "void WaitDamageEvent(void)");
static as::RegisterGlobalFunction s_ExitDamageEvent("player", asFUNCTION(ExitDamageEvent), "void ExitDamageEvent()");
static as::RegisterGlobalFunction s_IsSystemCtrlTypeDamage("player", asFUNCTION(IsSystemCtrlTypeDamage), "bool IsSystemCtrlTypeDamage(void)");
static as::RegisterGlobalFunction s_WaitSystemCtrlTypeDamage("player", asFUNCTION(WaitSystemCtrlTypeDamage), "void WaitSystemCtrlTypeDamage(void)");
static as::RegisterGlobalFunction s_GetAveragePos("player", asFUNCTION(GetAveragePos), "math::Vec3 GetAveragePos()");
static as::RegisterGlobalFunction s_EventFlgCheck("player", asFUNCTION(EventFlgCheck), "bool EventFlgCheck(u32 flg)");
static as::RegisterGlobalFunction s_EventOn("player", asFUNCTION(EventOn), "void EventOn(u32 flg)");
static as::RegisterGlobalFunction s_EventOff("player", asFUNCTION(EventOff), "void EventOff(u32 flg)");
static as::RegisterGlobalFunction s_GetWalkSpeed("player", asFUNCTION(GetWalkSpeed), "f32 GetWalkSpeed(void)");
static as::RegisterGlobalFunction s_GetRunSpeed("player", asFUNCTION(GetRunSpeed), "f32 GetRunSpeed(void)");
static as::RegisterGlobalFunction s_IsCollisionFootHit("player", asFUNCTION(IsCollisionFootHit), "bool IsCollisionFootHit(void)");
static as::RegisterGlobalFunction s_GetCollisionFootHitPos("player", asFUNCTION(GetCollisionFootHitPos), "math::Vec3 GetCollisionFootHitPos(void)");
static as::RegisterGlobalFunction s_GetAccessWaitChara("player", asFUNCTION(GetAccessWaitChara), "Handle GetAccessWaitChara()");
static as::RegisterGlobalFunction s_GetAccessWaitNpc("player", asFUNCTION(GetAccessWaitNpc), "Handle GetAccessWaitNpc()");
static as::RegisterGlobalFunction s_GetAccessWaitMobj("player", asFUNCTION(GetAccessWaitMobj), "Handle GetAccessWaitMobj()");
static as::RegisterGlobalFunction s_GetFrontMobj("player", asFUNCTION(GetFrontMobj), "Handle GetFrontMobj()");
static as::RegisterGlobalFunction s_CheckAccessWaitObject("player", asFUNCTION(CheckAccessWaitObject), "bool CheckAccessWaitObject(chr::Handle obj)");
static as::RegisterGlobalFunction s_GetCaseMonoshiriLabel("player", asFUNCTION(GetCaseMonoshiriLabel), "string GetCaseMonoshiriLabel()");
static as::RegisterGlobalFunction s_CheckStickState("player", asFUNCTION(CheckStickState), "s32 CheckStickState()");
static as::RegisterGlobalFunction s_SetStickLimit("player", asFUNCTION(SetStickLimit), "void SetStickLimit(f32 dir)");
static as::RegisterGlobalFunction s_CheckRun("player", asFUNCTION(CheckRun), "bool CheckRun()");
static as::RegisterGlobalFunction s_GetFallPower("player", asFUNCTION(GetFallPower), "f32 GetFallPower()");
static as::RegisterGlobalFunction s_SetMovePower("player", asFUNCTION(SetMovePower), "void SetMovePower(float x, float z, bool forPaperModeGame)");
static as::RegisterGlobalFunction s_SetMovePowerY("player", asFUNCTION(SetMovePowerY), "void SetMovePowerY(float y)");
static as::RegisterGlobalFunction s_SetStickMoveScale("player", asFUNCTION(SetStickMoveScale), "void SetStickMoveScale(float scale)");
static as::RegisterGlobalFunction s_SetDisableMoveX("player", asFUNCTION(SetDisableMoveX), "void SetDisableMoveX(bool negative, bool positive)");
static as::RegisterGlobalFunction s_NoStickUp_ForCameraFlip("player", asFUNCTION(NoStickUp_ForCameraFlip), "void NoStickUp_ForCameraFlip()");
static as::RegisterGlobalFunction s_SetCheckToHitMapSide("player", asFUNCTION(SetCheckToHitMapSide), "void SetCheckToHitMapSide(bool enable)");
static as::RegisterGlobalFunction s_SetCheckToHitMapLower("player", asFUNCTION(SetCheckToHitMapLower), "void SetCheckToHitMapLower(bool enable)");
static as::RegisterGlobalFunction s_IsEnableCallPartyHint("player", asFUNCTION(IsEnableCallPartyHint), "bool IsEnableCallPartyHint(void)");
static as::RegisterGlobalFunction s_IsBackGround("player", asFUNCTION(IsBackGround), "bool IsBackGround(void)");
static as::RegisterGlobalFunction s_IsDotMode("player", asFUNCTION(IsDotMode), "bool IsDotMode(void)");
static as::RegisterGlobalFunction s_RequestEntryNormalMode("player", asFUNCTION(RequestEntryNormalMode), "void RequestEntryNormalMode(void)");
static as::RegisterGlobalFunction s_RequestMarioSide("player", asFUNCTION(RequestMarioSide), "void RequestMarioSide(void)");
static as::RegisterGlobalFunction s_RequestPeachSide("player", asFUNCTION(RequestPeachSide), "void RequestPeachSide(void)");
static as::RegisterGlobalFunction s_RequestKoopaSide("player", asFUNCTION(RequestKoopaSide), "void RequestKoopaSide(void)");
static as::RegisterGlobalFunction s_IsMarioSide("player", asFUNCTION(IsMarioSide), "bool IsMarioSide(void)");
static as::RegisterGlobalFunction s_IsPeachSide("player", asFUNCTION(IsPeachSide), "bool IsPeachSide(void)");
static as::RegisterGlobalFunction s_IsKoopaSide("player", asFUNCTION(IsKoopaSide), "bool IsKoopaSide(void)");
static as::RegisterGlobalFunction s_SetKoopa2DMode("player", asFUNCTION(SetKoopa2DMode), "void SetKoopa2DMode(int level)");
static as::RegisterGlobalFunction s_GetKoopa2DLevel("player", asFUNCTION(GetKoopa2DLevel), "int GetKoopa2DLevel()");
static as::RegisterGlobalFunction s_GetKoopa2DScale("player", asFUNCTION(GetKoopa2DScale), "float GetKoopa2DScale(int level)");
static as::RegisterGlobalFunction s_IsKoopaBreath("player", asFUNCTION(IsKoopaBreath), "bool IsKoopaBreath(void)");
static as::RegisterGlobalFunction s_ResetKoopaBreath("player", asFUNCTION(ResetKoopaBreath), "void ResetKoopaBreath(void)");
static as::RegisterGlobalFunction s_SetPeachSizeNormal("player", asFUNCTION(SetPeachSizeNormal), "void SetPeachSizeNormal(void)");
static as::RegisterGlobalFunction s_SetPeachSizeBig("player", asFUNCTION(SetPeachSizeBig), "void SetPeachSizeBig(void)");
static as::RegisterGlobalFunction s_SetPeachSizeSmall("player", asFUNCTION(SetPeachSizeSmall), "void SetPeachSizeSmall(void)");
static as::RegisterGlobalFunction s_IsJump("player", asFUNCTION(IsJump), "bool IsJump(void)");
static as::RegisterGlobalFunction s_IsJumpStandJump("player", asFUNCTION(IsJumpStandJump), "bool IsJumpStandJump(void)");
static as::RegisterGlobalFunction s_IsStay("player", asFUNCTION(IsStay), "bool IsStay(void)");
static as::RegisterGlobalFunction s_IsMoving("player", asFUNCTION(IsMoving), "bool IsMoving(void)");
static as::RegisterGlobalFunction s_IsKaitenHammer("player", asFUNCTION(IsKaitenHammer), "bool IsKaitenHammer(void)");
static as::RegisterGlobalFunction s_IsKaitenHammerStart("player", asFUNCTION(IsKaitenHammerStart), "bool IsKaitenHammerStart(void)");
static as::RegisterGlobalFunction s_IsKaitenHammerSwing("player", asFUNCTION(IsKaitenHammerSwing), "bool IsKaitenHammerSwing(void)");
static as::RegisterGlobalFunction s_IsPartyAbility("player", asFUNCTION(IsPartyAbility), "bool IsPartyAbility(void)");
static as::RegisterGlobalFunction s_ApplyYoshiColor("player", asFUNCTION(ApplyYoshiColor), "void ApplyYoshiColor(void)");
static as::RegisterGlobalFunction s_OutsideFlgNoEncountOff("player", asFUNCTION(OutsideFlgNoEncountOff), "void OutsideFlgNoEncountOff()");
static as::RegisterGlobalFunction s_OutsideFlgNoEncountOn("player", asFUNCTION(OutsideFlgNoEncountOn), "void OutsideFlgNoEncountOn()");
static as::RegisterGlobalFunction s_OutsideFlgNoTouchItemOff("player", asFUNCTION(OutsideFlgNoTouchItemOff), "void OutsideFlgNoTouchItemOff()");
static as::RegisterGlobalFunction s_OutsideFlgNoTouchItemOn("player", asFUNCTION(OutsideFlgNoTouchItemOn), "void OutsideFlgNoTouchItemOn()");
static as::RegisterGlobalFunction s_EnableBalloonForceOff("player", asFUNCTION(EnableBalloonForceOff), "void EnableBalloonForceOff()");
static as::RegisterGlobalFunction s_DisableBalloonForceOff("player", asFUNCTION(DisableBalloonForceOff), "void DisableBalloonForceOff()");
static as::RegisterGlobalFunction s_IsNoGroundNoRecverPos("player", asFUNCTION(IsNoGroundNoRecverPos), "bool IsNoGroundNoRecverPos()");
static as::RegisterGlobalFunction s_IsNoRecverPos("player", asFUNCTION(IsNoRecverPos), "bool IsNoRecverPos()");
static as::RegisterGlobalFunction s_CheckNoRecverPos("player", asFUNCTION(CheckNoRecverPos), "bool CheckNoRecverPos(const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetMugenFallCount("player", asFUNCTION(GetMugenFallCount), "as_s32 GetMugenFallCount()");
static as::RegisterGlobalFunction s_AddMugenFallCount("player", asFUNCTION(AddMugenFallCount), "void AddMugenFallCount()");
static as::RegisterGlobalFunction s_MoveDispOffsetToZero("player", asFUNCTION(MoveDispOffsetToZero), "void MoveDispOffsetToZero(as_f32 frame)");
static as::RegisterGlobalFunction s_UsePushAnime("player", asFUNCTION(UsePushAnime), "void UsePushAnime(bool pushanime)");
static as::RegisterGlobalFunction s_SetDisablePinchAnim("player", asFUNCTION(SetDisablePinchAnim), "void SetDisablePinchAnim(bool disable)");
static as::RegisterGlobalFunction s_EnableHipAttack("player", asFUNCTION(EnableHipAttack), "void EnableHipAttack()");
static as::RegisterGlobalFunction s_DisableHipAttack("player", asFUNCTION(DisableHipAttack), "void DisableHipAttack()");
static as::RegisterGlobalFunction s_IsPartyNoFollowArea("player", asFUNCTION(IsPartyNoFollowArea), "bool IsPartyNoFollowArea()");
static as::RegisterGlobalFunction s_IsPartyForceRecoverArea("player", asFUNCTION(IsPartyForceRecoverArea), "bool IsPartyForceRecoverArea()");
static as::RegisterGlobalFunction s_GetPartyNoFollowWarpPos("player", asFUNCTION(GetPartyNoFollowWarpPos), "math::Vec3 GetPartyNoFollowWarpPos()");
static as::RegisterGlobalFunction s_GetPartyForceRecoverWarpPos("player", asFUNCTION(GetPartyForceRecoverWarpPos), "math::Vec3 GetPartyForceRecoverWarpPos()");
static as::RegisterGlobalFunction s_PlayStampSE("player", asFUNCTION(PlayStampSE), "void PlayStampSE()");
