// The script namespace `btl::ac`: natives that start and read the battle's action commands
// (wld::btl::ACWork).

#include <cstring>

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/ac/constants.h"

using namespace wld::btl;

static s32 GetDifficulty() {
    s32 value = g_BattleWork->m_AC->m_Difficulty;
    as::Context::current()->done();
    return value;
}

static void TimingFlagOn(s32 flag) {
    g_BattleWork->m_AC->m_TimingFlags |= flag;
    as::Context::current()->done();
}

static void TimingFlagOff(s32 flag) {
    g_BattleWork->m_AC->m_TimingFlags &= ~flag;
    as::Context::current()->done();
}

static void GuardFlagOn(s32 flag) {
    g_BattleWork->m_AC->m_GuardFlags |= flag;
    as::Context::current()->done();
}

static void GuardFlagOff(s32 flag) {
    g_BattleWork->m_AC->m_GuardFlags &= ~flag;
    as::Context::current()->done();
}

static void HelpDispOn() {
    if (g_ACHelpDisp.m_State != ACHELP_STATE_SHOWN) {
        g_ACHelpDisp.m_Closing = false;
        g_ACHelpDisp.m_State = ACHELP_STATE_SHOWN;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    as::Context::current()->done();
}


static void HelpDispOff() {
    if (g_ACHelpDisp.m_State != ACHELP_STATE_HIDDEN) {
        g_ACHelpDisp.m_State = ACHELP_STATE_HIDDEN;
        g_ACHelpDisp.m_Closing = true;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    as::Context::current()->done();
}

static void Start2() {
    g_BattleWork->m_AC->m_Timer = 100;
    as::Context::current()->done();
}

static bool CheckDispOff() {
    u32 flags = g_BattleWork->m_AC->m_DispFlags;
    as::Context::current()->done();
    return (flags & AC_DISP_FLAG_OFF) != 0;
}

static s32 ResultDefence() {
    as::Context::current()->done();
    return g_BattleWork->m_AC->m_Result;
}

static void SetGuardLectureMode(bool flag) {
    as::Context::current()->done();
    g_BattleWork->m_AC->m_GuardLectureMode = flag;
}

static void SetCounLectureMode(bool flag) {
    as::Context::current()->done();
    g_BattleWork->m_AC->m_CounterLectureMode = flag;
}

static void SetGuardButtonMode(bool flag) {
    as::Context::current()->done();
    g_BattleWork->m_AC->m_GuardButtonMode = flag;
}

static void SetCounterButtonMode(bool flag) {
    as::Context::current()->done();
    g_BattleWork->m_AC->m_CounterButtonMode = flag;
}

static s32 GetResult() {
    as::Context::current()->done();
    return g_BattleWork->m_AC->m_Result;
}

static s32 GetResultAC() {
    s32 value = g_BattleWork->m_AC->m_ResultAC;
    as::Context::current()->done();
    return value;
}

static void SetResultAC(s32 result) {
    g_BattleWork->m_AC->m_ResultAC = result;
    as::Context::current()->done();
}

static void ResetResultAC() {
    g_BattleWork->m_AC->m_ResultAC = 0;
    as::Context::current()->done();
}

static s32 GetResultACDefence() {
    s32 value = g_BattleWork->m_AC->m_ResultACDefence;
    as::Context::current()->done();
    return value;
}

static s32 GetResultCountAC() {
    s32 value = g_BattleWork->m_AC->m_ResultCountAC;
    as::Context::current()->done();
    return value;
}

static s32 GetAttackAC() {
    s32 value = g_BattleWork->m_AC->m_AttackAC;
    as::Context::current()->done();
    return value;
}

static void SetAttackAC(s32 kind) {
    g_BattleWork->m_AC->m_AttackAC = kind;
    as::Context::current()->done();
}

static void ResetAttackAC() {
    g_BattleWork->m_AC->m_AttackAC = 0;
    as::Context::current()->done();
}

static void SetParam(s32 index, s32 param) {
    g_BattleWork->m_AC->m_Params[index] = param;
    as::Context::current()->done();
}

static void SetFlag(s32 flg) {
    g_BattleWork->m_AC->m_Flag = flg;
    as::Context::current()->done();
}

static void SetGaugeParam(s32 p0, s32 p1, s32 p2, s32 p3) {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_GaugeParams[0] = p0;
    ac->m_GaugeParams[1] = p1;
    ac->m_GaugeParams[2] = p2;
    ac->m_GaugeParams[3] = p3;
    as::Context::current()->done();
}

static s32 GetParam(s32 index) {
    s32 param = g_BattleWork->m_AC->m_Params[index];
    as::Context::current()->done();
    return param;
}

static s32 GetOutputParam(s32 index) {
    s32 param = g_BattleWork->m_AC->m_OutputParams[index];
    as::Context::current()->done();
    return param;
}

static void SetOutputParam(s32 index, s32 param) {
    g_BattleWork->m_AC->m_OutputParams[index] = param;
    as::Context::current()->done();
}

static bool CheckEnableTatujin() {
    as::Context::current()->done();
    return false;
}

static void OnSuccesStatus() {
    g_BattleWork->m_AC->m_Result = AC_RESULT_SUCCESS;
    as::Context::current()->done();
}

static void OnMissStatus() {
    g_BattleWork->m_AC->m_Result = AC_RESULT_MISS;
    as::Context::current()->done();
}

static void DispOn() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        ac->m_DispFlags &= ~AC_DISP_FLAG_OFF;
    }
    as::Context::current()->done();
}

static void DispOff() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        ac->m_DispFlags |= AC_DISP_FLAG_OFF;
    }
    as::Context::current()->done();
}

static void ResetResultACDefence() {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_ResultACDefence = 0;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
    as::Context::current()->done();
}

// The value of SetParamAll's parameters that leave the parameter as it is.
static const s32 PARAM_KEEP = -250000000;

static void SetParamAll(s32 p0, s32 p1, s32 p2, s32 p3, s32 p4, s32 p5, s32 p6, s32 p7, s32 p8, s32 p9) {
    ACWork* ac = g_BattleWork->m_AC;
    if (p0 != PARAM_KEEP) {
        ac->m_Params[0] = p0;
    }
    if (p1 != PARAM_KEEP) {
        ac->m_Params[1] = p1;
    }
    if (p2 != PARAM_KEEP) {
        ac->m_Params[2] = p2;
    }
    if (p3 != PARAM_KEEP) {
        ac->m_Params[3] = p3;
    }
    if (p4 != PARAM_KEEP) {
        ac->m_Params[4] = p4;
    }
    if (p5 != PARAM_KEEP) {
        ac->m_Params[5] = p5;
    }
    if (p6 != PARAM_KEEP) {
        ac->m_Params[6] = p6;
    }
    if (p7 != PARAM_KEEP) {
        ac->m_Params[7] = p7;
    }
    if (p8 != PARAM_KEEP) {
        ac->m_Params[8] = p8;
    }
    if (p9 != PARAM_KEEP) {
        ac->m_Params[9] = p9;
    }
    as::Context::current()->done();
}

static void TargetPosition(f32 x, f32 y, f32 z) {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_TargetPositionSet = true;
    ac->m_TargetPositionCount = 1;
    ac->m_TargetPositions[0] = math::Vec4(x, y, z, 0.0f);
    as::Context::current()->done();
}

static void TargetPosition(s32 no, f32 x, f32 y, f32 z) {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_TargetPositions[no] = math::Vec4(x, y, z, 0.0f);
    ac->m_TargetPositionSet = true;
    ac->m_TargetPositionCount = no + 1;
    as::Context::current()->done();
}

static void OverrideDefenseCommand(s32 result, s32 key) {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_ResultACDefence = result;
    ac->m_GuardInputCount = 0;
    ac->m_GuardInputTime = 0;
    memset(&ac->m_GuardInput, 0, sizeof(ac->m_GuardInput));
    ac->m_GuardInput.m_OverrideKey = key;
    as::Context::current()->done();
}

// Not matched: the registers differ (the original shifts a bit table by the zero-extended type).
static void ACHelpSetDispType(s32 type) {
    if (g_ACHelpDisp.m_State != type) {
        switch (type) {
        case 0:
        case 2:
        case 4:
        case 5:
        case 6:
            g_ACHelpDisp.m_Closing = true;
            break;
        default:
            g_ACHelpDisp.m_Closing = false;
            break;
        }
        g_ACHelpDisp.m_Speed = 10.0f;
        g_ACHelpDisp.m_State = type;
    }
    as::Context::current()->done();
}

static void Start(bool help) {
    ACWork* ac = g_BattleWork->m_AC;
    ac->m_Timer = 100;
    if (help && ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT) &&
        g_ACHelpDisp.m_State != ACHELP_STATE_SHOWN) {
        g_ACHelpDisp.m_Closing = false;
        g_ACHelpDisp.m_State = ACHELP_STATE_SHOWN;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    as::Context::current()->done();
}

static void Stop() {
    ACWork* ac = g_BattleWork->m_AC;
    if (ac->m_StopFunc != nullptr) {
        ac->m_StopFunc();
    }
    if (g_ACHelpDisp.m_State != ACHELP_STATE_STOPPED) {
        g_ACHelpDisp.m_Closing = false;
        g_ACHelpDisp.m_State = ACHELP_STATE_STOPPED;
        g_ACHelpDisp.m_Speed = 10.0f;
    }
    as::Context::current()->done();
}

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void ExtentionGuard(s32);
__attribute__((visibility("hidden"))) void SetDifficulty(s32, s32);
__attribute__((visibility("hidden"))) void SuccessEffect(s32, f32, f32, f32);
__attribute__((visibility("hidden"))) void InputSuccessEffect(s32);
__attribute__((visibility("hidden"))) s32 TimingGetSuccessFrame();
__attribute__((visibility("hidden"))) s32 TimingGetDispFrameOffset();
__attribute__((visibility("hidden"))) s32 TimingGetStampFrame();
__attribute__((visibility("hidden"))) f32 GetGuardSuccessFrame();
__attribute__((visibility("hidden"))) f32 GetCounterSuccessFrame();
__attribute__((visibility("hidden"))) void HelpSet(const as::string&);
__attribute__((visibility("hidden"))) void HelpClear();
__attribute__((visibility("hidden"))) void Setup(s32, s32, s32, f32, const as::string&);
__attribute__((visibility("hidden"))) void Result();
__attribute__((visibility("hidden"))) void ResultDefence(s32, const as::string&);
__attribute__((visibility("hidden"))) s32 GetResultPrizeLv(s32, s32);
__attribute__((visibility("hidden"))) void ACHelpSetHelp(const as::string&);
__attribute__((visibility("hidden"))) void SetupUI(s32);
__attribute__((visibility("hidden"))) void UnsetUI(s32);
__attribute__((visibility("hidden"))) void AutoUnsetUI(s32);
__attribute__((visibility("hidden"))) void WaitReadyUI(s32);

static as::RegisterNamespace s_Namespace("btl::ac");
static as::RegisterGlobalProperty s_ACCOMMONFLAG_AC_END_READY("btl::ac", "as_s32 ACCOMMONFLAG_AC_END_READY", &wld::btl::ac::ACCOMMONFLAG_AC_END_READY);
static as::RegisterGlobalProperty s_ACCOMMONFLAG_AC_DISP_OFF("btl::ac", "as_s32 ACCOMMONFLAG_AC_DISP_OFF", &wld::btl::ac::ACCOMMONFLAG_AC_DISP_OFF);
static as::RegisterGlobalProperty s_ACSTATUS_WAIT("btl::ac", "as_s32 ACSTATUS_WAIT", &wld::btl::ac::ACSTATUS_WAIT);
static as::RegisterGlobalProperty s_ACSTATUS_SUCCESS("btl::ac", "as_s32 ACSTATUS_SUCCESS", &wld::btl::ac::ACSTATUS_SUCCESS);
static as::RegisterGlobalProperty s_ACRESULT_NONE("btl::ac", "const as_s32 ACRESULT_NONE", &wld::btl::ac::ACRESULT_NONE);
static as::RegisterGlobalProperty s_ACRESULT_FAILED_EARLY("btl::ac", "const as_s32 ACRESULT_FAILED_EARLY", &wld::btl::ac::ACRESULT_FAILED_EARLY);
static as::RegisterGlobalProperty s_ACRESULT_FAILED_LATE("btl::ac", "const as_s32 ACRESULT_FAILED_LATE", &wld::btl::ac::ACRESULT_FAILED_LATE);
static as::RegisterGlobalProperty s_ACRESULT_SUCCESS("btl::ac", "const as_s32 ACRESULT_SUCCESS", &wld::btl::ac::ACRESULT_SUCCESS);
static as::RegisterGlobalProperty s_ACRESULT_PERFECT("btl::ac", "const as_s32 ACRESULT_PERFECT", &wld::btl::ac::ACRESULT_PERFECT);
static as::RegisterGlobalProperty s_ACRESULT_MISS("btl::ac", "const as_s32 ACRESULT_MISS", &wld::btl::ac::ACRESULT_MISS);
static as::RegisterGlobalProperty s_BTL_PRIZELV_QUARTER_NICE("btl::ac", "const as_s32 BTL_PRIZELV_QUARTER_NICE", &wld::btl::ac::BTL_PRIZELV_QUARTER_NICE);
static as::RegisterGlobalProperty s_BTL_PRIZELV_HALF_NICE("btl::ac", "const as_s32 BTL_PRIZELV_HALF_NICE", &wld::btl::ac::BTL_PRIZELV_HALF_NICE);
static as::RegisterGlobalProperty s_BTL_PRIZELV_NICE("btl::ac", "const as_s32 BTL_PRIZELV_NICE", &wld::btl::ac::BTL_PRIZELV_NICE);
static as::RegisterGlobalProperty s_BTL_PRIZELV_GOOD("btl::ac", "const as_s32 BTL_PRIZELV_GOOD", &wld::btl::ac::BTL_PRIZELV_GOOD);
static as::RegisterGlobalProperty s_BTL_PRIZELV_GREAT("btl::ac", "const as_s32 BTL_PRIZELV_GREAT", &wld::btl::ac::BTL_PRIZELV_GREAT);
static as::RegisterGlobalProperty s_BTL_PRIZELV_WONDERFUL("btl::ac", "const as_s32 BTL_PRIZELV_WONDERFUL", &wld::btl::ac::BTL_PRIZELV_WONDERFUL);
static as::RegisterGlobalProperty s_BTL_PRIZELV_EXCELLENT("btl::ac", "const as_s32 BTL_PRIZELV_EXCELLENT", &wld::btl::ac::BTL_PRIZELV_EXCELLENT);
static as::RegisterGlobalProperty s_BTL_PRIZELV_GUARD("btl::ac", "const as_s32 BTL_PRIZELV_GUARD", &wld::btl::ac::BTL_PRIZELV_GUARD);
static as::RegisterGlobalProperty s_BTL_PRIZELV_ACROBAT("btl::ac", "const as_s32 BTL_PRIZELV_ACROBAT", &wld::btl::ac::BTL_PRIZELV_ACROBAT);
static as::RegisterGlobalProperty s_ACATTACK_NONE("btl::ac", "const as_s32 ACATTACK_NONE", &wld::btl::ac::ACATTACK_NONE);
static as::RegisterGlobalProperty s_ACATTACK_JUMP("btl::ac", "const as_s32 ACATTACK_JUMP", &wld::btl::ac::ACATTACK_JUMP);
static as::RegisterGlobalProperty s_ACATTACK_JABARA_JUMP("btl::ac", "const as_s32 ACATTACK_JABARA_JUMP", &wld::btl::ac::ACATTACK_JABARA_JUMP);
static as::RegisterGlobalProperty s_ACATTACK_GATSUN_JUMP("btl::ac", "const as_s32 ACATTACK_GATSUN_JUMP", &wld::btl::ac::ACATTACK_GATSUN_JUMP);
static as::RegisterGlobalProperty s_ACATTACK_KURURIN_JUMP("btl::ac", "const as_s32 ACATTACK_KURURIN_JUMP", &wld::btl::ac::ACATTACK_KURURIN_JUMP);
static as::RegisterGlobalProperty s_ACATTACK_RENZOKU_JUMP("btl::ac", "const as_s32 ACATTACK_RENZOKU_JUMP", &wld::btl::ac::ACATTACK_RENZOKU_JUMP);
static as::RegisterGlobalProperty s_ACATTACK_TUGITUGI_JUMP("btl::ac", "const as_s32 ACATTACK_TUGITUGI_JUMP", &wld::btl::ac::ACATTACK_TUGITUGI_JUMP);
static as::RegisterGlobalProperty s_ACATTACK_TATUMAKI_JUMP_1ST("btl::ac", "const as_s32 ACATTACK_TATUMAKI_JUMP_1ST", &wld::btl::ac::ACATTACK_TATUMAKI_JUMP_1ST);
static as::RegisterGlobalProperty s_ACATTACK_TATUMAKI_JUMP_2ND("btl::ac", "const as_s32 ACATTACK_TATUMAKI_JUMP_2ND", &wld::btl::ac::ACATTACK_TATUMAKI_JUMP_2ND);
static as::RegisterGlobalProperty s_ACATTACK_ZUTUKI_JUMP("btl::ac", "const as_s32 ACATTACK_ZUTUKI_JUMP", &wld::btl::ac::ACATTACK_ZUTUKI_JUMP);
static as::RegisterGlobalProperty s_ACATTACK_CHEER_KISS("btl::ac", "const as_s32 ACATTACK_CHEER_KISS", &wld::btl::ac::ACATTACK_CHEER_KISS);
static as::RegisterGlobalProperty s_ACATTACK_KOURA_GUARD("btl::ac", "const as_s32 ACATTACK_KOURA_GUARD", &wld::btl::ac::ACATTACK_KOURA_GUARD);
static as::RegisterGlobalProperty s_ACATTACK_TURANUKI_KOURA("btl::ac", "const as_s32 ACATTACK_TURANUKI_KOURA", &wld::btl::ac::ACATTACK_TURANUKI_KOURA);
static as::RegisterGlobalProperty s_ACATTACK_MUCHIMUCHI_PRESS("btl::ac", "const as_s32 ACATTACK_MUCHIMUCHI_PRESS", &wld::btl::ac::ACATTACK_MUCHIMUCHI_PRESS);
static as::RegisterGlobalProperty s_ACATTACK_BREATH_GO_AWAY("btl::ac", "const as_s32 ACATTACK_BREATH_GO_AWAY", &wld::btl::ac::ACATTACK_BREATH_GO_AWAY);
static as::RegisterGlobalProperty s_ACATTACK_SEXY_KISS("btl::ac", "const as_s32 ACATTACK_SEXY_KISS", &wld::btl::ac::ACATTACK_SEXY_KISS);
static as::RegisterGlobalProperty s_ACATTACK_HIP_DROP("btl::ac", "const as_s32 ACATTACK_HIP_DROP", &wld::btl::ac::ACATTACK_HIP_DROP);
static as::RegisterGlobalProperty s_ACATTACK_TAIGUN_YOSHI("btl::ac", "const as_s32 ACATTACK_TAIGUN_YOSHI", &wld::btl::ac::ACATTACK_TAIGUN_YOSHI);
static as::RegisterGlobalProperty s_ACATTACK_SHADOW_HIDE("btl::ac", "const as_s32 ACATTACK_SHADOW_HIDE", &wld::btl::ac::ACATTACK_SHADOW_HIDE);
static as::RegisterGlobalProperty s_ACATTACK_MAGIC_FIRE("btl::ac", "const as_s32 ACATTACK_MAGIC_FIRE", &wld::btl::ac::ACATTACK_MAGIC_FIRE);
static as::RegisterGlobalProperty s_ACATTACK_TIMER_BOMB("btl::ac", "const as_s32 ACATTACK_TIMER_BOMB", &wld::btl::ac::ACATTACK_TIMER_BOMB);
static as::RegisterGlobalProperty s_ACATTACK_SUPER_BOMB("btl::ac", "const as_s32 ACATTACK_SUPER_BOMB", &wld::btl::ac::ACATTACK_SUPER_BOMB);
static as::RegisterGlobalProperty s_ACATTACK_LOVE_BINTA("btl::ac", "const as_s32 ACATTACK_LOVE_BINTA", &wld::btl::ac::ACATTACK_LOVE_BINTA);
static as::RegisterGlobalProperty s_ACATTACK_CONFUSION("btl::ac", "const as_s32 ACATTACK_CONFUSION", &wld::btl::ac::ACATTACK_CONFUSION);
static as::RegisterGlobalProperty s_ACATTACK_WOMAN_KISS("btl::ac", "const as_s32 ACATTACK_WOMAN_KISS", &wld::btl::ac::ACATTACK_WOMAN_KISS);
static as::RegisterGlobalProperty s_ACATTACK_MINIMINI_TAMAGO("btl::ac", "const as_s32 ACATTACK_MINIMINI_TAMAGO", &wld::btl::ac::ACATTACK_MINIMINI_TAMAGO);
static as::RegisterGlobalProperty s_ACATTACK_YOKEYOKE_SMOKE("btl::ac", "const as_s32 ACATTACK_YOKEYOKE_SMOKE", &wld::btl::ac::ACATTACK_YOKEYOKE_SMOKE);
static as::RegisterGlobalProperty s_ACATTACK_SHADOW_PUNCH("btl::ac", "const as_s32 ACATTACK_SHADOW_PUNCH", &wld::btl::ac::ACATTACK_SHADOW_PUNCH);
static as::RegisterGlobalProperty s_ACATTACK_TOUCH_BOMB("btl::ac", "const as_s32 ACATTACK_TOUCH_BOMB", &wld::btl::ac::ACATTACK_TOUCH_BOMB);
static as::RegisterGlobalProperty s_ACATTACK_SAC_GENKI("btl::ac", "const as_s32 ACATTACK_SAC_GENKI", &wld::btl::ac::ACATTACK_SAC_GENKI);
static as::RegisterGlobalProperty s_ACATTACK_SAC_DEKA("btl::ac", "const as_s32 ACATTACK_SAC_DEKA", &wld::btl::ac::ACATTACK_SAC_DEKA);
static as::RegisterGlobalProperty s_ACATTACK_SAC_TIME_STOP("btl::ac", "const as_s32 ACATTACK_SAC_TIME_STOP", &wld::btl::ac::ACATTACK_SAC_TIME_STOP);
static as::RegisterGlobalProperty s_ACATTACK_SAC_MUKI_BODY("btl::ac", "const as_s32 ACATTACK_SAC_MUKI_BODY", &wld::btl::ac::ACATTACK_SAC_MUKI_BODY);
static as::RegisterGlobalProperty s_ACATTACK_SAC_KAKONDE_PON("btl::ac", "const as_s32 ACATTACK_SAC_KAKONDE_PON", &wld::btl::ac::ACATTACK_SAC_KAKONDE_PON);
static as::RegisterGlobalProperty s_ACATTACK_SAC_SUPER_GENKI("btl::ac", "const as_s32 ACATTACK_SAC_SUPER_GENKI", &wld::btl::ac::ACATTACK_SAC_SUPER_GENKI);
static as::RegisterGlobalProperty s_ACATTACK_SAC_ICHIGEKI_KORORI("btl::ac", "const as_s32 ACATTACK_SAC_ICHIGEKI_KORORI", &wld::btl::ac::ACATTACK_SAC_ICHIGEKI_KORORI);
static as::RegisterGlobalProperty s_ACATTACK_SAC_ZUBA_STAR("btl::ac", "const as_s32 ACATTACK_SAC_ZUBA_STAR", &wld::btl::ac::ACATTACK_SAC_ZUBA_STAR);
static as::RegisterGlobalProperty s_DFACRESULT_FAILED("btl::ac", "const as_s32 DFACRESULT_FAILED", &wld::btl::ac::DFACRESULT_FAILED);
static as::RegisterGlobalProperty s_DFACRESULT_FAILED_EARLY("btl::ac", "const as_s32 DFACRESULT_FAILED_EARLY", &wld::btl::ac::DFACRESULT_FAILED_EARLY);
static as::RegisterGlobalProperty s_DFACRESULT_FAILED_LATE("btl::ac", "const as_s32 DFACRESULT_FAILED_LATE", &wld::btl::ac::DFACRESULT_FAILED_LATE);
static as::RegisterGlobalProperty s_DFACRESULT_FAILED_MAX("btl::ac", "const as_s32 DFACRESULT_FAILED_MAX", &wld::btl::ac::DFACRESULT_FAILED_MAX);
static as::RegisterGlobalProperty s_DFACRESULT_SUCCESS("btl::ac", "const as_s32 DFACRESULT_SUCCESS", &wld::btl::ac::DFACRESULT_SUCCESS);
static as::RegisterGlobalProperty s_DFACRESULT_COUNTER("btl::ac", "const as_s32 DFACRESULT_COUNTER", &wld::btl::ac::DFACRESULT_COUNTER);
static as::RegisterGlobalProperty s_ACTYPE_NULL("btl::ac", "const as_s32 ACTYPE_NULL", &wld::btl::ac::ACTYPE_NULL);
static as::RegisterGlobalProperty s_ACTYPE_TIMING_A("btl::ac", "const as_s32 ACTYPE_TIMING_A", &wld::btl::ac::ACTYPE_TIMING_A);
static as::RegisterGlobalProperty s_ACTYPE_TIMING_WIDE("btl::ac", "const as_s32 ACTYPE_TIMING_WIDE", &wld::btl::ac::ACTYPE_TIMING_WIDE);
static as::RegisterGlobalProperty s_ACTYPE_STICK_KEEP_LEFT("btl::ac", "const as_s32 ACTYPE_STICK_KEEP_LEFT", &wld::btl::ac::ACTYPE_STICK_KEEP_LEFT);
static as::RegisterGlobalProperty s_ACTYPE_REPEATEDLY("btl::ac", "const as_s32 ACTYPE_REPEATEDLY", &wld::btl::ac::ACTYPE_REPEATEDLY);
static as::RegisterGlobalProperty s_ACTYPE_REPEATEDLY_LV("btl::ac", "const as_s32 ACTYPE_REPEATEDLY_LV", &wld::btl::ac::ACTYPE_REPEATEDLY_LV);
static as::RegisterGlobalProperty s_ACTYPE_GAUGE_TIMING("btl::ac", "const as_s32 ACTYPE_GAUGE_TIMING", &wld::btl::ac::ACTYPE_GAUGE_TIMING);
static as::RegisterGlobalProperty s_ACTYPE_GAUGE_TIMING2("btl::ac", "const as_s32 ACTYPE_GAUGE_TIMING2", &wld::btl::ac::ACTYPE_GAUGE_TIMING2);
static as::RegisterGlobalProperty s_ACTYPE_PENDULUM_CRANE_TIMING("btl::ac", "const as_s32 ACTYPE_PENDULUM_CRANE_TIMING", &wld::btl::ac::ACTYPE_PENDULUM_CRANE_TIMING);
static as::RegisterGlobalProperty s_ACTYPE_AIR_GAUGE("btl::ac", "const as_s32 ACTYPE_AIR_GAUGE", &wld::btl::ac::ACTYPE_AIR_GAUGE);
static as::RegisterGlobalProperty s_ACTYPE_BUTTON_DOWN("btl::ac", "const as_s32 ACTYPE_BUTTON_DOWN", &wld::btl::ac::ACTYPE_BUTTON_DOWN);
static as::RegisterGlobalProperty s_ACTYPE_POWER_GAUGE("btl::ac", "const as_s32 ACTYPE_POWER_GAUGE", &wld::btl::ac::ACTYPE_POWER_GAUGE);
static as::RegisterGlobalProperty s_ACTYPE_POWER_GAUGE_LV2("btl::ac", "const as_s32 ACTYPE_POWER_GAUGE_LV2", &wld::btl::ac::ACTYPE_POWER_GAUGE_LV2);
static as::RegisterGlobalProperty s_ACTYPE_SIGNAL_TIMING("btl::ac", "const as_s32 ACTYPE_SIGNAL_TIMING", &wld::btl::ac::ACTYPE_SIGNAL_TIMING);
static as::RegisterGlobalProperty s_ACTYPE_SHOT("btl::ac", "const as_s32 ACTYPE_SHOT", &wld::btl::ac::ACTYPE_SHOT);
static as::RegisterGlobalProperty s_ACTYPE_SHOT_TARGET("btl::ac", "const as_s32 ACTYPE_SHOT_TARGET", &wld::btl::ac::ACTYPE_SHOT_TARGET);
static as::RegisterGlobalProperty s_ACTYPE_MONOSIRI_TARGET("btl::ac", "const as_s32 ACTYPE_MONOSIRI_TARGET", &wld::btl::ac::ACTYPE_MONOSIRI_TARGET);
static as::RegisterGlobalProperty s_ACTYPE_GUARD("btl::ac", "const as_s32 ACTYPE_GUARD", &wld::btl::ac::ACTYPE_GUARD);
static as::RegisterGlobalProperty s_ACTYPE_BAKUGAME("btl::ac", "const as_s32 ACTYPE_BAKUGAME", &wld::btl::ac::ACTYPE_BAKUGAME);
static as::RegisterGlobalProperty s_ACTYPE_DEKA("btl::ac", "const as_s32 ACTYPE_DEKA", &wld::btl::ac::ACTYPE_DEKA);
static as::RegisterGlobalProperty s_ACTYPE_GENKI("btl::ac", "const as_s32 ACTYPE_GENKI", &wld::btl::ac::ACTYPE_GENKI);
static as::RegisterGlobalProperty s_ACTYPE_MUKI("btl::ac", "const as_s32 ACTYPE_MUKI", &wld::btl::ac::ACTYPE_MUKI);
static as::RegisterGlobalProperty s_ACTYPE_SCISSOR("btl::ac", "const as_s32 ACTYPE_SCISSOR", &wld::btl::ac::ACTYPE_SCISSOR);
static as::RegisterGlobalProperty s_ACTYPE_SUKI("btl::ac", "const as_s32 ACTYPE_SUKI", &wld::btl::ac::ACTYPE_SUKI);
static as::RegisterGlobalProperty s_ACTYPE_ZUBASTAR("btl::ac", "const as_s32 ACTYPE_ZUBASTAR", &wld::btl::ac::ACTYPE_ZUBASTAR);
static as::RegisterGlobalProperty s_ACTYPE_MONOSIRI_VIEW("btl::ac", "const as_s32 ACTYPE_MONOSIRI_VIEW", &wld::btl::ac::ACTYPE_MONOSIRI_VIEW);
static as::RegisterGlobalProperty s_ACPROPERTY_CONFUSE_ACT("btl::ac", "as_s32 ACPROPERTY_CONFUSE_ACT", &wld::btl::ac::ACPROPERTY_CONFUSE_ACT);
static as::RegisterGlobalProperty s_ACPROPERTY_CONFUSE_ACT_WAIT("btl::ac", "as_s32 ACPROPERTY_CONFUSE_ACT_WAIT", &wld::btl::ac::ACPROPERTY_CONFUSE_ACT_WAIT);
static as::RegisterGlobalProperty s_AC_TIMING_FLAG_PUSH_TRG("btl::ac", "as_s32 AC_TIMING_FLAG_PUSH_TRG", &wld::btl::ac::AC_TIMING_FLAG_PUSH_TRG);
static as::RegisterGlobalProperty s_AC_TIMING_FLAG_TIMING_VARIABLE("btl::ac", "as_s32 AC_TIMING_FLAG_TIMING_VARIABLE", &wld::btl::ac::AC_TIMING_FLAG_TIMING_VARIABLE);
static as::RegisterGlobalProperty s_AC_TIMING_FLAG_PUSH_PRETRG("btl::ac", "as_s32 AC_TIMING_FLAG_PUSH_PRETRG", &wld::btl::ac::AC_TIMING_FLAG_PUSH_PRETRG);
static as::RegisterGlobalProperty s_AC_TIMING_FLAG_PUSH_END("btl::ac", "as_s32 AC_TIMING_FLAG_PUSH_END", &wld::btl::ac::AC_TIMING_FLAG_PUSH_END);
static as::RegisterGlobalProperty s_ACFLAG_GAUGETIMING_POINTCURSOR_LOOP("btl::ac", "as_s32 ACFLAG_GAUGETIMING_POINTCURSOR_LOOP", &wld::btl::ac::ACFLAG_GAUGETIMING_POINTCURSOR_LOOP);
static as::RegisterGlobalProperty s_ACFLAG_GAUGETIMING_ENABLE_LOOP_WAIT_30COUNT("btl::ac", "as_s32 ACFLAG_GAUGETIMING_ENABLE_LOOP_WAIT_30COUNT", &wld::btl::ac::ACFLAG_GAUGETIMING_ENABLE_LOOP_WAIT_30COUNT);
static as::RegisterGlobalProperty s_ACFLAG_GAUGETIMING_ENABLE_LOOP_WAIT_15COUNT("btl::ac", "as_s32 ACFLAG_GAUGETIMING_ENABLE_LOOP_WAIT_15COUNT", &wld::btl::ac::ACFLAG_GAUGETIMING_ENABLE_LOOP_WAIT_15COUNT);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_MARIORUNICON_DISP("btl::ac", "as_s32 ACFLAG_REPEATEDLY_MARIORUNICON_DISP", &wld::btl::ac::ACFLAG_REPEATEDLY_MARIORUNICON_DISP);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_GAUGE_SOLID_COLOR("btl::ac", "as_s32 ACFLAG_REPEATEDLY_GAUGE_SOLID_COLOR", &wld::btl::ac::ACFLAG_REPEATEDLY_GAUGE_SOLID_COLOR);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_LV_NO_100_PLUS("btl::ac", "as_s32 ACFLAG_REPEATEDLY_LV_NO_100_PLUS", &wld::btl::ac::ACFLAG_REPEATEDLY_LV_NO_100_PLUS);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_LV_DISP_OK_MARK("btl::ac", "as_s32 ACFLAG_REPEATEDLY_LV_DISP_OK_MARK", &wld::btl::ac::ACFLAG_REPEATEDLY_LV_DISP_OK_MARK);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_LV_DISP_SUCCESS_LV("btl::ac", "as_s32 ACFLAG_REPEATEDLY_LV_DISP_SUCCESS_LV", &wld::btl::ac::ACFLAG_REPEATEDLY_LV_DISP_SUCCESS_LV);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_LV_GAUGE_SPEED_UP("btl::ac", "as_s32 ACFLAG_REPEATEDLY_LV_GAUGE_SPEED_UP", &wld::btl::ac::ACFLAG_REPEATEDLY_LV_GAUGE_SPEED_UP);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_LV_GAUGE_SPEED_MAX("btl::ac", "as_s32 ACFLAG_REPEATEDLY_LV_GAUGE_SPEED_MAX", &wld::btl::ac::ACFLAG_REPEATEDLY_LV_GAUGE_SPEED_MAX);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_LV_AC100_PENALTY("btl::ac", "as_s32 ACFLAG_REPEATEDLY_LV_AC100_PENALTY", &wld::btl::ac::ACFLAG_REPEATEDLY_LV_AC100_PENALTY);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_LV_BUTTONTYPE_NOWKEY("btl::ac", "as_s32 ACFLAG_REPEATEDLY_LV_BUTTONTYPE_NOWKEY", &wld::btl::ac::ACFLAG_REPEATEDLY_LV_BUTTONTYPE_NOWKEY);
static as::RegisterGlobalProperty s_ACFLAG_REPEATEDLY_LV_NOBUTTON_LV_1("btl::ac", "as_s32 ACFLAG_REPEATEDLY_LV_NOBUTTON_LV_1", &wld::btl::ac::ACFLAG_REPEATEDLY_LV_NOBUTTON_LV_1);
static as::RegisterGlobalProperty s_ACFLAG_STICKKEEPLEFT_CUT_WIDTH("btl::ac", "as_s32 ACFLAG_STICKKEEPLEFT_CUT_WIDTH", &wld::btl::ac::ACFLAG_STICKKEEPLEFT_CUT_WIDTH);
static as::RegisterGlobalProperty s_ACFLAG_STICKKEEPLEFT_LECTURE_SUCCESS("btl::ac", "as_s32 ACFLAG_STICKKEEPLEFT_LECTURE_SUCCESS", &wld::btl::ac::ACFLAG_STICKKEEPLEFT_LECTURE_SUCCESS);
static as::RegisterGlobalProperty s_ACFLAG_SIGNALTIMING_BUTTON_SIGNAL("btl::ac", "as_s32 ACFLAG_SIGNALTIMING_BUTTON_SIGNAL", &wld::btl::ac::ACFLAG_SIGNALTIMING_BUTTON_SIGNAL);
static as::RegisterGlobalProperty s_ACFLAG_SIGNALTIMING_BUTTON_DISP_OKTIMINGAFTER("btl::ac", "as_s32 ACFLAG_SIGNALTIMING_BUTTON_DISP_OKTIMINGAFTER", &wld::btl::ac::ACFLAG_SIGNALTIMING_BUTTON_DISP_OKTIMINGAFTER);
static as::RegisterGlobalProperty s_ACFLAG_SIGNALTIMING_NO_DISP_SUCCESS_COUNT("btl::ac", "as_s32 ACFLAG_SIGNALTIMING_NO_DISP_SUCCESS_COUNT", &wld::btl::ac::ACFLAG_SIGNALTIMING_NO_DISP_SUCCESS_COUNT);
static as::RegisterGlobalProperty s_ACFLAG_SIGNALTIMING_SUCCESS_COUNT_SIZE_LARGE("btl::ac", "as_s32 ACFLAG_SIGNALTIMING_SUCCESS_COUNT_SIZE_LARGE", &wld::btl::ac::ACFLAG_SIGNALTIMING_SUCCESS_COUNT_SIZE_LARGE);
static as::RegisterGlobalProperty s_ACFLAG_SIGNALTIMING_SUCCESS_QUICK_END("btl::ac", "as_s32 ACFLAG_SIGNALTIMING_SUCCESS_QUICK_END", &wld::btl::ac::ACFLAG_SIGNALTIMING_SUCCESS_QUICK_END);
static as::RegisterGlobalProperty s_ACFLAG_ACPOWERGAUGE_GAUGE_GAIN_BUTTONDOWN_ONLY("btl::ac", "as_s32 ACFLAG_ACPOWERGAUGE_GAUGE_GAIN_BUTTONDOWN_ONLY", &wld::btl::ac::ACFLAG_ACPOWERGAUGE_GAUGE_GAIN_BUTTONDOWN_ONLY);
static as::RegisterGlobalProperty s_ACFLAG_ACPOWERGAUGE_GAUGE_NODISP_SUCCESS_AREA("btl::ac", "as_s32 ACFLAG_ACPOWERGAUGE_GAUGE_NODISP_SUCCESS_AREA", &wld::btl::ac::ACFLAG_ACPOWERGAUGE_GAUGE_NODISP_SUCCESS_AREA);
static as::RegisterGlobalProperty s_ACFLAG_ACPOWERGAUGE_GAUGE_DISP_SIGNAL("btl::ac", "as_s32 ACFLAG_ACPOWERGAUGE_GAUGE_DISP_SIGNAL", &wld::btl::ac::ACFLAG_ACPOWERGAUGE_GAUGE_DISP_SIGNAL);
static as::RegisterGlobalProperty s_ACFLAG_ACPOWERGAUGE_LAMP_TOUCH_GAUGE("btl::ac", "as_s32 ACFLAG_ACPOWERGAUGE_LAMP_TOUCH_GAUGE", &wld::btl::ac::ACFLAG_ACPOWERGAUGE_LAMP_TOUCH_GAUGE);
static as::RegisterGlobalProperty s_ACBTDWNTYPE_BUTTON_ALLTIMING("btl::ac", "as_s32 ACBTDWNTYPE_BUTTON_ALLTIMING", &wld::btl::ac::ACBTDWNTYPE_BUTTON_ALLTIMING);
static as::RegisterGlobalProperty s_ACBTDWNTYPE_BUTTON_SEQUENCE("btl::ac", "as_s32 ACBTDWNTYPE_BUTTON_SEQUENCE", &wld::btl::ac::ACBTDWNTYPE_BUTTON_SEQUENCE);
static as::RegisterGlobalProperty s_ACFLAG_SHOT_POWER_FIX("btl::ac", "as_s32 ACFLAG_SHOT_POWER_FIX", &wld::btl::ac::ACFLAG_SHOT_POWER_FIX);
static as::RegisterGlobalProperty s_ACFLAG_BUTTONDOWN_DISP_NEXTBUTTON_ONLY("btl::ac", "as_s32 ACFLAG_BUTTONDOWN_DISP_NEXTBUTTON_ONLY", &wld::btl::ac::ACFLAG_BUTTONDOWN_DISP_NEXTBUTTON_ONLY);
static as::RegisterGlobalProperty s_ACFLAG_BUTTONDOWN_SUCCESS_LINE_1("btl::ac", "as_s32 ACFLAG_BUTTONDOWN_SUCCESS_LINE_1", &wld::btl::ac::ACFLAG_BUTTONDOWN_SUCCESS_LINE_1);
static as::RegisterGlobalProperty s_ACFLAG_BUTTONDOWN_ABXY_SETREPEAT_ENABLE("btl::ac", "as_s32 ACFLAG_BUTTONDOWN_ABXY_SETREPEAT_ENABLE", &wld::btl::ac::ACFLAG_BUTTONDOWN_ABXY_SETREPEAT_ENABLE);
static as::RegisterGlobalProperty s_ACFLAG_TIMINGWIDE_QUICK_FADE_IN("btl::ac", "as_s32 ACFLAG_TIMINGWIDE_QUICK_FADE_IN", &wld::btl::ac::ACFLAG_TIMINGWIDE_QUICK_FADE_IN);
static as::RegisterGlobalProperty s_ACFLAG_TIMINGWIDE_SUCCESS_QUICK_FADE_OUT("btl::ac", "as_s32 ACFLAG_TIMINGWIDE_SUCCESS_QUICK_FADE_OUT", &wld::btl::ac::ACFLAG_TIMINGWIDE_SUCCESS_QUICK_FADE_OUT);
static as::RegisterGlobalProperty s_ACFLAG_TIMINGWIDE_FAILED_QUICK_FADE_OUT("btl::ac", "as_s32 ACFLAG_TIMINGWIDE_FAILED_QUICK_FADE_OUT", &wld::btl::ac::ACFLAG_TIMINGWIDE_FAILED_QUICK_FADE_OUT);
static as::RegisterGlobalProperty s_ACFLAG_TIMINGWIDE_NO_FADE_OUT("btl::ac", "as_s32 ACFLAG_TIMINGWIDE_NO_FADE_OUT", &wld::btl::ac::ACFLAG_TIMINGWIDE_NO_FADE_OUT);
static as::RegisterGlobalProperty s_ACFLAG_TIMINGWIDE_AFTER_BUTTON_DISP("btl::ac", "as_s32 ACFLAG_TIMINGWIDE_AFTER_BUTTON_DISP", &wld::btl::ac::ACFLAG_TIMINGWIDE_AFTER_BUTTON_DISP);
static as::RegisterGlobalProperty s_AC_TIMING_A_RESULT_TYPE_NONE("btl::ac", "const as_s32 AC_TIMING_A_RESULT_TYPE_NONE", &wld::btl::ac::AC_TIMING_A_RESULT_TYPE_NONE);
static as::RegisterGlobalProperty s_AC_TIMING_A_RESULT_TYPE_FAILED_EARLY("btl::ac", "const as_s32 AC_TIMING_A_RESULT_TYPE_FAILED_EARLY", &wld::btl::ac::AC_TIMING_A_RESULT_TYPE_FAILED_EARLY);
static as::RegisterGlobalProperty s_AC_TIMING_A_RESULT_TYPE_FAILED_LATE("btl::ac", "const as_s32 AC_TIMING_A_RESULT_TYPE_FAILED_LATE", &wld::btl::ac::AC_TIMING_A_RESULT_TYPE_FAILED_LATE);
static as::RegisterGlobalProperty s_AC_TIMING_A_RESULT_TYPE_SUCCESS("btl::ac", "const as_s32 AC_TIMING_A_RESULT_TYPE_SUCCESS", &wld::btl::ac::AC_TIMING_A_RESULT_TYPE_SUCCESS);
static as::RegisterGlobalProperty s_AC_STICKKEEPLEFT_RESULT_TYPE_NONE("btl::ac", "const as_s32 AC_STICKKEEPLEFT_RESULT_TYPE_NONE", &wld::btl::ac::AC_STICKKEEPLEFT_RESULT_TYPE_NONE);
static as::RegisterGlobalProperty s_AC_STICKKEEPLEFT_RESULT_TYPE_FAILED_EARLY("btl::ac", "const as_s32 AC_STICKKEEPLEFT_RESULT_TYPE_FAILED_EARLY", &wld::btl::ac::AC_STICKKEEPLEFT_RESULT_TYPE_FAILED_EARLY);
static as::RegisterGlobalProperty s_AC_STICKKEEPLEFT_RESULT_TYPE_FAILED_LATE("btl::ac", "const as_s32 AC_STICKKEEPLEFT_RESULT_TYPE_FAILED_LATE", &wld::btl::ac::AC_STICKKEEPLEFT_RESULT_TYPE_FAILED_LATE);
static as::RegisterGlobalProperty s_AC_STICKKEEPLEFT_RESULT_TYPE_SUCCESS("btl::ac", "const as_s32 AC_STICKKEEPLEFT_RESULT_TYPE_SUCCESS", &wld::btl::ac::AC_STICKKEEPLEFT_RESULT_TYPE_SUCCESS);
static as::RegisterGlobalProperty s_ACSIGNALTIMING_BUTTON_A("btl::ac", "const as_s32 ACSIGNALTIMING_BUTTON_A", &wld::btl::ac::ACSIGNALTIMING_BUTTON_A);
static as::RegisterGlobalProperty s_ACSIGNALTIMING_BUTTON_4DIR("btl::ac", "const as_s32 ACSIGNALTIMING_BUTTON_4DIR", &wld::btl::ac::ACSIGNALTIMING_BUTTON_4DIR);
static as::RegisterGlobalProperty s_ACSIGNALTIMING_BUTTON_RANDOM_ABXY("btl::ac", "const as_s32 ACSIGNALTIMING_BUTTON_RANDOM_ABXY", &wld::btl::ac::ACSIGNALTIMING_BUTTON_RANDOM_ABXY);
static as::RegisterGlobalProperty s_ACSIGNALTIMING_TIMINGTYPE_NORMAL("btl::ac", "const as_s32 ACSIGNALTIMING_TIMINGTYPE_NORMAL", &wld::btl::ac::ACSIGNALTIMING_TIMINGTYPE_NORMAL);
static as::RegisterGlobalProperty s_ACSIGNALTIMING_TIMINGTYPE_BUTTON("btl::ac", "const as_s32 ACSIGNALTIMING_TIMINGTYPE_BUTTON", &wld::btl::ac::ACSIGNALTIMING_TIMINGTYPE_BUTTON);
static as::RegisterGlobalProperty s_ACPOWERGAUGE_INPUTTYPE_LR_TRIGGER("btl::ac", "const as_s32 ACPOWERGAUGE_INPUTTYPE_LR_TRIGGER", &wld::btl::ac::ACPOWERGAUGE_INPUTTYPE_LR_TRIGGER);
static as::RegisterGlobalProperty s_ACPOWERGAUGE_INPUTTYPE_A_TRIGGER("btl::ac", "const as_s32 ACPOWERGAUGE_INPUTTYPE_A_TRIGGER", &wld::btl::ac::ACPOWERGAUGE_INPUTTYPE_A_TRIGGER);
static as::RegisterGlobalProperty s_ACPOWERGAUGE_INPUTTYPE_A_RELEASE("btl::ac", "const as_s32 ACPOWERGAUGE_INPUTTYPE_A_RELEASE", &wld::btl::ac::ACPOWERGAUGE_INPUTTYPE_A_RELEASE);
static as::RegisterGlobalProperty s_ACPOWERGAUGE_INPUTTYPE_R_RELEASE("btl::ac", "const as_s32 ACPOWERGAUGE_INPUTTYPE_R_RELEASE", &wld::btl::ac::ACPOWERGAUGE_INPUTTYPE_R_RELEASE);
static as::RegisterGlobalProperty s_ACAIRGAUGE_INPUTTYPE_LR_TRIGGER("btl::ac", "const as_s32 ACAIRGAUGE_INPUTTYPE_LR_TRIGGER", &wld::btl::ac::ACAIRGAUGE_INPUTTYPE_LR_TRIGGER);
static as::RegisterGlobalProperty s_ACAIRGAUGE_INPUTTYPE_A("btl::ac", "const as_s32 ACAIRGAUGE_INPUTTYPE_A", &wld::btl::ac::ACAIRGAUGE_INPUTTYPE_A);
static as::RegisterGlobalProperty s_ACPOWERGAUGELV2_INPUTTYPE_A("btl::ac", "const as_s32 ACPOWERGAUGELV2_INPUTTYPE_A", &wld::btl::ac::ACPOWERGAUGELV2_INPUTTYPE_A);
static as::RegisterGlobalProperty s_ACGAUGETIMING2_INPUTTYPE_A("btl::ac", "const as_s32 ACGAUGETIMING2_INPUTTYPE_A", &wld::btl::ac::ACGAUGETIMING2_INPUTTYPE_A);
static as::RegisterGlobalProperty s_ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE("btl::ac", "const as_s32 ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE", &wld::btl::ac::ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE);
static as::RegisterGlobalProperty s_ACTIMINGWIDE_INPUTTYPE_STICK_RIGHT_RELEASE("btl::ac", "const as_s32 ACTIMINGWIDE_INPUTTYPE_STICK_RIGHT_RELEASE", &wld::btl::ac::ACTIMINGWIDE_INPUTTYPE_STICK_RIGHT_RELEASE);
static as::RegisterGlobalProperty s_ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_TRIGGER("btl::ac", "const as_s32 ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_TRIGGER", &wld::btl::ac::ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_TRIGGER);
static as::RegisterGlobalProperty s_ACTIMINGWIDE_INPUTTYPE_STICK_RIGHT_RELEASE_TRIGGER("btl::ac", "const as_s32 ACTIMINGWIDE_INPUTTYPE_STICK_RIGHT_RELEASE_TRIGGER", &wld::btl::ac::ACTIMINGWIDE_INPUTTYPE_STICK_RIGHT_RELEASE_TRIGGER);
static as::RegisterGlobalProperty s_ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_INPUT_WAIT("btl::ac", "const as_s32 ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_INPUT_WAIT", &wld::btl::ac::ACTIMINGWIDE_INPUTTYPE_STICK_LEFT_RELEASE_INPUT_WAIT);
static as::RegisterGlobalProperty s_ACTIMINGWIDE_INPUTTYPE_A("btl::ac", "const as_s32 ACTIMINGWIDE_INPUTTYPE_A", &wld::btl::ac::ACTIMINGWIDE_INPUTTYPE_A);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_STICKKEEPLEFT_COUNT_START("btl::ac", "const as_s32 ACOUTPUTPARAM_STICKKEEPLEFT_COUNT_START", &wld::btl::ac::ACOUTPUTPARAM_STICKKEEPLEFT_COUNT_START);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_STICKKEEPLEFT_COUNT("btl::ac", "const as_s32 ACOUTPUTPARAM_STICKKEEPLEFT_COUNT", &wld::btl::ac::ACOUTPUTPARAM_STICKKEEPLEFT_COUNT);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_STICKKEEPLEFT_RESULT("btl::ac", "const as_s32 ACOUTPUTPARAM_STICKKEEPLEFT_RESULT", &wld::btl::ac::ACOUTPUTPARAM_STICKKEEPLEFT_RESULT);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_REPEATEDLY_LV_INPUT_START("btl::ac", "const as_s32 ACOUTPUTPARAM_REPEATEDLY_LV_INPUT_START", &wld::btl::ac::ACOUTPUTPARAM_REPEATEDLY_LV_INPUT_START);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_REPEATEDLY_LV_GAUGE_RATE("btl::ac", "const as_s32 ACOUTPUTPARAM_REPEATEDLY_LV_GAUGE_RATE", &wld::btl::ac::ACOUTPUTPARAM_REPEATEDLY_LV_GAUGE_RATE);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_REPEATEDLY_LV_POWER("btl::ac", "const as_s32 ACOUTPUTPARAM_REPEATEDLY_LV_POWER", &wld::btl::ac::ACOUTPUTPARAM_REPEATEDLY_LV_POWER);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_GAUGETIMING_GAUGE_RATE("btl::ac", "const as_s32 ACOUTPUTPARAM_GAUGETIMING_GAUGE_RATE", &wld::btl::ac::ACOUTPUTPARAM_GAUGETIMING_GAUGE_RATE);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_POWERGAUGE_INPUT_START("btl::ac", "const as_s32 ACOUTPUTPARAM_POWERGAUGE_INPUT_START", &wld::btl::ac::ACOUTPUTPARAM_POWERGAUGE_INPUT_START);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_AIRGAUGE_LV("btl::ac", "const as_s32 ACOUTPUTPARAM_AIRGAUGE_LV", &wld::btl::ac::ACOUTPUTPARAM_AIRGAUGE_LV);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_AIRGAUGE_ADJUST("btl::ac", "const as_s32 ACOUTPUTPARAM_AIRGAUGE_ADJUST", &wld::btl::ac::ACOUTPUTPARAM_AIRGAUGE_ADJUST);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE("btl::ac", "const as_s32 ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE", &wld::btl::ac::ACOUTPUTPARAM_AIRGAUGE_GAUGE_RATE);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_SHOT_TRIGGER("btl::ac", "const as_s32 ACOUTPUTPARAM_SHOT_TRIGGER", &wld::btl::ac::ACOUTPUTPARAM_SHOT_TRIGGER);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_SHOT_POWER("btl::ac", "const as_s32 ACOUTPUTPARAM_SHOT_POWER", &wld::btl::ac::ACOUTPUTPARAM_SHOT_POWER);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_SHOT_ANGLE("btl::ac", "const as_s32 ACOUTPUTPARAM_SHOT_ANGLE", &wld::btl::ac::ACOUTPUTPARAM_SHOT_ANGLE);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_SHOT_BOMB_SHOT_COUNT("btl::ac", "const as_s32 ACOUTPUTPARAM_SHOT_BOMB_SHOT_COUNT", &wld::btl::ac::ACOUTPUTPARAM_SHOT_BOMB_SHOT_COUNT);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_PENDULUMCRANETIMING_TIMING_DECIDE("btl::ac", "const as_s32 ACOUTPUTPARAM_PENDULUMCRANETIMING_TIMING_DECIDE", &wld::btl::ac::ACOUTPUTPARAM_PENDULUMCRANETIMING_TIMING_DECIDE);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_PENDULUMCRANETIMING_HP("btl::ac", "const as_s32 ACOUTPUTPARAM_PENDULUMCRANETIMING_HP", &wld::btl::ac::ACOUTPUTPARAM_PENDULUMCRANETIMING_HP);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_PENDULUMCRANETIMING_MIN_HP("btl::ac", "const as_s32 ACOUTPUTPARAM_PENDULUMCRANETIMING_MIN_HP", &wld::btl::ac::ACOUTPUTPARAM_PENDULUMCRANETIMING_MIN_HP);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_POWERGAUGELV2_LV("btl::ac", "const as_s32 ACOUTPUTPARAM_POWERGAUGELV2_LV", &wld::btl::ac::ACOUTPUTPARAM_POWERGAUGELV2_LV);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_SIGNALTIMING_SUCCESS_COUNT("btl::ac", "const as_s32 ACOUTPUTPARAM_SIGNALTIMING_SUCCESS_COUNT", &wld::btl::ac::ACOUTPUTPARAM_SIGNALTIMING_SUCCESS_COUNT);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_SIGNALTIMING_ANNOUNCE("btl::ac", "const as_s32 ACOUTPUTPARAM_SIGNALTIMING_ANNOUNCE", &wld::btl::ac::ACOUTPUTPARAM_SIGNALTIMING_ANNOUNCE);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_GAUGETIMING2_SUCCESS_COUNT("btl::ac", "const as_s32 ACOUTPUTPARAM_GAUGETIMING2_SUCCESS_COUNT", &wld::btl::ac::ACOUTPUTPARAM_GAUGETIMING2_SUCCESS_COUNT);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_GAUGETIMING2_DONE("btl::ac", "const as_s32 ACOUTPUTPARAM_GAUGETIMING2_DONE", &wld::btl::ac::ACOUTPUTPARAM_GAUGETIMING2_DONE);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON("btl::ac", "const as_s32 ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON", &wld::btl::ac::ACOUTPUTPARAM_BUTTON_DOWN_INPUT_BUTTON);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_TIMINGWIDE_RESULT("btl::ac", "const as_s32 ACOUTPUTPARAM_TIMINGWIDE_RESULT", &wld::btl::ac::ACOUTPUTPARAM_TIMINGWIDE_RESULT);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_TIMINGWIDE_RELEASE_BUTTON_INPUT("btl::ac", "const as_s32 ACOUTPUTPARAM_TIMINGWIDE_RELEASE_BUTTON_INPUT", &wld::btl::ac::ACOUTPUTPARAM_TIMINGWIDE_RELEASE_BUTTON_INPUT);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_TIMINGWIDE_OK_TIMING("btl::ac", "const as_s32 ACOUTPUTPARAM_TIMINGWIDE_OK_TIMING", &wld::btl::ac::ACOUTPUTPARAM_TIMINGWIDE_OK_TIMING);
static as::RegisterGlobalProperty s_ACOUTPUTPARAM_TIMING_A_RESULT("btl::ac", "const as_s32 ACOUTPUTPARAM_TIMING_A_RESULT", &wld::btl::ac::ACOUTPUTPARAM_TIMING_A_RESULT);
static as::RegisterGlobalProperty s_ACHELPDISPTYPE_NO_DISP("btl::ac", "const as_s32 ACHELPDISPTYPE_NO_DISP", &wld::btl::ac::ACHELPDISPTYPE_NO_DISP);
static as::RegisterGlobalProperty s_ACHELPDISPTYPE_HALF_DISP("btl::ac", "const as_s32 ACHELPDISPTYPE_HALF_DISP", &wld::btl::ac::ACHELPDISPTYPE_HALF_DISP);
static as::RegisterGlobalProperty s_ACHELPDISPTYPE_NORMAL_DISP("btl::ac", "const as_s32 ACHELPDISPTYPE_NORMAL_DISP", &wld::btl::ac::ACHELPDISPTYPE_NORMAL_DISP);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_RANDOM_BX("btl::ac", "const as_s32 ACBUTTONTYPE_RANDOM_BX", &wld::btl::ac::ACBUTTONTYPE_RANDOM_BX);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_RANDOM_ABXY("btl::ac", "const as_s32 ACBUTTONTYPE_RANDOM_ABXY", &wld::btl::ac::ACBUTTONTYPE_RANDOM_ABXY);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_RANDOM_AB("btl::ac", "const as_s32 ACBUTTONTYPE_RANDOM_AB", &wld::btl::ac::ACBUTTONTYPE_RANDOM_AB);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_RANDOM("btl::ac", "const as_s32 ACBUTTONTYPE_RANDOM", &wld::btl::ac::ACBUTTONTYPE_RANDOM);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_NONE("btl::ac", "const as_s32 ACBUTTONTYPE_NONE", &wld::btl::ac::ACBUTTONTYPE_NONE);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_A("btl::ac", "const as_s32 ACBUTTONTYPE_A", &wld::btl::ac::ACBUTTONTYPE_A);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_B("btl::ac", "const as_s32 ACBUTTONTYPE_B", &wld::btl::ac::ACBUTTONTYPE_B);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_X("btl::ac", "const as_s32 ACBUTTONTYPE_X", &wld::btl::ac::ACBUTTONTYPE_X);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_Y("btl::ac", "const as_s32 ACBUTTONTYPE_Y", &wld::btl::ac::ACBUTTONTYPE_Y);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_R("btl::ac", "const as_s32 ACBUTTONTYPE_R", &wld::btl::ac::ACBUTTONTYPE_R);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_STICK_LEFT("btl::ac", "const as_s32 ACBUTTONTYPE_STICK_LEFT", &wld::btl::ac::ACBUTTONTYPE_STICK_LEFT);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_STICK_LEFT_RELEASE("btl::ac", "const as_s32 ACBUTTONTYPE_STICK_LEFT_RELEASE", &wld::btl::ac::ACBUTTONTYPE_STICK_LEFT_RELEASE);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_STICK_LEFT_KEEP_A("btl::ac", "const as_s32 ACBUTTONTYPE_STICK_LEFT_KEEP_A", &wld::btl::ac::ACBUTTONTYPE_STICK_LEFT_KEEP_A);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_CONTROLLER("btl::ac", "const as_s32 ACBUTTONTYPE_CONTROLLER", &wld::btl::ac::ACBUTTONTYPE_CONTROLLER);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_RESET("btl::ac", "const as_s32 ACBUTTONTYPE_RESET", &wld::btl::ac::ACBUTTONTYPE_RESET);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_ALTERNATE_A_B("btl::ac", "const as_s32 ACBUTTONTYPE_ALTERNATE_A_B", &wld::btl::ac::ACBUTTONTYPE_ALTERNATE_A_B);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_ALTERNATE_X_Y("btl::ac", "const as_s32 ACBUTTONTYPE_ALTERNATE_X_Y", &wld::btl::ac::ACBUTTONTYPE_ALTERNATE_X_Y);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_ALTERNATE_U_D("btl::ac", "const as_s32 ACBUTTONTYPE_ALTERNATE_U_D", &wld::btl::ac::ACBUTTONTYPE_ALTERNATE_U_D);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_ALTERNATE_L_R("btl::ac", "const as_s32 ACBUTTONTYPE_ALTERNATE_L_R", &wld::btl::ac::ACBUTTONTYPE_ALTERNATE_L_R);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_ALTERNATE_LR_TRIGGER("btl::ac", "const as_s32 ACBUTTONTYPE_ALTERNATE_LR_TRIGGER", &wld::btl::ac::ACBUTTONTYPE_ALTERNATE_LR_TRIGGER);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_AB_VARIABLE("btl::ac", "const as_s32 ACBUTTONTYPE_AB_VARIABLE", &wld::btl::ac::ACBUTTONTYPE_AB_VARIABLE);
static as::RegisterGlobalProperty s_ACBUTTONTYPE_MAX("btl::ac", "const as_s32 ACBUTTONTYPE_MAX", &wld::btl::ac::ACBUTTONTYPE_MAX);
static as::RegisterGlobalProperty s_ACGAUGETIMING_INPUTTYPE_R_TRIGGER("btl::ac", "const as_s32 ACGAUGETIMING_INPUTTYPE_R_TRIGGER", &wld::btl::ac::ACGAUGETIMING_INPUTTYPE_R_TRIGGER);
static as::RegisterGlobalProperty s_ACGAUGETIMING_INPUTTYPE_A("btl::ac", "const as_s32 ACGAUGETIMING_INPUTTYPE_A", &wld::btl::ac::ACGAUGETIMING_INPUTTYPE_A);
static as::RegisterGlobalProperty s_ACGAUGETIMING_INPUTTYPE_STICK_LEFT_RELEASE("btl::ac", "const as_s32 ACGAUGETIMING_INPUTTYPE_STICK_LEFT_RELEASE", &wld::btl::ac::ACGAUGETIMING_INPUTTYPE_STICK_LEFT_RELEASE);
static as::RegisterGlobalProperty s_AC_DIFFICULTY_MAX("btl::ac", "as_s32 AC_DIFFICULTY_MAX", &wld::btl::ac::AC_DIFFICULTY_MAX);
static as::RegisterGlobalProperty s_AC_DIFFICULTY_DEFAULT("btl::ac", "as_s32 AC_DIFFICULTY_DEFAULT", &wld::btl::ac::AC_DIFFICULTY_DEFAULT);
static as::RegisterGlobalProperty s_BTL_ACLV_DEFAULT("btl::ac", "as_s32 BTL_ACLV_DEFAULT", &wld::btl::ac::BTL_ACLV_DEFAULT);
static as::RegisterGlobalProperty s_ACPARAM_STICKKEEPLEFT_COUNT_MAX("btl::ac", "const as_s32 ACPARAM_STICKKEEPLEFT_COUNT_MAX", &wld::btl::ac::ACPARAM_STICKKEEPLEFT_COUNT_MAX);
static as::RegisterGlobalProperty s_ACPARAM_STICKKEEPLEFT_COUNT_INTERVAL("btl::ac", "const as_s32 ACPARAM_STICKKEEPLEFT_COUNT_INTERVAL", &wld::btl::ac::ACPARAM_STICKKEEPLEFT_COUNT_INTERVAL);
static as::RegisterGlobalProperty s_ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_TRIGGER("btl::ac", "const as_s32 ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_TRIGGER", &wld::btl::ac::ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_TRIGGER);
static as::RegisterGlobalProperty s_ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE("btl::ac", "const as_s32 ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE", &wld::btl::ac::ACPARAM_STICKKEEPLEFT_LECTURE_PAUSE_ENABLE);
static as::RegisterGlobalProperty s_ACPARAM_STICKKEEPLEFT_LECTURE_OK_TIMING("btl::ac", "const as_s32 ACPARAM_STICKKEEPLEFT_LECTURE_OK_TIMING", &wld::btl::ac::ACPARAM_STICKKEEPLEFT_LECTURE_OK_TIMING);
static as::RegisterGlobalProperty s_ACPARAM_STICKKEEPLEFT_SUCCESS_FRAME("btl::ac", "const as_s32 ACPARAM_STICKKEEPLEFT_SUCCESS_FRAME", &wld::btl::ac::ACPARAM_STICKKEEPLEFT_SUCCESS_FRAME);
static as::RegisterGlobalFunction s_ExtentionGuard("btl::ac", asFUNCTION(ExtentionGuard), "void ExtentionGuard(as_s32 id)");
static as::RegisterGlobalFunction s_SetDifficulty("btl::ac", asFUNCTION(SetDifficulty), "void SetDifficulty(as_s32 id, as_s32 lv)");
static as::RegisterGlobalFunction s_GetDifficulty("btl::ac", asFUNCTION(GetDifficulty), "as_s32 GetDifficulty()");
static as::RegisterGlobalFunction s_SuccessEffect("btl::ac", asFUNCTION(SuccessEffect), "void SuccessEffect(as_s32 type, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_InputSuccessEffect("btl::ac", asFUNCTION(InputSuccessEffect), "void InputSuccessEffect(as_s32 type)");
static as::RegisterGlobalFunction s_TimingFlagOn("btl::ac", asFUNCTION(TimingFlagOn), "void TimingFlagOn(as_s32 flag)");
static as::RegisterGlobalFunction s_TimingFlagOff("btl::ac", asFUNCTION(TimingFlagOff), "void TimingFlagOff(as_s32 flag)");
static as::RegisterGlobalFunction s_TimingGetSuccessFrame("btl::ac", asFUNCTION(TimingGetSuccessFrame), "as_s32 TimingGetSuccessFrame()");
static as::RegisterGlobalFunction s_TimingGetDispFrameOffset("btl::ac", asFUNCTION(TimingGetDispFrameOffset), "as_s32 TimingGetDispFrameOffset()");
static as::RegisterGlobalFunction s_TimingGetStampFrame("btl::ac", asFUNCTION(TimingGetStampFrame), "as_s32 TimingGetStampFrame()");
static as::RegisterGlobalFunction s_GuardFlagOn("btl::ac", asFUNCTION(GuardFlagOn), "void GuardFlagOn(as_s32 flag)");
static as::RegisterGlobalFunction s_GuardFlagOff("btl::ac", asFUNCTION(GuardFlagOff), "void GuardFlagOff(as_s32 flag)");
static as::RegisterGlobalFunction s_GetGuardSuccessFrame("btl::ac", asFUNCTION(GetGuardSuccessFrame), "as_f32 GetGuardSuccessFrame()");
static as::RegisterGlobalFunction s_GetCounterSuccessFrame("btl::ac", asFUNCTION(GetCounterSuccessFrame), "as_f32 GetCounterSuccessFrame()");
static as::RegisterGlobalFunction s_HelpSet("btl::ac", asFUNCTION(HelpSet), "void HelpSet(const string& weapon)");
static as::RegisterGlobalFunction s_HelpClear("btl::ac", asFUNCTION(HelpClear), "void HelpClear()");
static as::RegisterGlobalFunction s_HelpDispOn("btl::ac", asFUNCTION(HelpDispOn), "void HelpDispOn()");
static as::RegisterGlobalFunction s_HelpDispOff("btl::ac", asFUNCTION(HelpDispOff), "void HelpDispOff()");
static as::RegisterGlobalFunction s_Setup("btl::ac", asFUNCTION(Setup), "void Setup(as_s32 id, as_s32 kind, as_s32 prop, as_f32 frame, const string& weapon)");
static as::RegisterGlobalFunction s_Start("btl::ac", asFUNCTION(Start), "void Start(bool onoff=true)");
static as::RegisterGlobalFunction s_Start2("btl::ac", asFUNCTION(Start2), "void Start2()");
static as::RegisterGlobalFunction s_Stop("btl::ac", asFUNCTION(Stop), "void Stop()");
static as::RegisterGlobalFunction s_DispOn("btl::ac", asFUNCTION(DispOn), "void DispOn()");
static as::RegisterGlobalFunction s_DispOff("btl::ac", asFUNCTION(DispOff), "void DispOff()");
static as::RegisterGlobalFunction s_CheckDispOff("btl::ac", asFUNCTION(CheckDispOff), "bool CheckDispOff()");
static as::RegisterGlobalFunction s_Result("btl::ac", asFUNCTION(Result), "void Result()");
static as::RegisterGlobalFunction s_ResultDefence("btl::ac", asFUNCTIONPR(ResultDefence, (s32, const as::string&), void), "void ResultDefence(as_s32 id, const string& weapon)");
static as::RegisterGlobalFunction s_ResultDefence2("btl::ac", asFUNCTIONPR(ResultDefence, (), s32), "as_s32 ResultDefence()");
static as::RegisterGlobalFunction s_SetGuardLectureMode("btl::ac", asFUNCTION(SetGuardLectureMode), "void SetGuardLectureMode(bool flag)");
static as::RegisterGlobalFunction s_SetCounLectureMode("btl::ac", asFUNCTION(SetCounLectureMode), "void SetCounLectureMode(bool flag)");
static as::RegisterGlobalFunction s_SetGuardButtonMode("btl::ac", asFUNCTION(SetGuardButtonMode), "void SetGuardButtonMode(bool flag)");
static as::RegisterGlobalFunction s_SetCounterButtonMode("btl::ac", asFUNCTION(SetCounterButtonMode), "void SetCounterButtonMode(bool flag)");
static as::RegisterGlobalFunction s_GetResult("btl::ac", asFUNCTION(GetResult), "as_s32 GetResult()");
static as::RegisterGlobalFunction s_GetResultPrizeLv("btl::ac", asFUNCTION(GetResultPrizeLv), "as_s32 GetResultPrizeLv(as_s32 id, as_s32 offset)");
static as::RegisterGlobalFunction s_GetResultAC("btl::ac", asFUNCTION(GetResultAC), "as_s32 GetResultAC()");
static as::RegisterGlobalFunction s_SetResultAC("btl::ac", asFUNCTION(SetResultAC), "void SetResultAC(as_s32 result)");
static as::RegisterGlobalFunction s_ResetResultAC("btl::ac", asFUNCTION(ResetResultAC), "void ResetResultAC()");
static as::RegisterGlobalFunction s_ResetResultACDefence("btl::ac", asFUNCTION(ResetResultACDefence), "void ResetResultACDefence()");
static as::RegisterGlobalFunction s_GetResultACDefence("btl::ac", asFUNCTION(GetResultACDefence), "as_s32 GetResultACDefence()");
static as::RegisterGlobalFunction s_GetResultCountAC("btl::ac", asFUNCTION(GetResultCountAC), "as_s32 GetResultCountAC()");
static as::RegisterGlobalFunction s_GetAttackAC("btl::ac", asFUNCTION(GetAttackAC), "as_s32 GetAttackAC()");
static as::RegisterGlobalFunction s_SetAttackAC("btl::ac", asFUNCTION(SetAttackAC), "void SetAttackAC(as_s32 kind)");
static as::RegisterGlobalFunction s_ResetAttackAC("btl::ac", asFUNCTION(ResetAttackAC), "void ResetAttackAC()");
static as::RegisterGlobalFunction s_SetParamAll("btl::ac", asFUNCTION(SetParamAll), "void SetParamAll(as_s32 p0, as_s32 p1, as_s32 p2, as_s32 p3, as_s32 p4, as_s32 p5, as_s32 p6, as_s32 p7, as_s32 p8, as_s32 p9)");
static as::RegisterGlobalFunction s_SetParam("btl::ac", asFUNCTION(SetParam), "void SetParam(as_s32 index, as_s32 param)");
static as::RegisterGlobalFunction s_SetFlag("btl::ac", asFUNCTION(SetFlag), "void SetFlag(as_s32 flg)");
static as::RegisterGlobalFunction s_SetGaugeParam("btl::ac", asFUNCTION(SetGaugeParam), "void SetGaugeParam(as_s32 p0, as_s32 p1, as_s32 p2, as_s32 p3)");
static as::RegisterGlobalFunction s_GetParam("btl::ac", asFUNCTION(GetParam), "as_s32 GetParam(as_s32 index)");
static as::RegisterGlobalFunction s_GetOutputParam("btl::ac", asFUNCTION(GetOutputParam), "as_s32 GetOutputParam(as_s32 index)");
static as::RegisterGlobalFunction s_SetOutputParam("btl::ac", asFUNCTION(SetOutputParam), "void SetOutputParam(as_s32 index, as_s32 param)");
static as::RegisterGlobalFunction s_ACHelpSetHelp("btl::ac", asFUNCTION(ACHelpSetHelp), "void ACHelpSetHelp(const string& msg)");
static as::RegisterGlobalFunction s_ACHelpSetDispType("btl::ac", asFUNCTION(ACHelpSetDispType), "void ACHelpSetDispType(int type)");
static as::RegisterGlobalFunction s_TargetPosition("btl::ac", asFUNCTIONPR(TargetPosition, (f32, f32, f32), void), "void TargetPosition(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_TargetPosition2("btl::ac", asFUNCTIONPR(TargetPosition, (s32, f32, f32, f32), void), "void TargetPosition(as_s32 no, as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_OverrideDefenseCommand("btl::ac", asFUNCTION(OverrideDefenseCommand), "void OverrideDefenseCommand(as_s32 result, as_s32 key)");
static as::RegisterGlobalFunction s_CheckEnableTatujin("btl::ac", asFUNCTION(CheckEnableTatujin), "bool CheckEnableTatujin()");
static as::RegisterGlobalFunction s_OnSuccesStatus("btl::ac", asFUNCTION(OnSuccesStatus), "void OnSuccesStatus()");
static as::RegisterGlobalFunction s_OnMissStatus("btl::ac", asFUNCTION(OnMissStatus), "void OnMissStatus()");
static as::RegisterGlobalFunction s_SetupUI("btl::ac", asFUNCTION(SetupUI), "void SetupUI(as_s32 type)");
static as::RegisterGlobalFunction s_UnsetUI("btl::ac", asFUNCTION(UnsetUI), "void UnsetUI(as_s32 type)");
static as::RegisterGlobalFunction s_AutoUnsetUI("btl::ac", asFUNCTION(AutoUnsetUI), "void AutoUnsetUI(as_s32 type)");
static as::RegisterGlobalFunction s_WaitReadyUI("btl::ac", asFUNCTION(WaitReadyUI), "void WaitReadyUI(as_s32 type)");
