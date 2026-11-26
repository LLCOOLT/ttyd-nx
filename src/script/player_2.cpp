// The script namespace `player`: Mario's paper modes (plane, slit, roll, ship), their lecture and
// minigame restrictions, and the ability results.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "eft/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/state.h"

using namespace wld::fld::player;

#define HIDDEN __attribute__((visibility("hidden")))

static bool IsPlaneMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    State* state = mario->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_PLANE_MODE;
}

static bool IsPlaneModeAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isPlaneModeAll();
}

static bool IsSlitMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_SLIT;
}

static bool IsRollMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_Pera->m_Type == wld::chr::PERA_ROLL;
}

static bool IsRollModeStart() {
    Player* mario = GetMario();
    as::Context::current()->done();
    State* state = mario->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_ROLL_MODE_START;
}

static bool IsRollModeEnd() {
    Player* mario = GetMario();
    as::Context::current()->done();
    State* state = mario->m_StateManager->m_Current;
    return state != nullptr && state->m_Id == STATE_ROLL_MODE_END;
}

static bool IsJabaraJumpAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isJabaraJumpAll();
}

static void SetLectureModeForPlaneMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PLANE_MODE;
    mario->m_LectureMode = true;
}

static void SetLectureModeForPlaneMode2() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PLANE_MODE_2;
    mario->m_LectureMode = true;
}

static void SetLectureModeForPlaneMode3() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PLANE_MODE_3;
    mario->m_LectureMode = true;
}

static void SetLectureModeForSlitMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_SLIT_MODE;
    mario->m_LectureMode = true;
}

static void SetLectureModeForHipAttack() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_HIP_ATTACK;
    mario->m_LectureMode = true;
}

static void SetLectureModeForKaitenHammer() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_KAITEN_HAMMER;
    mario->m_DisableMoveStickX = true;
    mario->m_DisableMoveStickY = true;
    mario->m_LectureMode = true;
}

static s32 GetRollModeChargeLevel() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_StateManager->m_RollCharge / 360.0f;
}

static s32 GetRollModeChargeRawLevel() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_StateManager->m_RollCharge;
}

static void SetLectureModeForRollMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_ROLL_MODE;
    mario->m_DisableMoveStickX = true;
    mario->m_DisableMoveStickY = true;
    mario->m_LectureMode = true;
}

static void SetLectureModeForRollMode2() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_ROLL_MODE_2;
    mario->m_LectureMode = true;
}

static void SetLectureModeForJabaraJump() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_JABARA_JUMP;
    mario->m_DisableMoveStickX = true;
    mario->m_DisableMoveStickY = true;
    mario->m_LectureMode = true;
}

static void SetLectureModeForShipMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_SHIP_MODE;
    mario->m_LectureMode = true;
}

static void SetLectureModeForShipMode2() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_SHIP_MODE_2;
    mario->m_LectureMode = true;
}

static void SetLectureModeForPartyAbility() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PARTY_ABILITY;
    mario->m_LectureMode = true;
}

static void SetLectureModeForPartyAbilityKeep() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PARTY_ABILITY_KEEP;
    mario->m_LectureMode = true;
}

static void SetLectureModeForPartyAbilityKeepAndMove() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_PARTY_ABILITY_KEEP_AND_MOVE;
    mario->m_DisableMoveStickX = true;
    mario->m_DisableMoveStickY = true;
    mario->m_LectureMode = true;
}

static void SetLectureModeForYoshi() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = LECTURE_YOSHI;
    mario->m_LectureMode = true;
}

static void SetLectureModeForStop(bool set) {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = set ? LECTURE_STOP : 0;
    mario->m_LectureMode = true;
}

static void ClearSucceededFlag() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_SucceededHipAttack = false;
    mario->m_SucceededHipAttackNow = false;
    mario->m_FailedHipAttack = false;
    mario->m_SucceededKaitenHammer = false;
    mario->m_SucceededJabaraJump = false;
    mario->m_SucceededPartyAbility = false;
}

static bool IsSucceededHipAttack() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededHipAttack;
}

static bool IsSucceededHipAttackNow() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededHipAttackNow;
}

static bool IsFailedHipAttack() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_FailedHipAttack;
}

static bool IsSucceededKaitenHammer() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededKaitenHammer;
}

static bool IsSucceededJabaraJump() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededJabaraJump;
}

static bool IsSucceededPartyAbility() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_SucceededPartyAbility;
}

static void UnsetLectureMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_LectureMask = 0;
    mario->m_DisableMoveStickX = false;
    mario->m_DisableMoveStickY = false;
    mario->m_LectureMode = false;
}

static void SetMinigameModeForPlaneMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= MINIGAME_PLANE_MODE;
    mario->m_MinigameMode = true;
}

static void SetMinigameModeForSlitMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= MINIGAME_SLIT_MODE;
    mario->m_MinigameSlitMode = true;
    mario->m_MinigameMode = true;
}

static void SetMinigameModeForRollMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= MINIGAME_ROLL_MODE;
    mario->m_MinigameMode = true;
    mario->m_MinigameRollMode = true;
}

static void SetMinigameModeForShipMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= MINIGAME_SHIP_MODE;
    mario->m_MinigameMode = true;
}

static void UnsetMinigameMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask = 0;
    mario->m_MinigameMode = false;
    mario->m_MinigameRollMode = false;
    mario->m_MinigameSlitMode = false;
}

static void EraseEffectForPlaceShip() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_EraseEffectForPlaceShip = true;
}

static void SetIraiModeForHammerOnly() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= IRAI_HAMMER_ONLY;
}

static void UnsetIraiMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask = 0;
}

static void SetLockerModeForOpenOnly() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask |= LOCKER_OPEN_ONLY;
}

static void UnetLockerMode() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_ModeMask = 0;
}

// FAKE: natives not decompiled yet, declared for their registration records.
static bool IsSlitModeAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isPeraType(wld::chr::PERA_SLIT) || mario->isState(STATE_SLIT_MODE_START) ||
           mario->isState(STATE_SLIT_MODE_END);
}
static bool isSlitModeOnly() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isPeraType(wld::chr::PERA_SLIT) && !mario->isState(STATE_SLIT_MODE_START) &&
           !mario->isState(STATE_SLIT_MODE_END);
}
static bool IsRollModeAll() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->isPeraType(wld::chr::PERA_ROLL) || mario->isState(STATE_ROLL_MODE_START) ||
           mario->isState(STATE_ROLL_MODE_END);
}
HIDDEN f32 GetPlaneModeRotate();
HIDDEN void FixPlaneModeRotate(f32);
static state::PlaneMode* GetPlaneModeState(Player* player) {
    return static_cast<state::PlaneMode*>(player->m_StateManager->m_States[STATE_PLANE_MODE].get());
}
static void UnfixPlaneModeRotate() {
    Player* mario = GetMario();
    as::Context::current()->done();
    state::PlaneMode* plane = GetPlaneModeState(mario);
    plane->m_KeepSpeed = false;
    plane->m_Unused98 = 0;
}
static void SetPlaneModeStop(bool stop) {
    Player* mario = GetMario();
    as::Context::current()->done();
    GetPlaneModeState(mario)->m_KeepPos = stop;
}
HIDDEN void StartPlaneModeLoopSound();
HIDDEN void StopPlaneModeLoopSound();
static void StartShipModeLoopSound() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StopShipModeLoopSound = false;
}
static void StopShipModeLoopSound() {
    Player* mario = GetMario();
    as::Context::current()->done();
    mario->m_StopShipModeLoopSound = true;
}
static s32 GetKaitenHammerChargeLevel() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (!mario->isState(STATE_KAITEN_HAMMER_START)) {
        return 0;
    }
    s32 step = static_cast<state::HammerKaiten*>(
                   mario->m_StateManager->m_States[STATE_KAITEN_HAMMER_START].get())
                   ->m_Step;
    return step == -1 ? 0 : step;
}
static s32 GetJabaraJumpChargeLevel() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (!mario->isState(STATE_JABARA_JUMP)) {
        return 0;
    }
    s32 step = static_cast<state::JabaraJump*>(mario->m_StateManager->m_States[STATE_JABARA_JUMP].get())->m_Step;
    return step == -1 ? 0 : step;
}
static bool IsKaitenHammerChargeState() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (!mario->isState(STATE_KAITEN_HAMMER_START)) {
        return false;
    }
    return static_cast<state::HammerKaiten*>(mario->m_StateManager->m_States[STATE_KAITEN_HAMMER_START].get())
               ->m_Step != -1;
}
static bool IsJabaraJumpChargeState() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (!mario->isState(STATE_JABARA_JUMP)) {
        return false;
    }
    return static_cast<state::JabaraJump*>(mario->m_StateManager->m_States[STATE_JABARA_JUMP].get())->m_Step != -1;
}
static bool IsAccessYShipCancel() {
    wld::fld::player::PlayerParam* param = wld::fld::player::g_Manager->m_Param;
    as::Context::current()->done();
    return (param->m_YAccess != 0) & (param->m_YAccessType == wld::fld::player::ACCESS_Y_SHIP_CANCEL);
}
static void EraseEffectForShipModeGame() {
    Player* mario = GetMario();
    as::Context::current()->done();
    if (mario->m_ShipEffect.isValid()) {
        eft::g_Manager->killEffect(mario->m_ShipEffect.m_Effect);
        mario->m_ShipEffect.m_Effect = nullptr;
        mario->m_ShipEffect.m_Id = 0;
        mario->m_ShipEffectShown = false;
    }
}
HIDDEN void DisablePaperModeBgmControl();
static void EnablePaperModeBgmControl() {
    GetMario()->m_DisablePaperModeBgmControl = false;
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_IsPlaneMode("player", asFUNCTION(IsPlaneMode), "bool IsPlaneMode(void)");
static as::RegisterGlobalFunction s_IsPlaneModeAll("player", asFUNCTION(IsPlaneModeAll), "bool IsPlaneModeAll(void)");
static as::RegisterGlobalFunction s_IsSlitMode("player", asFUNCTION(IsSlitMode), "bool IsSlitMode(void)");
static as::RegisterGlobalFunction s_IsSlitModeAll("player", asFUNCTION(IsSlitModeAll), "bool IsSlitModeAll(void)");
static as::RegisterGlobalFunction s_isSlitModeOnly("player", asFUNCTION(isSlitModeOnly), "bool isSlitModeOnly(void)");
static as::RegisterGlobalFunction s_IsRollMode("player", asFUNCTION(IsRollMode), "bool IsRollMode(void)");
static as::RegisterGlobalFunction s_IsRollModeAll("player", asFUNCTION(IsRollModeAll), "bool IsRollModeAll(void)");
static as::RegisterGlobalFunction s_IsRollModeStart("player", asFUNCTION(IsRollModeStart), "bool IsRollModeStart(void)");
static as::RegisterGlobalFunction s_IsRollModeEnd("player", asFUNCTION(IsRollModeEnd), "bool IsRollModeEnd(void)");
static as::RegisterGlobalFunction s_IsJabaraJumpAll("player", asFUNCTION(IsJabaraJumpAll), "bool IsJabaraJumpAll(void)");
static as::RegisterGlobalFunction s_SetLectureModeForPlaneMode("player", asFUNCTION(SetLectureModeForPlaneMode), "void SetLectureModeForPlaneMode(void)");
static as::RegisterGlobalFunction s_SetLectureModeForPlaneMode2("player", asFUNCTION(SetLectureModeForPlaneMode2), "void SetLectureModeForPlaneMode2(void)");
static as::RegisterGlobalFunction s_SetLectureModeForPlaneMode3("player", asFUNCTION(SetLectureModeForPlaneMode3), "void SetLectureModeForPlaneMode3(void)");
static as::RegisterGlobalFunction s_GetPlaneModeRotate("player", asFUNCTION(GetPlaneModeRotate), "float GetPlaneModeRotate(void)");
static as::RegisterGlobalFunction s_FixPlaneModeRotate("player", asFUNCTION(FixPlaneModeRotate), "void FixPlaneModeRotate(float rotate)");
static as::RegisterGlobalFunction s_UnfixPlaneModeRotate("player", asFUNCTION(UnfixPlaneModeRotate), "void UnfixPlaneModeRotate(void)");
static as::RegisterGlobalFunction s_SetPlaneModeStop("player", asFUNCTION(SetPlaneModeStop), "void SetPlaneModeStop(bool stop)");
static as::RegisterGlobalFunction s_StartPlaneModeLoopSound("player", asFUNCTION(StartPlaneModeLoopSound), "void StartPlaneModeLoopSound(void)");
static as::RegisterGlobalFunction s_StopPlaneModeLoopSound("player", asFUNCTION(StopPlaneModeLoopSound), "void StopPlaneModeLoopSound(void)");
static as::RegisterGlobalFunction s_StartShipModeLoopSound("player", asFUNCTION(StartShipModeLoopSound), "void StartShipModeLoopSound(void)");
static as::RegisterGlobalFunction s_StopShipModeLoopSound("player", asFUNCTION(StopShipModeLoopSound), "void StopShipModeLoopSound(void)");
static as::RegisterGlobalFunction s_SetLectureModeForSlitMode("player", asFUNCTION(SetLectureModeForSlitMode), "void SetLectureModeForSlitMode(void)");
static as::RegisterGlobalFunction s_SetLectureModeForHipAttack("player", asFUNCTION(SetLectureModeForHipAttack), "void SetLectureModeForHipAttack(void)");
static as::RegisterGlobalFunction s_SetLectureModeForKaitenHammer("player", asFUNCTION(SetLectureModeForKaitenHammer), "void SetLectureModeForKaitenHammer(void)");
static as::RegisterGlobalFunction s_GetKaitenHammerChargeLevel("player", asFUNCTION(GetKaitenHammerChargeLevel), "int GetKaitenHammerChargeLevel(void)");
static as::RegisterGlobalFunction s_GetJabaraJumpChargeLevel("player", asFUNCTION(GetJabaraJumpChargeLevel), "int GetJabaraJumpChargeLevel(void)");
static as::RegisterGlobalFunction s_IsKaitenHammerChargeState("player", asFUNCTION(IsKaitenHammerChargeState), "bool IsKaitenHammerChargeState(void)");
static as::RegisterGlobalFunction s_IsJabaraJumpChargeState("player", asFUNCTION(IsJabaraJumpChargeState), "bool IsJabaraJumpChargeState(void)");
static as::RegisterGlobalFunction s_GetRollModeChargeLevel("player", asFUNCTION(GetRollModeChargeLevel), "int GetRollModeChargeLevel(void)");
static as::RegisterGlobalFunction s_GetRollModeChargeRawLevel("player", asFUNCTION(GetRollModeChargeRawLevel), "int GetRollModeChargeRawLevel(void)");
static as::RegisterGlobalFunction s_SetLectureModeForRollMode("player", asFUNCTION(SetLectureModeForRollMode), "void SetLectureModeForRollMode(void)");
static as::RegisterGlobalFunction s_SetLectureModeForRollMode2("player", asFUNCTION(SetLectureModeForRollMode2), "void SetLectureModeForRollMode2(void)");
static as::RegisterGlobalFunction s_SetLectureModeForJabaraJump("player", asFUNCTION(SetLectureModeForJabaraJump), "void SetLectureModeForJabaraJump(void)");
static as::RegisterGlobalFunction s_SetLectureModeForShipMode("player", asFUNCTION(SetLectureModeForShipMode), "void SetLectureModeForShipMode(void)");
static as::RegisterGlobalFunction s_SetLectureModeForShipMode2("player", asFUNCTION(SetLectureModeForShipMode2), "void SetLectureModeForShipMode2(void)");
static as::RegisterGlobalFunction s_SetLectureModeForPartyAbility("player", asFUNCTION(SetLectureModeForPartyAbility), "void SetLectureModeForPartyAbility(void)");
static as::RegisterGlobalFunction s_SetLectureModeForPartyAbilityKeep("player", asFUNCTION(SetLectureModeForPartyAbilityKeep), "void SetLectureModeForPartyAbilityKeep(void)");
static as::RegisterGlobalFunction s_SetLectureModeForPartyAbilityKeepAndMove("player", asFUNCTION(SetLectureModeForPartyAbilityKeepAndMove), "void SetLectureModeForPartyAbilityKeepAndMove(void)");
static as::RegisterGlobalFunction s_SetLectureModeForYoshi("player", asFUNCTION(SetLectureModeForYoshi), "void SetLectureModeForYoshi(void)");
static as::RegisterGlobalFunction s_SetLectureModeForStop("player", asFUNCTION(SetLectureModeForStop), "void SetLectureModeForStop(bool set)");
static as::RegisterGlobalFunction s_ClearSucceededFlag("player", asFUNCTION(ClearSucceededFlag), "void ClearSucceededFlag(void)");
static as::RegisterGlobalFunction s_IsSucceededHipAttack("player", asFUNCTION(IsSucceededHipAttack), "bool IsSucceededHipAttack(void)");
static as::RegisterGlobalFunction s_IsSucceededHipAttackNow("player", asFUNCTION(IsSucceededHipAttackNow), "bool IsSucceededHipAttackNow(void)");
static as::RegisterGlobalFunction s_IsFailedHipAttack("player", asFUNCTION(IsFailedHipAttack), "bool IsFailedHipAttack(void)");
static as::RegisterGlobalFunction s_IsSucceededKaitenHammer("player", asFUNCTION(IsSucceededKaitenHammer), "bool IsSucceededKaitenHammer(void)");
static as::RegisterGlobalFunction s_IsSucceededJabaraJump("player", asFUNCTION(IsSucceededJabaraJump), "bool IsSucceededJabaraJump(void)");
static as::RegisterGlobalFunction s_IsSucceededPartyAbility("player", asFUNCTION(IsSucceededPartyAbility), "bool IsSucceededPartyAbility(void)");
static as::RegisterGlobalFunction s_IsAccessYShipCancel("player", asFUNCTION(IsAccessYShipCancel), "bool IsAccessYShipCancel(void)");
static as::RegisterGlobalFunction s_UnsetLectureMode("player", asFUNCTION(UnsetLectureMode), "void UnsetLectureMode(void)");
static as::RegisterGlobalFunction s_SetMinigameModeForPlaneMode("player", asFUNCTION(SetMinigameModeForPlaneMode), "void SetMinigameModeForPlaneMode(void)");
static as::RegisterGlobalFunction s_SetMinigameModeForSlitMode("player", asFUNCTION(SetMinigameModeForSlitMode), "void SetMinigameModeForSlitMode(void)");
static as::RegisterGlobalFunction s_SetMinigameModeForRollMode("player", asFUNCTION(SetMinigameModeForRollMode), "void SetMinigameModeForRollMode(void)");
static as::RegisterGlobalFunction s_SetMinigameModeForShipMode("player", asFUNCTION(SetMinigameModeForShipMode), "void SetMinigameModeForShipMode(void)");
static as::RegisterGlobalFunction s_UnsetMinigameMode("player", asFUNCTION(UnsetMinigameMode), "void UnsetMinigameMode(void)");
static as::RegisterGlobalFunction s_EraseEffectForPlaceShip("player", asFUNCTION(EraseEffectForPlaceShip), "void EraseEffectForPlaceShip(void)");
static as::RegisterGlobalFunction s_EraseEffectForShipModeGame("player", asFUNCTION(EraseEffectForShipModeGame), "void EraseEffectForShipModeGame(void)");
static as::RegisterGlobalFunction s_SetIraiModeForHammerOnly("player", asFUNCTION(SetIraiModeForHammerOnly), "void SetIraiModeForHammerOnly(void)");
static as::RegisterGlobalFunction s_UnsetIraiMode("player", asFUNCTION(UnsetIraiMode), "void UnsetIraiMode(void)");
static as::RegisterGlobalFunction s_SetLockerModeForOpenOnly("player", asFUNCTION(SetLockerModeForOpenOnly), "void SetLockerModeForOpenOnly(void)");
static as::RegisterGlobalFunction s_UnetLockerMode("player", asFUNCTION(UnetLockerMode), "void UnetLockerMode(void)");
static as::RegisterGlobalFunction s_DisablePaperModeBgmControl("player", asFUNCTION(DisablePaperModeBgmControl), "void DisablePaperModeBgmControl(void)");
static as::RegisterGlobalFunction s_EnablePaperModeBgmControl("player", asFUNCTION(EnablePaperModeBgmControl), "void EnablePaperModeBgmControl(void)");
