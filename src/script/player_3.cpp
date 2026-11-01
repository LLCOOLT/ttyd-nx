// The script namespace `player`: changing Mario's paper mode, rides and partner abilities.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "math/vector.h"
#include "wld/fld/player/manager.h"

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
HIDDEN void BeginPartyAbilityStop();
HIDDEN void EndPartyAbilityStop();
HIDDEN void WaitStartPlaneMode();
HIDDEN void ToShipMode(const math::Vec3&, f32);
HIDDEN void ToShipMode();
HIDDEN void EndShipMode(const math::Vec3&, f32);
HIDDEN bool IsShipModeAll();
HIDDEN bool IsJabaraGrab();
HIDDEN bool IsJabaraGrabMove();
HIDDEN bool IsKaitenHammerCharge();
HIDDEN bool IsNormalMode();
HIDDEN void RollModeMoveReset();
HIDDEN bool IsRollNarrowArea();
HIDDEN void ToNormalMode();
HIDDEN void WaitToNormalMode();
HIDDEN void ToNormalModeImmediateEx(bool);
HIDDEN void ToNormalModeImmediate();
HIDDEN bool IsYoshiRide();
HIDDEN bool IsBarrelLift();
HIDDEN bool IsVivianShadow();
HIDDEN bool IsVivianShadowAll();
HIDDEN void SetDisableAAccessFromPartyAbility(bool);
HIDDEN void SetFixedSlitMode(bool);
HIDDEN bool IsSlitNarrowArea();
HIDDEN bool IsStyleChanging();
HIDDEN bool IsStyleCharging();
HIDDEN bool IsBusyPartyHello();
HIDDEN void CancelPartyHello();
HIDDEN bool CheckLeftForEndRollMode();
HIDDEN void WaitPartyChange();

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
