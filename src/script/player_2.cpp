// The script namespace `player`: Mario's paper modes (plane, slit, roll, ship), their lecture and
// minigame restrictions, and the ability results.

#include "as/context.h"
#include "as/register.h"
#include "wld/fld/player/manager.h"

using namespace wld::fld::player;

// FAKE: kept alive until the registration records are decompiled.
#define NATIVE __attribute__((used)) static

NATIVE bool IsPlaneMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    State* state = mario->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_PLANE_MODE;
}

NATIVE bool IsPlaneModeAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isPlaneModeAll();
}

NATIVE bool IsSlitMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_SLIT;
}

NATIVE bool IsRollMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_ROLL;
}

NATIVE bool IsRollModeStart() {
    Player* mario = GetMario();
    as::Context::current()->done();
    State* state = mario->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_ROLL_MODE_START;
}

NATIVE bool IsRollModeEnd() {
    Player* mario = GetMario();
    as::Context::current()->done();
    State* state = mario->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_ROLL_MODE_END;
}

NATIVE bool IsJabaraJumpAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isJabaraJumpAll();
}

NATIVE void SetLectureModeForPlaneMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PLANE_MODE;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForPlaneMode2() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PLANE_MODE_2;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForPlaneMode3() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PLANE_MODE_3;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForSlitMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_SLIT_MODE;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForHipAttack() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_HIP_ATTACK;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForKaitenHammer() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_KAITEN_HAMMER;
    mario->m_DisableMoveStickX = true;
    mario->m_DisableMoveStickY = true;
    mario->m_LectureMode = true;
}

NATIVE s32 GetRollModeChargeLevel() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_StateManager->m_RollCharge / 360.0f;
}

NATIVE s32 GetRollModeChargeRawLevel() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_StateManager->m_RollCharge;
}

NATIVE void SetLectureModeForRollMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_ROLL_MODE;
    mario->m_DisableMoveStickX = true;
    mario->m_DisableMoveStickY = true;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForRollMode2() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_ROLL_MODE_2;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForJabaraJump() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_JABARA_JUMP;
    mario->m_DisableMoveStickX = true;
    mario->m_DisableMoveStickY = true;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForShipMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_SHIP_MODE;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForShipMode2() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_SHIP_MODE_2;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForPartyAbility() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PARTY_ABILITY;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForPartyAbilityKeep() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PARTY_ABILITY_KEEP;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForPartyAbilityKeepAndMove() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PARTY_ABILITY_KEEP_AND_MOVE;
    mario->m_DisableMoveStickX = true;
    mario->m_DisableMoveStickY = true;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForYoshi() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_YOSHI;
    mario->m_LectureMode = true;
}

NATIVE void SetLectureModeForStop(bool set) {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = set ? LECTURE_STOP : 0;
    mario->m_LectureMode = true;
}

NATIVE void ClearSucceededFlag() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_SucceededHipAttack = false;
    mario->m_SucceededHipAttackNow = false;
    mario->m_FailedHipAttack = false;
    mario->m_SucceededKaitenHammer = false;
    mario->m_SucceededJabaraJump = false;
    mario->m_SucceededPartyAbility = false;
}

NATIVE bool IsSucceededHipAttack() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededHipAttack;
}

NATIVE bool IsSucceededHipAttackNow() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededHipAttackNow;
}

NATIVE bool IsFailedHipAttack() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_FailedHipAttack;
}

NATIVE bool IsSucceededKaitenHammer() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededKaitenHammer;
}

NATIVE bool IsSucceededJabaraJump() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededJabaraJump;
}

NATIVE bool IsSucceededPartyAbility() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededPartyAbility;
}

NATIVE void UnsetLectureMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = 0;
    mario->m_DisableMoveStickX = false;
    mario->m_DisableMoveStickY = false;
    mario->m_LectureMode = false;
}

NATIVE void SetMinigameModeForPlaneMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= MINIGAME_PLANE_MODE;
    mario->m_MinigameMode = true;
}

NATIVE void SetMinigameModeForSlitMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= MINIGAME_SLIT_MODE;
    mario->m_MinigameSlitMode = true;
    mario->m_MinigameMode = true;
}

NATIVE void SetMinigameModeForRollMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= MINIGAME_ROLL_MODE;
    mario->m_MinigameMode = true;
    mario->m_MinigameRollMode = true;
}

NATIVE void SetMinigameModeForShipMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= MINIGAME_SHIP_MODE;
    mario->m_MinigameMode = true;
}

NATIVE void UnsetMinigameMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask = 0;
    mario->m_MinigameMode = false;
    mario->m_MinigameRollMode = false;
    mario->m_MinigameSlitMode = false;
}

NATIVE void EraseEffectForPlaceShip() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_EraseEffectForPlaceShip = true;
}

NATIVE void SetIraiModeForHammerOnly() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= IRAI_HAMMER_ONLY;
}

NATIVE void UnsetIraiMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask = 0;
}

NATIVE void SetLockerModeForOpenOnly() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= LOCKER_OPEN_ONLY;
}

NATIVE void UnetLockerMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask = 0;
}
