// The script namespace `player`: changing Mario's paper mode, rides and partner abilities.

#include <cmath>
#include <cstring>
#include <list>
#include <string_view>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "collision/object/obj_root.h"
#include "math/vector.h"
#include "wld/base/model.h"
#include "wld/cam/manager.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/state.h"

using namespace wld::fld::player;


/** Turns Mario into a paper plane that flies in the direction `dir`. */
static void ToPlaneMode(f32 dir) {
    GetMario()->toPlaneMode(dir);
    as::Context::current()->done();
}

/** Whether Mario is a paper boat. */
static bool IsShipMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_SHIP;
}

/** Rolls Mario up at once. */
static void ToRollModeImmediate() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->toRollModeImmediate();
}

/** Seats Mario on Yoshi. */
static void BeginYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags |= wld::chr::STYLE_YOSHI_RIDE;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

/** Takes Mario off Yoshi. */
static void EndYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags &= ~wld::chr::STYLE_YOSHI_RIDE;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

/** Lets Mario carry a barrel. */
static void BeginBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags |= wld::chr::STYLE_BARREL_LIFT;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

/** Ends the carrying of a barrel. */
static void EndBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags &= ~wld::chr::STYLE_BARREL_LIFT;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

/** Lets Vivian pull Mario into the shadows. */
static void BeginVivianHide() {
    GetMario()->beginVivianHide();
    as::Context::current()->done();
}

/** Lets Mario out of the shadows. */
static void EndVivianHide() {
    GetMario()->endVivianHide();
    as::Context::current()->done();
}

/** Whether the button of the partner's ability is still held. */
static bool IsKeepPartyAbilityButton() {
    as::Context::current()->done();
    return (GetMario()->m_Key.keys.hold & BUTTON_PARTY_ABILITY) != 0;
}

/** Holds Mario still while the partner uses its ability. */
static void BeginPartyAbilityStop() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StateManager->change(STATE_PARTY_ABILITY);
}
/** Ends BeginPartyAbilityStop. */
static void EndPartyAbilityStop() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->isState(STATE_STOP)) {
        mario->m_StopWait->partyAbilityStop = false;
    }
    if (mario->getStateManager()->m_Current->m_Id == STATE_PARTY_ABILITY) {
        if (mario->m_StatusFlags & wld::chr::STATUS_GROUND) {
            mario->m_StateManager->change(STATE_STAY);
        } else {
            mario->m_StateManager->change(STATE_FALL);
        }
    }
}
/** Waits until the plane mode has reached its PLANE_STEP_SHORTCUT step. */
static void WaitStartPlaneMode() {
    Player* mario = GetMario();
    bool started = false;
    if (mario->isState(STATE_PLANE_MODE)) {
        state::PlaneMode* plane =
            static_cast<state::PlaneMode*>(mario->m_StateManager->m_States[STATE_PLANE_MODE].get());
        started = plane->m_Step == state::PLANE_STEP_SHORTCUT;
    }
    as::Context* context = as::Context::current();
    if (started) {
        context->done();
    } else {
        context->wait();
    }
}
/**
 * Starts the ship mode, the ship heading to `toPos` and turned to `dir`; waits while the start state runs.
 */
static void ToShipMode(const math::Vec3& toPos, f32 dir) {
    Player* mario = GetMario();
    if (as::Context::running()->isFirstCall()) {
        wld::base::StateManager<Player, PlayerStateId>* manager = mario->m_StateManager.get();
        state::BeginShipMode* begin =
            static_cast<state::BeginShipMode*>(manager->m_States[STATE_SHIP_MODE_START].get());
        begin->m_Pos = toPos;
        begin->m_Angle = dir;
        manager->change(STATE_SHIP_MODE_START);
        as::Context::running()->wait();
        return;
    }
    State* current = mario->m_StateManager->m_Current;
    if (current != nullptr && current->m_Id == STATE_SHIP_MODE_START) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}

/** Ends the ship mode, the ship landing at `toPos` turned to `dir`; waits while the end state runs. */
static void EndShipMode(const math::Vec3& toPos, f32 dir) {
    Player* mario = GetMario();
    if (as::Context::running()->isFirstCall()) {
        PlayerStateManager* manager = mario->getStateManager();
        state::EndShipMode* end =
            static_cast<state::EndShipMode*>(manager->m_States[STATE_SHIP_MODE_END].get());
        end->m_LandPos = toPos;
        end->m_LandDir = dir;
        manager->change(STATE_SHIP_MODE_END);
        as::Context::running()->wait();
        return;
    }
    State* current = mario->getStateManager()->m_Current;
    if (current != nullptr && current->m_Id == STATE_SHIP_MODE_END) {
        as::Context::running()->wait();
        return;
    }
    as::Context::current()->done();
}
/** Whether Mario is charging the spin with the hammer. */
static bool IsKaitenHammerCharge() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (!mario->isState(STATE_KAITEN_HAMMER_START)) {
        return false;
    }
    return static_cast<state::HammerKaiten*>(mario->m_StateManager->m_States[STATE_KAITEN_HAMMER_START].get())
               ->m_Step > 0;
}
/** Neither a paper mode (slit, roll, ship, plane) nor a style change or the jabara grab runs. */
static bool IsNormalMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    PlayerStateManager* manager = mario->getStateManager();
    State* current = manager->m_Current;
    bool special = true;
    if (current == nullptr) {
        // FAKE: keeps the `b.hs` branch instead of folding into `cset` (fed to the closing assume).
        if (__builtin_expect((u32)(mario->m_Pera->m_Type - wld::chr::PERA_SLIT) < 3, 1)) {
        } else {
            special = false;
            FAKE_VALUE(mario);
        }
    } else if (current->m_Id != STATE_PLANE_MODE &&
               (u32)(mario->m_Pera->m_Type - wld::chr::PERA_SLIT) >= 3) {
        switch (current->m_Id) {
        case STATE_STOP:
            if (!mario->isPrevState(STATE_JABARA_GRAB)) {
                special = false;
                // FAKE: keeps `b.eq` instead of folding into `cset`.
                FAKE_VALUE(mario);
            }
            break;
        case STATE_STYLE_CHANGE: {
            s32 nextId = static_cast<StyleChangeState*>(current)->getNextId();
            // FAKE: `__builtin_annotation` keeps `special = true` as an opaque i1 across both
            // arms so MachineSink leaves `mov w8, #1` in this block (before `cmp w9, #0x17`) and
            // BranchFolding drops the branch; `FAKE_VALUE(mario)` prevents early SimplifyCFG fold.
#if MATCHING
            special = __builtin_annotation(true, "fake");
#endif
            if (nextId != STATE_JABARA_GRAB) {
                FAKE_VALUE(mario);
            }
            break;
        }
        // FAKE: keeps 4 switch clusters at SelectionDAGBuilder so the jump table emits and merges
        // `STATE_JABARA_GRAB..STATE_ROLL_MODE_END` directly to the `eor` epilogue (`0x8eda7c`).
        case STATE_HIP_ATTACK:
            special = false;
            FAKE_VALUE(mario);
            break;
        case STATE_JABARA_GRAB:
        case STATE_SHIP_MODE_START:
        case STATE_SHIP_MODE_END:
        case STATE_SLIT_MODE_START:
        case STATE_SLIT_MODE_END:
        case STATE_ROLL_MODE_START:
        case STATE_ROLL_MODE_END:
            break;
        default:
            special = false;
            break;
        }
    }
    // FAKE: keeps `FAKE_VALUE(mario)` live in IR on `special == false` paths (`DeadMI` drops the
    // asm later while `special` stays known-true on the remaining paths).
    __builtin_assume(special || (uintptr_t)mario != 0x1234);
    return !special;
}
/** Stops the rolling Mario. */
static void RollModeMoveReset() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->getStateManager()->m_Roll.reset(mario);
}
/** Whether the rolled-up Mario has no room to unroll. */
static bool IsRollNarrowArea() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario->isPeraType(wld::chr::PERA_ROLL) || mario->isState(STATE_ROLL_MODE_START) ||
        mario->isState(STATE_ROLL_MODE_END)) {
        return !mario->getStateManager()->canEndRollMode();
    }
    return false;
}
/**
 * Ends the paper mode, the plane, the ship or the jabara grab with its animation; the partner says hello
 * afterwards when the mode asked for it.
 */
static void ToNormalMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario == nullptr) {
        return;
    }
    s32 type = mario->m_Pera->m_Type;
    if (type == wld::chr::PERA_SLIT) {
        if (!mario->isSlitNarrowArea()) {
            mario->m_StateManager->change(STATE_SLIT_MODE_END);
            mario->m_MoveSpeed = 0.0f;
            for (wld::fld::party::Party* party : wld::fld::party::g_Manager->getPartyList()) {
                if (party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) {
                    party->changeState(wld::fld::party::STATE_END_SLIT_MODE);
                }
            }
        }
        goto clear;
    } else if (type == wld::chr::PERA_ROLL) {
        mario->m_StateManager->change(STATE_ROLL_MODE_END);
        mario->m_MoveSpeed = 0.0f;
        mario->m_SystemCtrl->shipModeEnded = true;
    } else {
        PlayerStateManager* manager = mario->getStateManager();
        State* current = manager->m_Current;
        if (current != nullptr && current->m_Id == STATE_PLANE_MODE) {
            manager->m_Player->onAnimeEvent(0);
            if (manager->m_Player->m_Pera != nullptr) {
                manager->m_Player->m_Pera->update();
            }
            State* now = mario->m_StateManager->m_Current;
            if (now->m_Id == STATE_PLANE_MODE) {
                static_cast<state::PlaneMode*>(now)->m_SkipChecks = true;
            }
        } else if (type == wld::chr::PERA_SHIP) {
            state::EndShipMode* end =
                static_cast<state::EndShipMode*>(manager->m_States[STATE_SHIP_MODE_END].get());
            end->setLanding(mario->m_Position, mario->m_Dir);
            manager->change(STATE_SHIP_MODE_END);
            mario->m_MoveSpeed = 0.0f;
        } else if (current != nullptr &&
                   (current->m_Id == STATE_JABARA_GRAB ||
                    (current->m_Id == STATE_STOP && mario->isPrevState(STATE_JABARA_GRAB)) ||
                    (current->m_Id == STATE_STYLE_CHANGE &&
                     static_cast<StyleChangeState*>(current)->getNextId() == STATE_JABARA_GRAB))) {
            manager->endJabaraGrabImmediate();
            mario->m_MoveSpeed = 0.0f;
        } else {
            goto clear;
        }
    }
    if (mario->m_SystemCtrl->shipModeEnded) {
        mario->startPartyHello();
    }
clear:
    mario->m_SystemCtrl->shipModeEnded = false;
}

/** Waits while a mode change, the style change or the plane runs, or a partner is in the slit mode. */
static void WaitToNormalMode() {
    Player* mario = GetMario();
    State* current = mario->m_StateManager->m_Current;
    if (current != nullptr) {
        if ((u32)(current->m_Id - STATE_SHIP_MODE_START) < 6 || current->m_Id == STATE_STYLE_CHANGE) {
            as::Context::running()->wait();
            return;
        }
        // FAKE: a value barrier on current: main reads m_Id again for the plane test.
        FAKE_VALUE(current);
        if (current->m_Id == STATE_PLANE_MODE) {
            as::Context::running()->wait();
            return;
        }
    }
    for (wld::fld::party::Party* party : wld::fld::party::g_Manager->getPartyList()) {
        if (party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE) {
            as::Context::running()->wait();
            return;
        }
    }
    as::Context::current()->done();
}

// Sets the character's motion when it has a motion source and the motion differs, as Chr::changeMotion
// does.
// FAKE: always_inline (Chr::changeMotion is noinline for its other callers).
__attribute__((always_inline)) static inline void ChangeMotionInline(wld::chr::Chr* chr, const char* name) {
    if (chr->m_ModelLoads.m_MotionSource == nullptr) {
        return;
    }
    if (std::strcmp(chr->m_ModelLoads.m_MotionName.c_str(), name) == 0) {
        return;
    }
    chr->m_ModelLoads.m_MotionName.assign(name);
    chr->m_ModelLoads.reload();
}

/**
 * Ends the paper mode, the plane, the ship, the jabara and the spin hammer at once; without `noPartyHello`
 * the partner says hello at once when the mode asked for it.
 */
static void ToNormalModeImmediateEx(bool noPartyHello) {
    Player* mario = GetMario();
    wld::fld::party::Party* party = wld::fld::party::g_Manager->m_Following;
    if (mario->isPeraType(wld::chr::PERA_SLIT) || mario->getStateManager()->isSlitModeChange()) {
        if (mario->isState(STATE_SLIT_MODE_START) || mario->isState(STATE_SLIT_MODE_END)) {
            mario->m_StateManager->change(STATE_STAY);
        }
        mario->getStateManager()->endSlitModeImmediate();
        if (party != nullptr && (party->m_StyleFlags & wld::chr::STYLE_SLIT_MODE)) {
            party->changeAnime("静止", 0, 0.0f, false, false);
            ChangeMotionInline(party, "通常");
            party->m_StyleFlags &= ~wld::chr::STYLE_SLIT_MODE;
            if (party->m_Pera != nullptr) {
                party->m_Pera->update();
            }
        }
    } else if (mario->isRollModeAll()) {
        if (mario->isState(STATE_ROLL_MODE_START) || mario->isState(STATE_ROLL_MODE_END)) {
            mario->m_StateManager->change(STATE_STAY);
        }
        mario->getStateManager()->endRollModeImmediate();
    } else if (mario->isPlaneMode()) {
        mario->m_SystemCtrl->immediateEnd = true;
        mario->m_StateManager->change(STATE_STAY);
        mario->getStateManager()->endPlaneModeImmediate();
    } else if (mario->isPeraType(wld::chr::PERA_SHIP)) {
        mario->getStateManager()->endShipModeImmediate();
    } else if (mario->isJabaraGrabAll()) {
        mario->getStateManager()->endJabaraGrabImmediate();
    } else if (mario->getStateManager()->isHammerKaiten()) {
        mario->getStateManager()->endHammerKaitenImmediate();
    } else if (mario->getStateManager()->isJabaraJump()) {
        mario->getStateManager()->endJabaraJumpImmediate();
    } else if (mario->isBarrelLift() && party != nullptr) {
        party->forceCancelAction();
    }
    mario->m_SystemCtrl->immediateEnd = false;
    if (!noPartyHello && mario->m_SystemCtrl->shipModeEnded) {
        mario->m_SystemCtrl->shipModeEnded = false;
        mario->startPartyHelloImmediate();
    }
    as::Context::current()->done();
}

/** The part `name` of a hit shape, or an empty part that is not active. */
// FAKE: always_inline, so that it is inlined at every use, as in main.
__attribute__((always_inline)) static inline collision::hit::ShapeObj* FindPart(collision::object::ObjRoot* hitShape,
                                                                               std::string_view name) {
    collision::hit::ShapeObj* shape =
        reinterpret_cast<collision::object::ShapeList*>(&hitShape->m_Shapes)->GetShape(name);
    if (shape == nullptr) {
        static collision::hit::ShapeObj s_Empty = []() {
            collision::hit::ShapeObj empty;
            empty.m_Active = false;
            return empty;
        }();
        shape = &s_Empty;
    }
    return shape;
}

/** The player's collision shape is in the group of Vivian's hiding. */
static bool IsVivianShadow() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return FindPart(mario->m_HitShape, ".")->m_Group == VIVIAN_HIDE_GROUP;
}

/** The same, or the player is still hidden by Vivian (ACTION_VIVIAN_HIDE). */
static bool IsVivianShadowAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (FindPart(mario->m_HitShape, ".")->m_Group == VIVIAN_HIDE_GROUP) {
        return true;
    }
    return (mario->m_Flags->action & ACTION_VIVIAN_HIDE) != 0;
}
/** Sets whether Mario must stay paper-thin. */
static void SetFixedSlitMode(bool fixed) {
    g_MoveWork.fixedSlitMode = fixed;
    as::Context::current()->done();
}
/** Whether the paper-thin Mario has no room to turn back. */
static bool IsSlitNarrowArea() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario->isPeraType(wld::chr::PERA_SLIT) && !mario->isState(STATE_SLIT_MODE_START) &&
        !mario->isState(STATE_SLIT_MODE_END)) {
        return mario->isSlitNarrowArea();
    }
    return false;
}
/** Whether the partner is still coming out. */
static bool IsBusyPartyHello() {
    Player* mario = GetMario();
    as::Context::current()->done();
    as::Context* context = mario->m_PartyEvent.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}
/** Stops the partner's coming out. */
static void CancelPartyHello() {
    Player* mario = GetMario();
    as::Context* context = mario->m_PartyEvent.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(mario->m_PartyEvent, true);
        mario->m_PartyEvent.reset();
    }
    as::Context::current()->done();
}
/** The player's model faces left of the camera's view (the roll mode then ends towards the left). */
static bool CheckLeftForEndRollMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    f32 camAngle = mario->m_ModelLoads.m_Model->getCamAngle();
    f32 dir = mario->m_ModelDir;
    f32 camera = std::fmod(camAngle + 180.0f, 360.0f);
    camera = std::fmod(camera + 360.0f, 360.0f) + 0.0f;
    dir = std::fmod(dir, 360.0f);
    dir = std::fmod(dir + 360.0f, 360.0f) + 0.0f;
    if (std::fabs(dir - camera) >= 180.0f) {
        if (dir < camera) {
            dir += 360.0f;
        } else {
            dir -= 360.0f;
        }
    }
    return dir - camera > 0.0f;
}

/** Turns Mario into a paper boat where he stands. */
static void ToShipMode() {
    Player* mario = GetMario();
    math::Vec3 pos = mario->m_Position;
    ToShipMode(pos, mario->m_Dir);
}

/** Whether Mario is a paper boat, or turning into or out of one. */
static bool IsShipModeAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->m_Pera->m_Type == wld::chr::PERA_SHIP) {
        return true;
    }
    State* current = mario->m_StateManager->m_Current;
    return current != nullptr && (current->m_Id & ~1) == STATE_SHIP_MODE_START;
}

/** Turns Mario back to normal at once. */
static void ToNormalModeImmediate() {
    ToNormalModeImmediateEx(false);
}

/** Whether Mario rides Yoshi. */
static bool IsYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isYoshiRide();
}

/** Whether Mario carries a barrel. */
static bool IsBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isBarrelLift();
}

/** Whether Mario is changing his form. */
static bool IsStyleChanging() {
    State* current = GetMario()->m_StateManager->m_Current;
    bool changing = false;
    if (current != nullptr) {
        switch (current->m_Id) {
            case STATE_STYLE_CHANGE:
            case STATE_SHIP_MODE_START:
            case STATE_SHIP_MODE_START + 1:
            case STATE_SHIP_MODE_START + 2:
            case STATE_SHIP_MODE_START + 3:
            case STATE_SHIP_MODE_START + 4:
            case STATE_SHIP_MODE_START + 5:
                changing = true;
                break;
        }
    }
    as::Context::current()->done();
    return changing;
}

/** Whether Mario is charging the hammer spin or the spring jump. */
static bool IsStyleCharging() {
    State* current = GetMario()->m_StateManager->m_Current;
    bool charging = false;
    if (current != nullptr) {
        charging = current->m_Id == STATE_KAITEN_HAMMER_START || current->m_Id == STATE_JABARA_JUMP;
    }
    as::Context::current()->done();
    return charging;
}

/** Waits until the change of partner is over. */
static void WaitPartyChange() {
    u32 event = GetMario()->m_Flags->event;
    as::Context* context = as::Context::current();
    if ((event & EVENT_PARTY_CHANGE) != 0) {
        context->wait();
    } else {
        context->done();
    }
}

/** Whether Mario grabs something as a spring, also while he changes into it or is held still. */
static bool IsJabaraGrab() {
    Player* mario = GetMario();
    as::Context::current()->done();
    PlayerStateManager* manager = mario->getStateManager();
    State* current = manager->m_Current;
    if (current == nullptr) {
        return false;
    }
    if (current->m_Id == STATE_STOP) {
        State* previous = manager->m_Prev;
        return previous != nullptr && previous->m_Id == STATE_JABARA_GRAB;
    }
    if (current->m_Id == STATE_JABARA_GRAB) {
        return true;
    }
    if (current->m_Id == STATE_STYLE_CHANGE) {
        return static_cast<StyleChangeState*>(current)->m_NextId == STATE_JABARA_GRAB;
    }
    return false;
}

/** The same without the change into the spring. */
static bool IsJabaraGrabMove() {
    Player* mario = GetMario();
    as::Context::current()->done();
    PlayerStateManager* manager = mario->getStateManager();
    State* current = manager->m_Current;
    if (current == nullptr) {
        return false;
    }
    if (current->m_Id == STATE_STOP) {
        State* previous = manager->m_Prev;
        return previous != nullptr && previous->m_Id == STATE_JABARA_GRAB;
    }
    return current->m_Id == STATE_JABARA_GRAB;
}

/** Sets whether the A button cannot access things while the partner uses its ability. */
static void SetDisableAAccessFromPartyAbility(bool disable) {
    g_Manager->m_Param->m_DisableAAccessFromPartyAbility = disable;
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_BeginPartyAbilityStop("player", asFUNCTION(BeginPartyAbilityStop), "void BeginPartyAbilityStop(void)");
static as::RegisterGlobalFunction s_EndPartyAbilityStop("player", asFUNCTION(EndPartyAbilityStop), "void EndPartyAbilityStop(void)");
static as::RegisterGlobalFunction s_ToPlaneMode("player", asFUNCTION(ToPlaneMode), "void ToPlaneMode(float dir)");
static as::RegisterGlobalFunction s_WaitStartPlaneMode("player", asFUNCTION(WaitStartPlaneMode), "void WaitStartPlaneMode()");
static as::RegisterGlobalFunction s_ToShipMode("player", asFUNCTIONPR(ToShipMode, (const math::Vec3&, f32), void), "void ToShipMode(const math::Vec3& toPos, float dir)");
static as::RegisterGlobalFunction s_ToShipMode2("player", asFUNCTIONPR(ToShipMode, (), void), "void ToShipMode()");
static as::RegisterGlobalFunction s_EndShipMode("player", asFUNCTION(EndShipMode), "void EndShipMode(const math::Vec3& toPos, float dir)");
static as::RegisterGlobalFunction s_IsShipMode("player", asFUNCTION(IsShipMode), "bool IsShipMode()");
static as::RegisterGlobalFunction s_IsShipModeAll("player", asFUNCTION(IsShipModeAll), "bool IsShipModeAll()");
static as::RegisterGlobalFunction s_IsJabaraGrab("player", asFUNCTION(IsJabaraGrab), "bool IsJabaraGrab()");
static as::RegisterGlobalFunction s_IsJabaraGrabMove("player", asFUNCTION(IsJabaraGrabMove), "bool IsJabaraGrabMove()");
static as::RegisterGlobalFunction s_IsKaitenHammerCharge("player", asFUNCTION(IsKaitenHammerCharge), "bool IsKaitenHammerCharge()");
static as::RegisterGlobalFunction s_IsNormalMode("player", asFUNCTION(IsNormalMode), "bool IsNormalMode()");
static as::RegisterGlobalFunction s_ToRollModeImmediate("player", asFUNCTION(ToRollModeImmediate), "void ToRollModeImmediate()");
static as::RegisterGlobalFunction s_RollModeMoveReset("player", asFUNCTION(RollModeMoveReset), "void RollModeMoveReset()");
static as::RegisterGlobalFunction s_IsRollNarrowArea("player", asFUNCTION(IsRollNarrowArea), "bool IsRollNarrowArea(void)");
static as::RegisterGlobalFunction s_ToNormalMode("player", asFUNCTION(ToNormalMode), "void ToNormalMode(void)");
static as::RegisterGlobalFunction s_WaitToNormalMode("player", asFUNCTION(WaitToNormalMode), "void WaitToNormalMode(void)");
static as::RegisterGlobalFunction s_ToNormalModeImmediateEx("player", asFUNCTION(ToNormalModeImmediateEx), "void ToNormalModeImmediateEx(bool no_party_hello)");
static as::RegisterGlobalFunction s_ToNormalModeImmediate("player", asFUNCTION(ToNormalModeImmediate), "void ToNormalModeImmediate(void)");
static as::RegisterGlobalFunction s_BeginYoshiRide("player", asFUNCTION(BeginYoshiRide), "void BeginYoshiRide()");
static as::RegisterGlobalFunction s_EndYoshiRide("player", asFUNCTION(EndYoshiRide), "void EndYoshiRide()");
static as::RegisterGlobalFunction s_IsYoshiRide("player", asFUNCTION(IsYoshiRide), "bool IsYoshiRide()");
static as::RegisterGlobalFunction s_BeginBarrelLift("player", asFUNCTION(BeginBarrelLift), "void BeginBarrelLift()");
static as::RegisterGlobalFunction s_EndBarrelLift("player", asFUNCTION(EndBarrelLift), "void EndBarrelLift()");
static as::RegisterGlobalFunction s_IsBarrelLift("player", asFUNCTION(IsBarrelLift), "bool IsBarrelLift()");
static as::RegisterGlobalFunction s_BeginVivianHide("player", asFUNCTION(BeginVivianHide), "void BeginVivianHide()");
static as::RegisterGlobalFunction s_EndVivianHide("player", asFUNCTION(EndVivianHide), "void EndVivianHide()");
static as::RegisterGlobalFunction s_IsVivianShadow("player", asFUNCTION(IsVivianShadow), "bool IsVivianShadow()");
static as::RegisterGlobalFunction s_IsVivianShadowAll("player", asFUNCTION(IsVivianShadowAll), "bool IsVivianShadowAll()");
static as::RegisterGlobalFunction s_IsKeepPartyAbilityButton("player", asFUNCTION(IsKeepPartyAbilityButton), "bool IsKeepPartyAbilityButton(void)");
static as::RegisterGlobalFunction s_SetDisableAAccessFromPartyAbility("player", asFUNCTION(SetDisableAAccessFromPartyAbility), "void SetDisableAAccessFromPartyAbility(bool disable)");
static as::RegisterGlobalFunction s_SetFixedSlitMode("player", asFUNCTION(SetFixedSlitMode), "void SetFixedSlitMode(bool fixed)");
static as::RegisterGlobalFunction s_IsSlitNarrowArea("player", asFUNCTION(IsSlitNarrowArea), "bool IsSlitNarrowArea(void)");
static as::RegisterGlobalFunction s_IsStyleChanging("player", asFUNCTION(IsStyleChanging), "bool IsStyleChanging(void)");
static as::RegisterGlobalFunction s_IsStyleCharging("player", asFUNCTION(IsStyleCharging), "bool IsStyleCharging(void)");
static as::RegisterGlobalFunction s_IsBusyPartyHello("player", asFUNCTION(IsBusyPartyHello), "bool IsBusyPartyHello()");
static as::RegisterGlobalFunction s_CancelPartyHello("player", asFUNCTION(CancelPartyHello), "void CancelPartyHello()");
static as::RegisterGlobalFunction s_CheckLeftForEndRollMode("player", asFUNCTION(CheckLeftForEndRollMode), "bool CheckLeftForEndRollMode()");
static as::RegisterGlobalFunction s_WaitPartyChange("player", asFUNCTION(WaitPartyChange), "void WaitPartyChange()");
