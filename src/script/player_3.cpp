// The script namespace `player`: changing Mario's paper mode, rides and partner abilities.

#include "as/context.h"
#include "as/register.h"
#include "wld/fld/player/manager.h"

using namespace wld::fld::player;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE void ToPlaneMode(f32 dir) {
    GetMario()->toPlaneMode(dir);
    as::Context::current()->done();
}

NATIVE bool IsShipMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_SHIP;
}

NATIVE void ToRollModeImmediate() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->toRollModeImmediate();
}

NATIVE void BeginYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags |= wld::chr::STYLE_YOSHI_RIDE;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

NATIVE void EndYoshiRide() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags &= ~wld::chr::STYLE_YOSHI_RIDE;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

NATIVE void BeginBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags |= wld::chr::STYLE_BARREL_LIFT;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

NATIVE void EndBarrelLift() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StyleFlags &= ~wld::chr::STYLE_BARREL_LIFT;
    if (mario->m_Pera != nullptr) {
        mario->m_Pera->update();
    }
}

NATIVE void BeginVivianHide() {
    GetMario()->beginVivianHide();
    as::Context::current()->done();
}

NATIVE void EndVivianHide() {
    GetMario()->endVivianHide();
    as::Context::current()->done();
}

NATIVE bool IsKeepPartyAbilityButton() {
    as::Context::current()->done();
    return (GetMario()->m_PartyAbilityButtons & PARTY_ABILITY_BUTTON_KEEP) != 0;
}
