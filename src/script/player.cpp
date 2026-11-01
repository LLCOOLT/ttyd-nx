// The script namespace `player`: Mario on the field (what he may do, his hammer, damage, game
// over and the side being played).

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "wld/fld/player/manager.h"

using wld::fld::player::GetMario;
using wld::fld::player::Player;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE bool IsStopRequest() {
    return GetMario()->m_StopWait->request;
}

NATIVE void CancelStopWaitLanding() {
    GetMario()->m_StopWait->flags &= ~wld::fld::player::STOP_WAIT_LANDING;
    as::Context::current()->done();
}

NATIVE void SetNextNoWaitAccess() {
    GetMario()->m_StopWait->nextNoWaitAccess = true;
}

NATIVE void ResetSystemCtrl() {
    GetMario()->m_SystemCtrl->type = wld::fld::player::SYSTEM_CTRL_NONE;
    as::Context::current()->done();
}

NATIVE f32 GetSleepMsec() {
    as::Context::current()->done();
    return wld::fld::player::g_Manager->m_SleepMsec;
}

NATIVE void DisableGameOver() {
    GetMario()->m_DisableGameOver = true;
    as::Context::current()->done();
}

NATIVE void EnableGameOver() {
    GetMario()->m_DisableGameOver = false;
    as::Context::current()->done();
}

NATIVE void ResetGameOver() {
    Player* mario = GetMario();
    mario->m_GameOver = false;
    mario->m_StatusFlags &= ~wld::chr::STATUS_NO_CTRL;
    as::Context::current()->done();
}

NATIVE void GameOver() {
    GetMario()->m_GameOver = true;
    as::Context::current()->done();
}

NATIVE void EnableKeepStar() {
    GetMario()->m_StopWait->keepStar = true;
    as::Context::current()->done();
}

NATIVE bool IsGround() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return (mario->m_StatusFlags & wld::chr::STATUS_GROUND) != 0;
}

NATIVE void EnableHammerSE() {
    GetMario()->m_HammerSE = true;
    as::Context::current()->done();
}

NATIVE void DisableHammerSE() {
    GetMario()->m_HammerSE = false;
    as::Context::current()->done();
}

NATIVE void EnableHammerEffect() {
    GetMario()->m_HammerEffect = true;
    as::Context::current()->done();
}

NATIVE void DisableHammerEffect() {
    GetMario()->m_HammerEffect = false;
    as::Context::current()->done();
}

NATIVE void SetHammerEffectScale(f32 scale) {
    GetMario()->m_HammerEffectScale = scale;
    as::Context::current()->done();
}

NATIVE void ResetHammerEffectScale() {
    GetMario()->m_HammerEffectScale = 1.0f;
    as::Context::current()->done();
}

NATIVE void DisableMoveStickX(bool disable) {
    GetMario()->setDisableMoveStickX(disable);
    as::Context::current()->done();
}

NATIVE void DisableMoveStickY(bool disable) {
    GetMario()->setDisableMoveStickY(disable);
    as::Context::current()->done();
}

NATIVE bool IsDisableMoveStickX() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isDisableMoveStickX();
}

NATIVE bool IsDisableMoveStickY() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isDisableMoveStickY();
}

NATIVE void LockHammerDir(f32 dir) {
    Player* mario = GetMario();
    mario->m_LockHammerDir = true;
    mario->m_HammerDir = dir;
    as::Context::current()->done();
}

NATIVE void UnlockHammerDir() {
    GetMario()->m_LockHammerDir = false;
    as::Context::current()->done();
}

NATIVE void LockConfettiDir(f32 dir) {
    Player* mario = GetMario();
    mario->m_LockConfettiDir = true;
    mario->m_ConfettiDir = dir;
    as::Context::current()->done();
}

NATIVE void UnlockConfettiDir() {
    GetMario()->m_LockConfettiDir = false;
    as::Context::current()->done();
}

NATIVE void DisableJump(bool disable) {
    GetMario()->setDisableJump(disable);
    as::Context::current()->done();
}

NATIVE void DisableAccess(bool disable) {
    GetMario()->setDisableAccess(disable);
    as::Context::current()->done();
}

NATIVE void DisableWalk(bool disable) {
    GetMario()->setDisableWalk(disable);
    as::Context::current()->done();
}

NATIVE void DisableHammer(bool disable) {
    GetMario()->setDisableHammer(disable);
    as::Context::current()->done();
}

NATIVE void DisableMenu(bool disable, bool with_shortcut, bool release_timer_equip) {
    GetMario()->setDisableMenu(disable, with_shortcut);
    as::Context::current()->done();
}

NATIVE void DisableMenuForParty(bool disable) {
    GetMario()->setDisableMenuForParty(disable);
    as::Context::current()->done();
}

NATIVE void ForceEnableHelp(bool enabled) {
    GetMario()->setForceEnableHelp(enabled);
    as::Context::current()->done();
}

NATIVE void EnableMenuStopSE(bool enabled) {
    GetMario()->setMenuStopSE(enabled);
    as::Context::current()->done();
}

NATIVE void EnableShortcutStopSE(bool enabled) {
    GetMario()->setShortcutStopSE(enabled);
    as::Context::current()->done();
}

NATIVE void DisableCallParty(bool disable) {
    GetMario()->setDisableCallParty(disable);
    as::Context::current()->done();
}

NATIVE void DisableSysAnime(bool disable) {
    GetMario()->setDisableSysAnime(disable);
    as::Context::current()->done();
}

NATIVE void DisableFollowItem() {
    GetMario()->m_DisableFollowItem = true;
    as::Context::current()->done();
}

NATIVE void EnableFollowItem() {
    GetMario()->m_DisableFollowItem = false;
    as::Context::current()->done();
}

NATIVE void StarRequest() {
    GetMario()->m_StarRequest = true;
    as::Context::current()->done();
}

NATIVE bool IsStar() {
    as::Context::current()->done();
    return GetMario()->isStar();
}

NATIVE bool IsBlink() {
    as::Context::current()->done();
    return GetMario()->m_Blink;
}

NATIVE s32 GetDamageType() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_DamageType;
}

NATIVE void DamageOnlyHP(s32 damage, bool hpLimit1) {
    GetMario()->damageOnlyHP(damage, hpLimit1);
    as::Context::current()->done();
}

NATIVE bool IsSystemCtrlTypeDamage() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SystemCtrl->type == wld::fld::player::SYSTEM_CTRL_DAMAGE;
}

NATIVE bool EventFlgCheck(u32 flg) {
    as::Context::current()->done();
    return (GetMario()->m_Flags->event & flg) != 0;
}

NATIVE void EventOn(u32 flg) {
    GetMario()->m_Flags->event |= flg;
    as::Context::current()->done();
}

NATIVE void EventOff(u32 flg) {
    GetMario()->m_Flags->event &= ~flg;
    as::Context::current()->done();
}

NATIVE f32 GetWalkSpeed() {
    f32 speed = GetMario()->getWalkSpeed();
    as::Context::current()->done();
    return speed * 0.5f;
}

NATIVE f32 GetRunSpeed() {
    f32 speed = GetMario()->getRunSpeed();
    as::Context::current()->done();
    return speed * 0.5f;
}

NATIVE void SetMovePowerY(f32 y) {
    GetMario()->m_MovePowerY = y;
    as::Context::current()->done();
}

NATIVE void SetStickMoveScale(f32 scale) {
    GetMario()->m_StickMoveScale = scale;
    as::Context::current()->done();
}

NATIVE void SetDisableMoveX(bool negative, bool positive) {
    GetMario()->setDisableMoveX(negative, positive);
    as::Context::current()->done();
}

NATIVE void NoStickUp_ForCameraFlip() {
    GetMario()->m_NoStickUpAngle = 20.0f;
    as::Context::current()->done();
}

NATIVE void SetCheckToHitMapSide(bool enable) {
    GetMario()->setCheckToHitMapSide(enable);
    as::Context::current()->done();
}

NATIVE void SetCheckToHitMapLower(bool enable) {
    GetMario()->setCheckToHitMapLower(enable);
    as::Context::current()->done();
}

NATIVE bool IsStay() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_STAY;
}

NATIVE bool IsKaitenHammerStart() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_KAITEN_HAMMER_START;
}

NATIVE bool IsKaitenHammerSwing() {
    Player* mario = GetMario();
    if (mario == nullptr) {
        return false;
    }
    s32 state = mario->m_StateManager->m_Current->m_Id;
    as::Context::current()->done();
    return state == wld::fld::player::STATE_KAITEN_HAMMER_SWING;
}

NATIVE void OutsideFlgNoEncountOff() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside &= ~wld::fld::player::OUTSIDE_NO_ENCOUNT;
    }
    as::Context::current()->done();
}

NATIVE void OutsideFlgNoEncountOn() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside |= wld::fld::player::OUTSIDE_NO_ENCOUNT;
    }
    as::Context::current()->done();
}

NATIVE void OutsideFlgNoTouchItemOff() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside &= ~wld::fld::player::OUTSIDE_NO_TOUCH_ITEM;
    }
    as::Context::current()->done();
}

NATIVE void OutsideFlgNoTouchItemOn() {
    if (Player* mario = GetMario()) {
        mario->m_Flags->outside |= wld::fld::player::OUTSIDE_NO_TOUCH_ITEM;
    }
    as::Context::current()->done();
}

NATIVE void UsePushAnime(bool pushanime) {
    GetMario()->setUsePushAnime(pushanime);
    as::Context::current()->done();
}

NATIVE void SetDisablePinchAnim(bool disable) {
    GetMario()->m_DisablePinchAnim = disable;
}

NATIVE void EnableHipAttack() {
    GetMario()->m_StatusFlags &= ~wld::chr::STATUS_NO_HIP_ATTACK;
    as::Context::current()->done();
}

NATIVE void DisableHipAttack() {
    GetMario()->m_StatusFlags |= wld::chr::STATUS_NO_HIP_ATTACK;
    as::Context::current()->done();
}

NATIVE bool IsPartyNoFollowArea() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyNoFollowArea;
}

NATIVE bool IsPartyForceRecoverArea() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyForceRecoverArea;
}

NATIVE math::Vec3 GetPartyNoFollowWarpPos() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyNoFollowWarpPos;
}

NATIVE math::Vec3 GetPartyForceRecoverWarpPos() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_PartyForceRecoverWarpPos;
}

NATIVE void PlayStampSE() {
    GetMario()->playStampSE();
    as::Context::current()->done();
}
