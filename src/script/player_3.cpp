// The script namespace `player`: changing Mario's paper mode, rides and partner abilities.

#include <string_view>

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/state.h"

using namespace wld::fld::player;

#define HIDDEN __attribute__((visibility("hidden")))

static void ToPlaneMode(f32 dir) {
    GetMario()->toPlaneMode(dir);
    as::Context::current()->done();
}

static bool IsShipMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_SHIP;
}

static void ToRollModeImmediate() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->toRollModeImmediate();
}

static void BeginYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags |= wld::chr::STYLE_YOSHI_RIDE;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

static void EndYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags &= ~wld::chr::STYLE_YOSHI_RIDE;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

static void BeginBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags |= wld::chr::STYLE_BARREL_LIFT;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

static void EndBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags &= ~wld::chr::STYLE_BARREL_LIFT;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

static void BeginVivianHide() {
    GetMario()->beginVivianHide();
    as::Context::current()->done();
}

static void EndVivianHide() {
    GetMario()->endVivianHide();
    as::Context::current()->done();
}

static bool IsKeepPartyAbilityButton() {
    as::Context::current()->done();
    return (GetMario()->m_PartyAbilityButtons & PARTY_ABILITY_BUTTON_KEEP) != 0;
}

// FAKE: natives not decompiled yet, declared for their registration records.
static void BeginPartyAbilityStop() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StateManager->change(STATE_PARTY_ABILITY);
}
static void EndPartyAbilityStop() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->isState(STATE_STOP)) {
        mario->m_StopWait->partyAbilityStop = false;
    }
    if (mario->m_StateManager->m_Current->m_Id == STATE_PARTY_ABILITY) {
        if (mario->m_StatusFlags & wld::chr::STATUS_GROUND) {
            mario->m_StateManager->change(STATE_STAY);
        } else {
            mario->m_StateManager->change(STATE_FALL);
        }
    }
}
HIDDEN void WaitStartPlaneMode();
HIDDEN void ToShipMode(const math::Vec3&, f32);
HIDDEN void EndShipMode(const math::Vec3&, f32);
static bool IsKaitenHammerCharge() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (!mario->isState(STATE_KAITEN_HAMMER_START)) {
        return false;
    }
    return static_cast<state::HammerKaiten*>(mario->m_StateManager->m_States[STATE_KAITEN_HAMMER_START].get())
               ->m_Step > 0;
}
HIDDEN bool IsNormalMode();
static void RollModeMoveReset() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StateManager->m_Roll.reset(mario);
}
static bool IsRollNarrowArea() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario->isPeraType(wld::chr::PERA_ROLL) || mario->isState(STATE_ROLL_MODE_START) ||
        mario->isState(STATE_ROLL_MODE_END)) {
        return !mario->m_StateManager->canEndRollMode();
    }
    return false;
}
HIDDEN void ToNormalMode();
HIDDEN void WaitToNormalMode();
HIDDEN void ToNormalModeImmediateEx(bool);
HIDDEN bool IsVivianShadow();
HIDDEN bool IsVivianShadowAll();
static void SetFixedSlitMode(bool fixed) {
    g_MoveWork.fixedSlitMode = fixed;
    as::Context::current()->done();
}
static bool IsSlitNarrowArea() {
    as::Context::current()->done();
    Player* mario = GetMario();
    if (mario->isPeraType(wld::chr::PERA_SLIT) && !mario->isState(STATE_SLIT_MODE_START) &&
        !mario->isState(STATE_SLIT_MODE_END)) {
        return mario->isSlitNarrowArea();
    }
    return false;
}
static bool IsBusyPartyHello() {
    Player* mario = GetMario();
    as::Context::current()->done();
    as::Context* context = mario->m_PartyEvent.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}
static void CancelPartyHello() {
    Player* mario = GetMario();
    as::Context* context = mario->m_PartyEvent.get();
    if (context != nullptr && context->m_State == as::Context::STATE_RUNNING) {
        as::g_Manager->stopContext(mario->m_PartyEvent, true);
        mario->m_PartyEvent.reset();
    }
    as::Context::current()->done();
}
HIDDEN bool CheckLeftForEndRollMode();

static void ToShipMode() {
    Player* mario = GetMario();
    math::Vec3 pos = mario->m_Position;
    ToShipMode(pos, mario->m_Dir);
}

static bool IsShipModeAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->m_Pera->m_Type == wld::chr::PERA_SHIP) {
        return true;
    }
    State* state = mario->m_StateManager->m_Current;
    return state != nullptr && (state->m_Id & ~1) == STATE_SHIP_MODE_START;
}

static void ToNormalModeImmediate() {
    ToNormalModeImmediateEx(false);
}

static bool IsYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isYoshiRide();
}

static bool IsBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isBarrelLift();
}

static bool IsStyleChanging() {
    State* state = GetMario()->m_StateManager->m_Current;
    bool changing = false;
    if (state != nullptr) {
        switch (state->m_Id) {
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

static bool IsStyleCharging() {
    State* state = GetMario()->m_StateManager->m_Current;
    bool charging = false;
    if (state != nullptr) {
        charging = state->m_Id == STATE_KAITEN_HAMMER_START || state->m_Id == STATE_JABARA_JUMP;
    }
    as::Context::current()->done();
    return charging;
}

static void WaitPartyChange() {
    u32 event = GetMario()->m_Flags->event;
    as::Context* context = as::Context::current();
    if ((event & EVENT_PARTY_CHANGE) != 0) {
        context->wait();
    } else {
        context->done();
    }
}

static bool IsJabaraGrab() {
    Player* mario = GetMario();
    as::Context::current()->done();
    PlayerStateManager* manager = mario->m_StateManager;
    State* state = manager->m_Current;
    if (state == nullptr) {
        return false;
    }
    if (state->m_Id == STATE_JABARA_GRAB) {
        return true;
    }
    if (state->m_Id == STATE_STYLE_CHANGE) {
        return static_cast<StyleChangeState*>(state)->m_NextId == STATE_JABARA_GRAB;
    }
    if (state->m_Id == STATE_STOP) {
        State* previous = manager->m_Prev;
        return previous != nullptr && previous->m_Id == STATE_JABARA_GRAB;
    }
    return false;
}

static bool IsJabaraGrabMove() {
    Player* mario = GetMario();
    as::Context::current()->done();
    PlayerStateManager* manager = mario->m_StateManager;
    State* state = manager->m_Current;
    if (state == nullptr) {
        return false;
    }
    if (state->m_Id == STATE_STOP) {
        State* previous = manager->m_Prev;
        return previous != nullptr && previous->m_Id == STATE_JABARA_GRAB;
    }
    return state->m_Id == STATE_JABARA_GRAB;
}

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
