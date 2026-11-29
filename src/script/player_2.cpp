// The script namespace `player`: Mario's paper modes (plane, slit, roll, ship), their lecture and
// minigame restrictions, and the ability results.

#include <cmath>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "collision/dbg/debug_flag.h"
#include "eft/manager.h"
#include "gfx/lct/locator.h"
#include "math/angle.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/voice.h"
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
    return mario->m_StateManager->m_RollSpin.turned / 360.0f;
}

static s32 GetRollModeChargeRawLevel() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->m_StateManager->m_RollSpin.turned;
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
static state::PlaneMode* GetPlaneModeState(Player* player) {
    return static_cast<state::PlaneMode*>(player->m_StateManager->m_States[STATE_PLANE_MODE].get());
}
// The plane's rotation: the first value of the block PlaneMode::m_SubWork points to.
static f32 GetPlaneModeRotate() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return GetPlaneModeState(mario)->m_SubWork->rotate;
}
// 0x71008e9660
static void FixPlaneModeRotate(f32 rotate) {
    Player* mario = GetMario();
    as::Context::current()->done();
    state::PlaneMode* plane = GetPlaneModeState(mario);
    plane->m_KeepSpeed = true;
    plane->m_FixedRotate = rotate;
}
static void UnfixPlaneModeRotate() {
    Player* mario = GetMario();
    as::Context::current()->done();
    state::PlaneMode* plane = GetPlaneModeState(mario);
    plane->m_KeepSpeed = false;
    plane->m_FixedRotate = 0.0f;
}
// 0x71008e9830
static void SetPlaneModeStop(bool stop) {
    Player* mario = GetMario();
    as::Context::current()->done();
    GetPlaneModeState(mario)->m_KeepPos = stop;
}
// 0x71008e9910
static void StartPlaneModeLoopSound() {
    Player* mario = GetMario();
    as::Context::current()->done();
    state::PlaneMode* plane = GetPlaneModeState(mario);
    if (!plane->m_Se.isValid()) {
        plane->m_Se = mario->playSE("SE_MAR_PaperPlane_lp", 1.0f,
                                    snd::data::GetDefineData("SND_FADE_FAST")->value.f);
    }
}
// 0x71008e9a30
static void StopPlaneModeLoopSound() {
    Player* mario = GetMario();
    as::Context::current()->done();
    state::PlaneMode* plane = GetPlaneModeState(mario);
    if (plane->m_Se.isValid()) {
        f32 fade = snd::data::GetDefineData("SND_FADE_FAST")->value.f;
        plane->m_Se.Get<snd::Voice>()->Stop(snd::Fade(fade), false);
        plane->m_Se.clear();
    }
}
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
// The paper modes leave the music alone; its filter and volume go back at once.
// 0x71008ebf10
static void DisablePaperModeBgmControl() {
    GetMario()->m_DisablePaperModeBgmControl = true;
    snd::g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, 0.0f);
    snd::slot::SetVolume("BGM", 1.0f, 0.0f);
    snd::slot::SetLPFEx("AMB_Master", 0.0f, 0.0f);
    as::Context::current()->done();
}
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

// The roll mode's turning (wld::fld::player::RollWork), which the link placed in this file.

namespace wld {
namespace fld {
namespace player {

// `angle` in [0, 360).
static f32 WrapAngle(f32 angle) {
    return std::fmod(std::fmod(angle, 360.0f) + 360.0f, 360.0f) + 0.0f;
}

// `angle` in [0, 360) moved by a turn to within half a turn of `base`.
static f32 NearAngle(f32 angle, f32 base) {
    if (std::fabs(angle - base) >= 180.0f) {
        angle += angle < base ? 360.0f : -360.0f;
    }
    return angle;
}

// The direction changed by more than a quarter turn: the roll faces the other side.
static void TakeDir(RollWork* roll, Player* player) {
    f32 prev = WrapAngle(roll->dir);
    f32 next = NearAngle(WrapAngle(player->m_Dir), prev);
    if (std::fabs(next - prev) > 90.0f) {
        roll->dirLeft = !roll->dirLeft;
    }
    roll->dir = player->m_Dir;
    roll->baseAngle = 180.0f - player->m_Dir;
    roll->baseAnglePrev = 180.0f - player->m_Dir;
}

// 0x71008e3fd8
void RollWork::reset(Player* player) {
    speed = 0.0f;
    accel = 0.0f;
    turn = player->m_MoveSpeed;
    TakeDir(this, player);
    f32 camera = player->getCameraAngle();
    f32 side = dirLeft ? -180.0f : 0.0f;
    f32 roll = WrapAngle(((270.0f - camera) - baseAngle) + side);
    unused2c = 0.0f;
    unused30 = 0.0f;
    unused34 = 0.0f;
    rollAngle = roll + 0.0f;
    viewAngle = camera + roll + 0.0f;
    sideAngle = 90.0f - viewAngle;
}

// 0x71008e41b0
void RollWork::setDir(Player* player, f32 offset) {
    TakeDir(this, player);
    f32 camera = player->getCameraAngle();
    f32 side = dirLeft ? -180.0f : 0.0f;
    f32 roll = WrapAngle(((270.0f - camera) - baseAngle) + side) + 0.0f + offset;
    rollAngle = roll;
    viewAngle = camera + roll;
    sideAngle = 90.0f - viewAngle;
}

// 0x71008e4384
void RollWork::move(Player* player) {
    updateSpeed(player);
    f32 run = turn / 10.0f;
    f32 angle = WrapAngle(180.0f - baseAngle);
    math::Vec3 step(0.0f, 0.0f, 0.0f);
    math::MoveDir(step, run, angle);
    player->m_Dir = angle;
    player->m_MoveSpeed = run;
    player->m_Position = player->m_Position + step;
    dir = angle;
    updateLct(player);
    player->m_Rot.set_y(0.0f);
    // The rolling sound every quarter turn and the dust every turn, on the ground.
    if (std::fabs(unused2c) > 90.0f) {
        unused2c = 0.0f;
        if ((player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) == 0) {
            player->playSE("SE_MAR_PaperRoll_Move", 1.0f, 0.0f);
        }
    }
    if (std::fabs(unused30) > 360.0f) {
        unused30 = 0.0f;
        if ((player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) == 0) {
            player->entryFootstepEffect("Eff_MAR_FLD_Walk");
        }
    }
}

// 0x71008e44bc
void RollWork::updateSpeed(Player* player) {
    // TODO: 10056 bytes, not drafted. From the draft: the stick's direction against the camera
    // (math::AngleABf) and its level give the target speed and acceleration
    // (GetRollSpeedParams); the speed eases to it (intplGetValue) and turns the angles: baseAngle
    // follows the stick by the turn rate, rollAngle and viewAngle by the speed, lctAngleX and
    // lctAngleZ lean the "Roll_Lct" joint into the turn; unused2c and unused30 add up the turning
    // for the sound and the dust (move).
    (void)player;
}

// 0x71008e6c04
void RollWork::updateLct(Player* player) {
    if (collision::dbg::g_DebugFlag.m_ResetSlopeAfterRoll) {
        State* state = player->m_StateManager->m_Current;
        if (state == nullptr || state->m_Id != STATE_ROLL_MODE_END) {
            player->m_HitObj->slopeTime = sideAngle - 90.0f;
        }
        bool rolling = false;
        if (player->m_Pera->m_Type == chr::PERA_ROLL) {
            rolling = state == nullptr ||
                      (static_cast<u32>(state->m_Id) & ~1u) != STATE_ROLL_MODE_START;
        }
        player->m_HitObj->slopeSet = rolling;
    }
    gfx::lct::Locator* lct = FindLocator(player, "Roll_Lct");
    if (lct != nullptr) {
        lct->m_IsEnabled = true;
        lct->m_Rotate->setX(-lctAngleX);
        lct->m_Rotate->setZ(-lctAngleZ);
    }
    gfx::lct::Locator* exportLct = FindLocator(player, "Export");
    if (exportLct != nullptr) {
        exportLct->m_IsEnabled = true;
        exportLct->m_Rotate->setY(sideAngle);
    }
}

// 0x71008e6d64
void RollWork::follow(Player* player) {
    // The direction of the frame's move, or the player's own when it hardly moved.
    math::Vec3 moved = player->m_Position - player->m_SetPosPrev;
    f32 length = moved.Length() * 10.0f;
    f32 angle = player->m_Dir;
    if (length > 0.1f) {
        angle = math::AngleABf(0.0f, 0.0f, moved.get_x(), moved.get_z());
    }
    (void)angle;
    // TODO: the rest of the 1364 bytes: as setDir from `angle`, the roll angle eased toward the
    // camera's (math::AngleABf of the camera) and lctAngleZ cleared, then updateLct.
    lctAngleZ = 0.0f;
    updateLct(player);
}

// 0x71008e72b8
bool RollWork::isLeft(Player* player) {
    f32 camera = WrapAngle(player->getCameraAngle() + 180.0f);
    f32 dir = NearAngle(WrapAngle(player->m_Dir), camera);
    return dir - camera > 0.0f;
}

// The angle `angle` in (-180, 180].
static f32 SignedAngle(f32 angle) {
    f32 wrapped = WrapAngle(angle);
    if (std::fabs(wrapped) >= 180.0f) {
        wrapped += wrapped < 0.0f ? 360.0f : -360.0f;
    }
    return wrapped;
}

// 0x71008e73d4
void RollWork::updateEnd(Player* player) {
    lctAngleX = SignedAngle(lctAngleX) * 0.3f;
    lctAngleZ = SignedAngle(lctAngleZ) * 0.3f;
    f32 side = WrapAngle(sideAngle);
    sideAngle = side;
    sideAngle = side + SignedAngle(side) * -0.2f;
    updateLct(player);
}

// 0x71008e7574
void RollWork::finish(Player* player) {
    gfx::lct::Locator* lct = FindLocator(player, "Roll_Lct");
    if (lct != nullptr) {
        lct->m_Rotate->setX(0.0f);
        lct->m_Rotate->setZ(0.0f);
        lct->m_IsEnabled = false;
    }
    gfx::lct::Locator* exportLct = FindLocator(player, "Export");
    if (exportLct != nullptr) {
        exportLct->m_Rotate->setY(0.0f);
        exportLct->m_IsEnabled = false;
    }
}

// 0x71008e763c
void GetRollSpeedParams(Player* player, f32* speed, f32* accel) {
    // TODO: 1648 bytes, not drafted: the roll's top speed and acceleration from the stick's level,
    // the moon (IsMoonGravity) and the Slow Go badge (pouch::PouchData::isSlowGo), eased by
    // intplGetValue.
    (void)player;
    *speed = 0.0f;
    *accel = 0.0f;
}

}  // namespace player
}  // namespace fld
}  // namespace wld
