// The script namespace `player`: Mario's paper modes (plane, slit, roll, ship), their lecture and
// minigame restrictions, and the ability results.

#include <algorithm>
#include <cmath>

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "collision/dbg/debug_flag.h"
#include "collision/hit/check_c_tree.h"
#include "collision/hit/hit_info.h"
#include "eft/manager.h"
#include "fake.h"
#include "gfx/lct/locator.h"
#include "global/c_collision_scene.h"
#include "global/c_model_wii_u.h"
#include "math/angle.h"
#include "math/interp.h"
#include "math/vector.h"
#include "nn/util/util_MathEst.h"
#include "pouch/pouch.h"
#include "snd/data/data.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/angle.h"
#include "wld/cam/manager.h"
#include "wld/chr/hit_obj_walk.h"
#include "wld/fld/player/hammer.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/state.h"
#include "wld/fld/player/plane_mode_statics.h"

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
    return mario->getStateManager()->m_RollSpin.turned / 360.0f;
}

static s32 GetRollModeChargeRawLevel() {
    Player* mario = GetMario();
    as::Context::current()->done();
    return mario->getStateManager()->m_RollSpin.turned;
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
// The flag's setter, inline in the original: the bool is converted where it is stored, after the
// object is loaded.
static inline void SetKeepPos(state::PlaneMode* plane, bool keep) {
    plane->m_KeepPos = keep;
}

// 0x71008e9830
static void SetPlaneModeStop(bool stop) {
    Player* mario = GetMario();
    as::Context::current()->done();
    SetKeepPos(GetPlaneModeState(mario), stop);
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
    wld::fld::player::PlayerParam* param = wld::fld::player::g_Manager->m_Param.get();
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
        if (angle < base) {
            angle += 360.0f;
        } else {
            angle -= 360.0f;
        }
    }
    return angle;
}

// How far `angle` is from `base`, the short way round.
static f32 AngleDiff(f32 base, f32 angle) {
    return std::fabs(math::CompareAngle(base, angle));
}

// The direction changed by more than a quarter turn: the roll faces the other side.
static void TakeDir(RollWork* roll, Player* player) {
    f32 dir = player->m_Dir;
    f32 prev = WrapAngle(roll->dir);
    f32 next = NearAngle(WrapAngle(dir), prev);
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
    f32 camera = player->m_ModelLoads.m_Model->getCamAngle();
    f32 roll = WrapAngle(((270.0f - camera) - baseAngle) + (dirLeft ? -180.0f : 0.0f));
    unused2c = 0.0f;
    unused30 = 0.0f;
    unused34 = 0.0f;
    rollAngle = roll + 0.0f;
    viewAngle = camera + rollAngle;
    sideAngle = 90.0f - viewAngle;
}

// 0x71008e41b0
void RollWork::setDir(Player* player, f32 offset) {
    TakeDir(this, player);
    f32 camera = player->m_ModelLoads.m_Model->getCamAngle();
    f32 roll = WrapAngle(((270.0f - camera) - baseAngle) + (dirLeft ? -180.0f : 0.0f)) + 0.0f + offset;
    rollAngle = roll;
    viewAngle = camera + roll;
    sideAngle = 90.0f - viewAngle;
}

// 0x71008e4384
void RollWork::move(Player* player) {
    updateSpeed(player);
    f32 run = turn / 10.0f;
    f32 angle = WrapAngle(180.0f - baseAngle);
    {
        math::Vec3 step(0.0f, 0.0f, 0.0f);
        math::MoveDir(step, run, angle);
        player->m_Dir = angle;
        player->m_MoveSpeed = run;
        player->m_Position = player->m_Position + step;
    }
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

static f32 StickAngle(f32 x, f32 z);
extern f32 g_RollUnk510;
extern f32 g_RollUnk514;
extern f32 g_RollUnk518;
extern f32 g_RollUnk51c;
extern f32 g_RollUnk520;
extern f32 g_RollStickMag;
extern bool g_RollUnk528;
extern bool g_RollUnk52c;
extern f32 g_RollUnk530;
extern f32 g_RollUnk534;
extern f32 g_RollUnk538;
extern f32 g_RollUnk53c;
extern f32 g_RollUnk540;

// The next speed with rollFlagA8: it slows down whenever the slope does not push, whatever the stick.
static void SlowWithoutPush(Player* player, f32 totalX, f32 totalZ, f32* nextX, f32* nextZ) {
    if (g_RollUnk538 == 0.0f && g_RollUnk53c == 0.0f) {
        if (g_RollUnk528 || (player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) == 0) {
            f32 damp = g_RollUnk528 ? 0.5f : 0.05f;
            *nextX -= *nextX * damp;
            *nextZ -= *nextZ * damp;
        }
        if (std::fabs(*nextX) < 0.5f) {
            *nextX = 0.0f;
        }
        if (std::fabs(*nextZ) < 0.5f) {
            *nextZ = 0.0f;
        }
    }
    if (totalX != 0.0f || totalZ != 0.0f) {
        GetRollSpeedParams(player, nextX, nextZ);
    }
}

// The world direction the roll's side faces, rounded to a hundredth of a degree.
static f32 RollDir(f32 roll, f32 camera) {
    return math::CorrectDeg(std::round((270.0f - roll - camera) * 100.0f) / 100.0f);
}

static bool IsStickXOff(const Player* player) {
    bool off = player->m_DisableMoveStickX;
    bool offSys = player->m_DisableMoveStickXSys;
    return off || offSys;
}

static bool IsStickYOff(const Player* player) {
    bool off = player->m_DisableMoveStickY;
    bool offSys = player->m_DisableMoveStickYSys;
    return off || offSys;
}

// 0x71008e44bc
void RollWork::updateSpeed(Player* player) {
    f32 rawX = 0.0f;
    if (!IsStickXOff(player)) {
        rawX = player->m_HitOffsetY;
    }
    f32 rawY = 0.0f;
    if (!IsStickYOff(player)) {
        rawY = player->m_HitOffsetZ;
    }

    g_MoveWork.rollStickBias = 4.0f;
    math::Vec3 stickDir;
    stickDir.set_x(rawX);
    stickDir.set_y(-rawY);
    if (std::fabs(rawX) > std::fabs(rawY)) {
        stickDir.set_x(rawX * ((std::fabs(rawX) - std::fabs(rawY)) * g_MoveWork.rollStickBias + 1.0f));
    }
    if (std::fabs(stickDir.get_x()) < std::fabs(stickDir.get_y())) {
        stickDir.set_y(stickDir.get_y() *
                       ((std::fabs(stickDir.get_y()) - std::fabs(stickDir.get_x())) * g_MoveWork.rollStickBias + 1.0f));
    }
    if (!stickDir.XY_Normalize()) {
        stickDir.Set(0.0f, 0.0f, 0.0f);
    }
    g_RollUnk510 = stickDir.get_x() * 127.0f;
    g_RollUnk514 = stickDir.get_y() * -127.0f;

    g_RollUnk518 = player->m_ModelLoads.m_Model->getCamAngle();
    g_RollUnk52c = std::fabs(g_RollUnk510) < 10.0f && std::fabs(g_RollUnk514) < 10.0f;

    f32 stickLen = std::sqrt(rawX * rawX + rawY * rawY);
    g_RollUnk540 = stickLen;
    g_RollUnk540 = intplGetValue(1, 0.0f, 1.0f, stickLen, 1.0f);

    {
        f32 velAngle = math::CalcDir(speed, -accel);
        math::Vec3 velDir(0.0f, 0.0f, 0.0f);
        math::MoveDir(velDir, 1.0f, velAngle);

        const collision::hit::HitInfoList& infos = player->m_HitShape->hitInfos();
        const std::vector<collision::hit::HitInfoUnit*>& units = infos.getUnits();

        std::vector<collision::hit::HitInfoUnit*>::const_iterator floorIt =
            std::find_if(units.begin(), units.end(), [](const collision::hit::HitInfoUnit* unit) {
                return unit->m_Group == collision::hit::HIT_PLACE_FLOOR &&
                       unit->getType() == collision::hit::HIT_TYPE_MESH;
            });

        if (floorIt != units.end()) {
            const collision::result::ResultMeshHit* hit = (*floorIt)->GetResult<collision::result::ResultMeshHit>();
            math::Vec3 normal = hit != nullptr ? hit->normal : math::Vec3(0.0f, 0.0f, 0.0f);
            math::Vec3 side(normal.get_z(), 0.0f, normal.get_y());
            g_RollUnk51c = std::round((math::CalcDir(side) - 180.0f) * 100.0f) / 100.0f;
            math::Vec3 front(normal.get_x(), 0.0f, normal.get_y());
            g_RollUnk520 = std::round((math::CalcDir(front) - 180.0f) * 100.0f) / 100.0f;
            g_RollStickMag = math::CalcDir(
                std::sqrt(normal.get_x() * normal.get_x() + normal.get_z() * normal.get_z()), -normal.get_y());
            g_RollUnk51c = -g_RollUnk51c;
            if (g_RollStickMag <= 3.1f) {
                g_RollUnk51c = 0.0f;
                g_RollUnk520 = 0.0f;
                g_RollStickMag = 0.0f;
            }
        } else {
            g_RollUnk520 = 0.0f;
            g_RollUnk51c = 0.0f;
            g_RollStickMag = 0.0f;
        }

        std::vector<collision::hit::HitInfoUnit*>::const_iterator slopeIt = std::find_if(
            units.begin(), units.end(), [velDir](const collision::hit::HitInfoUnit* unit) {
                if (unit->m_Group == 8 && unit->getType() == collision::hit::HIT_TYPE_MESH) {
                    const collision::result::ResultMeshHit* hit = unit->GetResult<collision::result::ResultMeshHit>();
                    if (hit != nullptr) {
                        f32 dot = math::Vec3(velDir.get_x(), 0.0f, -velDir.get_z())
                                      .Dot(math::Vec3(hit->normal.get_x(), 0.0f, hit->normal.get_z()));
                        f32 slope = angleABf(
                            0.0f,
                            0.0f,
                            std::sqrt(hit->normal.get_x() * hit->normal.get_x() +
                                      hit->normal.get_z() * hit->normal.get_z()),
                            -hit->normal.get_y());
                        if (dot < nn::util::CosEst(nn::util::DegreeToRadian(120.0f)) &&
                            slope >= ::g_CollisionParam.m_SlopeAngleMin &&
                            slope <= ::g_CollisionParam.m_SlopeAngleMax) {
                            return true;
                        }
                    }
                }
                return false;
            });
        g_RollUnk528 = slopeIt != units.end();

        std::vector<collision::hit::HitInfoUnit*>::const_iterator ceilIt =
            std::find_if(units.begin(), units.end(), [](const collision::hit::HitInfoUnit* unit) {
                return unit->m_Group == 9 && unit->getType() == collision::hit::HIT_TYPE_MESH;
            });
        // FAKE: the end is read again through the accessor (docs/FAKES.md).
        bool ceilFound = ceilIt != infos.getUnits().end();
        if (ceilFound && (player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) != 0) {
            unused3c = true;
        }

        if ((player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) != 0 && g_RollUnk528) {
            unused34 = 0.0f;
            f32 sx = speed;
            f32 sz = accel;
            sx -= sx * 0.2f;
            sz -= sz * 0.2f;
            speed = std::fabs(sx) < 1.0f ? 0.0f : sx;
            accel = std::fabs(sz) < 1.0f ? 0.0f : sz;
        }
        if ((player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) != 0 && ceilFound) {
            if (!player->m_Jump.started) {
                f32 boundAdd = player->m_Jump.data->boundAdd;
                f32 param0 = player->m_Jump.params[0];
                player->m_Jump.started = true;
                player->m_Jump.params[0] = std::max(boundAdd + param0, 0.0f);
            }
            unused34 = 0.0f;
        }
    }

    f32 camera = g_RollUnk518;
    f32 stickX = g_RollUnk510;
    f32 stickZ = g_RollUnk514;
    f32 stickWorldLen = std::sqrt(stickX * stickX + stickZ * stickZ);
    f32 stickAngleCam = math::CorrectDeg(math::CalcDir(stickX, stickZ) - camera);
    f32 stickRad = nn::util::DegreeToRadian(stickAngleCam);
    f32 targetX = stickWorldLen * nn::util::SinEst(stickRad);
    f32 targetZ = stickWorldLen * -nn::util::CosEst(stickRad);

    if (targetX != 0.0f || targetZ != 0.0f) {
        if (AngleDiff(baseAngle, math::CalcDir(targetX, targetZ)) > 112.5f) {
            f32 len = std::sqrt(targetX * targetX + targetZ * targetZ);
            f32 baseRad = nn::util::DegreeToRadian(baseAngle);
            targetX = -len * nn::util::SinEst(baseRad);
            targetZ = len * nn::util::CosEst(baseRad);
        }
    }

    g_RollUnk530 = targetX;
    g_RollUnk534 = targetZ;
    g_RollUnk538 = 0.0f;
    g_RollUnk53c = 0.0f;

    if ((player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) == 0) {
        f32 moveDir = math::CorrectDeg(math::CalcDir(speed, accel));
        f32 moveSideDir = math::CorrectDeg(math::CalcDir(speed, accel) + 90.0f);

        if (g_RollUnk520 > 0.05f) {
            f32 factor = moveDir > 180.0f ? 180.0f : 140.0f;
            f32 push = factor * nn::util::SinEst(nn::util::DegreeToRadian(g_RollUnk520));
            f32 pushX = g_RollUnk538 - push;
            g_RollUnk538 = pushX;
            if (g_RollUnk530 + pushX <= -100.0f) {
                // FAKE: a block of its own (docs/FAKES.md): one block more before register allocation.
                FAKE_NEW_BLOCK();
                g_RollUnk530 = -100.0f - pushX;
            }
        } else if (g_RollUnk520 < -0.05f) {
            f32 factor = moveDir < 180.0f ? 180.0f : 140.0f;
            f32 push = factor * nn::util::SinEst(nn::util::DegreeToRadian(g_RollUnk520));
            f32 pushX = g_RollUnk538 - push;
            g_RollUnk538 = pushX;
            if (g_RollUnk530 + pushX >= 100.0f) {
                g_RollUnk530 = 100.0f - pushX;
            }
        }

        if (g_RollUnk51c > 0.05f) {
            f32 factor = moveSideDir > 180.0f ? 180.0f : 140.0f;
            f32 push = factor * nn::util::SinEst(nn::util::DegreeToRadian(g_RollUnk51c));
            f32 pushZ = g_RollUnk53c - push;
            g_RollUnk53c = pushZ;
            if (g_RollUnk534 + pushZ <= -100.0f) {
                g_RollUnk534 = -100.0f - pushZ;
            }
        } else if (g_RollUnk51c < -0.05f) {
            f32 factor = moveSideDir < 180.0f ? 180.0f : 140.0f;
            f32 push = factor * nn::util::SinEst(nn::util::DegreeToRadian(g_RollUnk51c));
            f32 pushZ = g_RollUnk53c - push;
            g_RollUnk53c = pushZ;
            if (g_RollUnk534 + pushZ >= 100.0f) {
                g_RollUnk534 = 100.0f - pushZ;
            }
        }

        f32 totalX = g_RollUnk538 + g_RollUnk530;
        f32 totalZ = g_RollUnk53c + g_RollUnk534;
        if (totalX != 0.0f || totalZ != 0.0f) {
            if (AngleDiff(baseAngle, math::CalcDir(totalX, totalZ)) > 112.5f) {
                f32 lenX = g_RollUnk538 + g_RollUnk530;
                f32 lenZ = g_RollUnk53c + g_RollUnk534;
                f32 len = std::sqrt(lenX * lenX + lenZ * lenZ);
                g_RollUnk538 = -len * nn::util::SinEst(nn::util::DegreeToRadian(baseAngle)) - g_RollUnk530;
                g_RollUnk53c = len * nn::util::CosEst(nn::util::DegreeToRadian(baseAngle)) - g_RollUnk534;
            }
        }
    }

    {
        f32 nextX = speed;
        f32 nextZ = accel;
        if (g_RollUnk528 && g_RollUnk52c) {
            nextX += (0.0f - nextX) * 0.6f;
            nextZ += (0.0f - nextZ) * 0.6f;
            if (std::fabs(nextX) < 0.1f) {
                nextX = 0.0f;
            }
            if (std::fabs(nextZ) < 0.1f) {
                nextZ = 0.0f;
            }
        }

        f32 totalX = g_RollUnk530 + g_RollUnk538;
        f32 totalZ = g_RollUnk534 + g_RollUnk53c;
        if (g_MoveWork.rollFlagA8) {
            SlowWithoutPush(player, totalX, totalZ, &nextX, &nextZ);
        } else {
            if (totalX == 0.0f && totalZ == 0.0f) {
                if (g_RollUnk528 || (player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) == 0) {
                    f32 damp = g_RollUnk528 ? 0.5f : 0.05f;
                    nextX -= nextX * damp;
                    nextZ -= nextZ * damp;
                }
                if (std::fabs(nextX) < 0.5f) {
                    nextX = 0.0f;
                }
                if (std::fabs(nextZ) < 0.5f) {
                    nextZ = 0.0f;
                }
            } else {
                GetRollSpeedParams(player, &nextX, &nextZ);
            }
        }

        speed = nextX;
        accel = nextZ;
    }

    f32 newAngle = StickAngle(speed, -accel);
    f32 newRad = nn::util::DegreeToRadian(newAngle);
    f32 sx = speed * nn::util::SinEst(newRad);
    f32 sz = accel * nn::util::CosEst(newRad);
    f32 mag = std::sqrt(sx * sx + sz * sz);
    f32 nextTurn = mag * 0.05f;
    if (nextTurn < 0.05f) {
        nextTurn = 0.0f;
    }
    turn = nextTurn;
    if (nextTurn != 0.0f) {
        baseAngle = newAngle;
    } else {
        newAngle = baseAngle;
    }
    nextTurn *= player->m_Owner->m_Clock->m_Frames * 0.5f;
    camera = g_RollUnk518;
    turn = nextTurn;

    f32 targetRollDir = RollDir(rollAngle, camera);
    f32 diff = AngleDiff(newAngle, targetRollDir);
    f32 lean = turn * 7.0f;
    f32 leanStep = diff > 90.0f ? -lean : lean;
    if ((player->m_StatusFlags & (chr::STATUS_JUMP | chr::STATUS_FALL)) != 0) {
        leanStep = unused34 + (leanStep - unused34) * 0.05f;
    }
    unused34 = leanStep;
    lctAngleX = math::CorrectDeg(lctAngleX + leanStep);

    // The turn since the last sound and the last dust begins again when the roll changes its direction.
    if (unused2c < 0.0f && leanStep > 0.0f) {
        unused2c = 0.0f;
    }
    if (unused2c > 0.0f && leanStep < 0.0f) {
        unused2c = 0.0f;
    }
    unused2c += leanStep;
    if (unused30 < 0.0f && leanStep > 0.0f) {
        unused30 = 0.0f;
    }
    if (unused30 > 0.0f && leanStep < 0.0f) {
        unused30 = 0.0f;
    }
    unused30 += leanStep;

    if (turn != 0.0f) {
        f32 prevAngle = baseAnglePrev;
        f32 cam = g_RollUnk518;
        if (AngleDiff(prevAngle, newAngle) > 135.0f) {
            prevAngle = math::CorrectDeg(prevAngle + 180.0f);
        }
        f32 camDiff = math::CorrectDeg(cam + prevAngle);
        f32 angleDiff = std::fabs(prevAngle - newAngle);
        if (!(camDiff > 180.0f)) {
            if (angleDiff > 90.0f && prevAngle > newAngle) {
                newAngle += 360.0f;
            }
        } else {
            if (angleDiff > 90.0f && prevAngle < newAngle) {
                prevAngle += 360.0f;
            }
        }
        if (std::fabs(prevAngle - newAngle) > 180.0f) {
            if (prevAngle > newAngle) {
                prevAngle -= 360.0f;
            } else {
                newAngle -= 360.0f;
            }
        }
        f32 leadAngle = math::CorrectDeg(prevAngle + (newAngle - prevAngle) * 1.2f);
        f32 dirRoll = RollDir(rollAngle, g_RollUnk518);
        if (dirLeft) {
            dirRoll = math::CorrectDeg(dirRoll + 180.0f);
        }
        if (AngleDiff(leadAngle, dirRoll) > 112.5f) {
            dirLeft = !dirLeft;
        }
        cam = g_RollUnk518;
        baseAngle = leadAngle;
        baseAnglePrev = leadAngle;
        f32 offset = 270.0f - cam - leadAngle;
        f32 targetRoll = math::CorrectDeg((dirLeft ? -180.0f : 0.0f) + offset);
        rollAngle += math::CompareAngle(rollAngle, targetRoll) * 0.25f;
        rollAngle = math::CorrectDeg(rollAngle);
        viewAngle = cam + rollAngle;
        sideAngle = 90.0f - viewAngle;
    }

    lctAngleZ = g_RollUnk520 == 0.0f
                    ? 0.0f
                    : math::CorrectDeg(-g_RollUnk520 * nn::util::SinEst(nn::util::DegreeToRadian(rollAngle)));
}

// 0x71008e6c04
// FAKE: noinline (docs/FAKES.md): main keeps it out of line from RollWork::follow.
__attribute__((noinline)) void RollWork::updateLct(Player* player) {
    if (collision::dbg::g_DebugFlag.m_ResetSlopeAfterRoll) {
        if (player->m_StateManager->m_Current == nullptr ||
            player->m_StateManager->m_Current->m_Id != STATE_ROLL_MODE_END) {
            player->m_HitObj->slopeTime = sideAngle - 90.0f;
        }
        bool rolling = false;
        if (player->m_Pera->m_Type == chr::PERA_ROLL) {
            State* cur = player->m_StateManager->m_Current;
            rolling = cur == nullptr ||
                      (static_cast<u32>(cur->m_Id) & ~1u) != STATE_ROLL_MODE_START;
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
    math::Vec3 xz = moved;
    xz.set_y(0.0f);
    f32 length = xz.Length() * 10.0f;
    f32 angle = player->m_Dir;
    if (length > 0.1f) {
        angle = math::CalcDir(moved.get_x(), moved.get_z());
    }

    f32 prev = WrapAngle(dir);
    f32 next = NearAngle(WrapAngle(angle), prev);
    if (std::fabs(next - prev) > 90.0f) {
        dirLeft = !dirLeft;
    }
    dir = angle;
    baseAngle = 180.0f - angle;
    baseAnglePrev = 180.0f - angle;
    player->m_Dir = angle;

    f32 baseNow = baseAngle;
    f32 rollNow = rollAngle;
    f32 cam = player->m_ModelLoads.m_Model->getCamAngle();
    f32 dirRoll = WrapAngle(std::round((270.0f - rollNow - cam) * 100.0f) / 100.0f);
    f32 base = WrapAngle(baseNow);
    f32 rollDir = WrapAngle(dirRoll);
    lctAngleZ = 0.0f;
    bool flip = std::fabs(NearAngle(rollDir, base) - base) > 90.0f;
    f32 forward = length * 7.0f;
    f32 back = -(length * 7.0f);
    lctAngleX += flip ? back : forward;

    f32 camera = player->m_ModelLoads.m_Model->getCamAngle();
    f32 offset = 270.0f - camera - baseAngle;
    f32 targetRoll = WrapAngle((dirLeft ? -180.0f : 0.0f) + offset);
    f32 curRoll = WrapAngle(rollAngle);
    f32 nearTarget = NearAngle(WrapAngle(targetRoll), curRoll);
    bool rising = std::fabs(moved.get_y()) > 0.1f;
    bool far = length > 0.1f;
    f32 rate = (far || rising) ? 0.25f : 0.75f;
    rollAngle += (nearTarget - curRoll) * rate;
    rollAngle = WrapAngle(rollAngle);
    f32 view = camera + rollAngle;
    f32 side = 90.0f - view;
    viewAngle = view;
    sideAngle = side;
    updateLct(player);
    player->m_Rot.set_y(0.0f);
}

// 0x71008e72b8
// FAKE: noinline (docs/FAKES.md): main keeps it out of line from EndRollMode::enter.
__attribute__((noinline)) bool RollWork::isLeft(Player* player) {
    f32 camAngle = player->m_ModelLoads.m_Model->getCamAngle();
    f32 dir = player->m_Dir;
    f32 camera = WrapAngle(camAngle + 180.0f);
    f32 nearDir = NearAngle(WrapAngle(dir), camera);
    return nearDir - camera > 0.0f;
}

// The angle `angle` in (-180, 180].
static f32 SignedAngle(f32 angle) {
    f32 wrapped = WrapAngle(angle);
    if (std::fabs(wrapped) >= 180.0f) {
        if (wrapped < 0.0f) {
            wrapped += 360.0f;
        } else {
            wrapped -= 360.0f;
        }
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
// FAKE: noinline (docs/FAKES.md): main calls it out of line from endRollModeImmediate and EndRollMode.
__attribute__((noinline)) void RollWork::finish(Player* player) {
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

extern "C" __attribute__((visibility("hidden"))) const f32 g_AtanOctantTable[];

static f32 StickAngle(f32 x, f32 z) {
    f32 ax = std::fabs(x);
    f32 az = std::fabs(z);
    if (ax > az) {
        f32 angle = (az / ax) * 45.0f;
        f32 t = angle + angle;
        s32 index = t >= 0.0f ? static_cast<s32>(t + 0.5f) : -static_cast<s32>(0.5f - t);
        angle *= g_AtanOctantTable[index];
        if (x >= 0.0f) {
            if (z >= 0.0f) {
                return 90.0f + angle;
            }
            return 90.0f - angle;
        }
        if (z >= 0.0f) {
            return 270.0f - angle;
        }
        return 270.0f + angle;
    }
    if (z == 0.0f) {
        return 0.0f;
    }
    f32 angle = (ax / az) * 45.0f;
    f32 t = angle + angle;
    s32 index = t >= 0.0f ? static_cast<s32>(t + 0.5f) : -static_cast<s32>(0.5f - t);
    angle *= g_AtanOctantTable[index];
    if (z >= 0.0f) {
        if (x >= 0.0f) {
            return 180.0f - angle;
        }
        return 180.0f + angle;
    }
    if (x >= 0.0f) {
        return angle;
    }
    return 360.0f - angle;
}

f32 g_RollUnk510;
f32 g_RollUnk514;
f32 g_RollUnk518;
f32 g_RollUnk51c;
f32 g_RollUnk520;
f32 g_RollStickMag;
bool g_RollUnk528;
bool g_RollUnk52c;
f32 g_RollUnk530;
f32 g_RollUnk534;
f32 g_RollUnk538;
f32 g_RollUnk53c;
f32 g_RollUnk540;

// 0x71008e763c
void GetRollSpeedParams(Player* player, f32* speed, f32* accel) {
    f32 baseSpeed = player->m_Style->m_RunSpeed;
    if (pouch::g_PouchData->isSlowGo()) {
        baseSpeed = player->m_Style->m_WalkSpeed;
    }
    f32 s9 = baseSpeed * 0.5f * 10.0f;
    s9 *= player->m_StickMoveScale;
    f32 s10 = g_MoveWork.rollFlagA8 ? g_MoveWork.rollFloatAC : 0.025f;
    f32 s12 = s9 / 0.05f;

    f32 scaleX = 1.0f;
    if (std::fabs(g_RollStickMag) >= 3.1f) {
        f32 angle = WrapAngle(StickAngle(*speed, *accel));
        if (g_RollUnk520 > 0.0f) {
            if (angle > 180.0f) {
                scaleX = 2.0f;
            } else {
                scaleX = g_MoveWork.rollFloatB0;
            }
        } else if (g_RollUnk520 < 0.0f) {
            if (angle < 180.0f) {
                scaleX = 2.0f;
            } else {
                scaleX = g_MoveWork.rollFloatB0;
            }
        }
    }

    f32 tX = intplGetValue(1, 0.0f, 1.0f, std::fabs(g_RollUnk520) - 3.1f, 11.9f);
    f32 multX = (scaleX - 1.0f) * tX + 1.0f;
    bool moonX = player->isMoonGravity();
    f32 adjX = moonX ? multX * 0.5f : multX;
    f32 limitX = s12 * adjX * g_RollUnk540;
    f32 clampLimX = moonX ? 30.0f : 60.0f;
    f32 maxSpeedX = adjX * 60.0f;

    f32 d1 = s10 * g_RollUnk530;
    f32 d2 = s10 * g_RollUnk538;
    if (g_MoveWork.rollFlagA9) {
        f32 limit = limitX;
        if (d1 > 0.0f) {
            d1 = std::fmax(std::fmin(d1, limit - *speed), 0.0f);
        } else {
            d1 = std::fmin(std::fmax(d1, -limit - *speed), 0.0f);
        }
        if (d2 > 0.0f) {
            d2 = std::fmax(std::fmin(d2, clampLimX - *speed), 0.0f);
        } else {
            d2 = std::fmin(std::fmax(d2, -clampLimX - *speed), 0.0f);
        }
    }
    f32 nextX = *speed + d1 + d2;
    *speed = nextX;
    if (nextX * nextX + (*accel) * (*accel) > maxSpeedX * maxSpeedX) {
        nextX = std::fmin(std::fmax(nextX, -maxSpeedX), maxSpeedX);
        *speed = nextX;
    }

    f32 scaleZ = 1.0f;
    if (std::fabs(g_RollStickMag) >= 1.0f) {
        f32 angle = WrapAngle((g_RollUnk518 - StickAngle(nextX, *accel)) + 90.0f);
        if (g_RollUnk51c > 0.0f) {
            if (angle > 180.0f) {
                scaleZ = 2.0f;
            } else {
                scaleZ = g_MoveWork.rollFloatB0;
            }
        } else if (g_RollUnk51c < 0.0f) {
            if (angle < 180.0f) {
                scaleZ = 2.0f;
            } else {
                scaleZ = g_MoveWork.rollFloatB0;
            }
        }
    }

    f32 tZ = intplGetValue(1, 0.0f, 1.0f, std::fabs(g_RollUnk520) - 3.1f, 11.9f);
    f32 multZ = (scaleZ - 1.0f) * tZ + 1.0f;
    bool moonZ = player->isMoonGravity();
    f32 adjZ = moonZ ? multZ * 0.5f : multZ;
    f32 limitZ = s12 * adjZ * g_RollUnk540;
    f32 clampLimZ = moonZ ? 30.0f : 60.0f;
    f32 maxSpeedZ = adjZ * 60.0f;

    f32 a1 = s10 * -g_RollUnk534;
    f32 a2 = s10 * -g_RollUnk53c;
    if (g_MoveWork.rollFlagA9) {
        f32 limit = limitZ;
        if (a1 > 0.0f) {
            a1 = std::fmax(std::fmin(a1, limit - *accel), 0.0f);
        } else {
            a1 = std::fmin(std::fmax(a1, -limit - *accel), 0.0f);
        }
        if (a2 > 0.0f) {
            a2 = std::fmax(std::fmin(a2, clampLimZ - *accel), 0.0f);
        } else {
            a2 = std::fmin(std::fmax(a2, -clampLimZ - *accel), 0.0f);
        }
    }
    f32 nextZ = *accel + a1 + a2;
    *accel = nextZ;
    if ((*speed) * (*speed) + nextZ * nextZ > maxSpeedZ * maxSpeedZ) {
        *accel = std::fmin(std::fmax(nextZ, -maxSpeedZ), maxSpeedZ);
    }
}

}  // namespace player
}  // namespace fld
}  // namespace wld
