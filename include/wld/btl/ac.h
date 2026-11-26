#pragma once

// The battle's action command (no RTTI): the work object behind BattleWork::m_AC that the
// btl::ac natives start, read and change. Members are named after those natives.

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace btl {

namespace unit {
class BTLUNIT;
}  // namespace unit

// ACWork::m_DispFlags.
const u32 AC_DISP_FLAG_OFF = 2;

// ACWork::m_Result.
const s32 AC_RESULT_MISS = 0;
const s32 AC_RESULT_SUCCESS = 2;

// The action command's help display (HelpDispOn/HelpDispOff): the state it moves to and the
// speed of the move.
struct ACHelpDisp {
    // ACHELP_STATE_*
    s32 m_State;
    u8 pad_4[0x5 - 0x4];
    bool m_Closing;
    u8 pad_6[0x8 - 0x6];
    f32 m_Speed;
};

// ACHelpDisp::m_State.
const s32 ACHELP_STATE_HIDDEN = 0;
const s32 ACHELP_STATE_STOPPED = 1;
const s32 ACHELP_STATE_SHOWN = 3;

// The help display (0x71025c1848), defined with the btl::ac natives' file in main.
extern __attribute__((visibility("hidden"))) ACHelpDisp g_ACHelpDisp;

// One star of the genki game (0xb0 bytes; only what the natives set is mapped).
struct SacGenkiStar {
    s32 m_Active;       // star_appear_genki, star_stone_appear_genki
    u8 pad_4[0x8 - 0x4];
    s32 m_IsStarStone;  // the first star becomes the star stone
    u8 pad_c[0xb0 - 0xc];
};

const s32 SAC_GENKI_STAR_MAX = 7;
// The number of attack points is not known; eight fit before the next member.
const s32 SAC_SUKI_ATTACK_POINT_MAX = 8;
// The scissor game's hit table (ACWork::m_ScissorUnitIds, m_ScissorDamages).
const s32 SAC_SCISSOR_UNIT_MAX = 16;

// The guard's input record (ACWork::m_GuardInput).
struct ACGuardInput {
    u8 pad_0[0x48 - 0x0];
    // The key OverrideDefenseCommand sets.
    s32 m_OverrideKey;
    u8 pad_4c[0x5e8 - 0x4c];
};

const s32 AC_TARGET_POSITION_MAX = 32;
// The number of buttons ui::UIButtonDown shows (its layers; the work's arrays have room for more).
const s32 AC_BUTTON_DOWN_MAX = 7;
// The length of ACWork::m_StickGaugeLog (the space before the next known member).
const s32 AC_STICK_GAUGE_LOG_MAX = 19;

class ACWork {
public:
    // The unit that performs the action.
    unit::BTLUNIT* m_Unit;
    u8 pad_8[0x10 - 0x8];
    s32 m_Timer;
    u8 pad_14[0x38 - 0x14];
    // Called by Stop (null for none).
    void (*m_StopFunc)();
    s32 m_ResultAC;
    s32 m_ResultACDefence;
    s32 m_ResultCountAC;
    s32 m_AttackAC;
    // AC_RESULT_*
    s32 m_Result;
    u8 pad_54[0x58 - 0x54];
    s32 m_Difficulty;
    // AC_DISP_FLAG_*
    u32 m_DispFlags;
    s32 m_Flag;
    s32 m_Params[10];
    s32 m_OutputParams[8];
    s32 m_GaugeParams[4];
    u8 pad_bc[0xc4 - 0xbc];
    // The guard's input record, cleared by GuardOn and GuardOff.
    ACGuardInput m_GuardInput;
    u8 pad_6ac[0x88c - 0x6ac];
    s32 m_GuardInputCount;
    u64 m_GuardInputTime;
    u8 pad_898[0x8f0 - 0x898];
    math::Vec4 m_TargetPositions[AC_TARGET_POSITION_MAX];
    // How many of m_TargetPositions are set, and whether the target is given by them.
    s32 m_TargetPositionCount;
    bool m_TargetPositionSet;
    u8 pad_af5[0xaf6 - 0xaf5];
    bool m_GuardLectureMode;
    bool m_CounterLectureMode;
    bool m_GuardButtonMode;
    bool m_CounterButtonMode;
    u8 pad_afa[0xb00 - 0xafa];
    u32 m_TimingFlags;
    u8 pad_b04[0xb24 - 0xb04];
    // The held stick (ui::UIKeepLeft): the star lights while this has not passed m_Params[5].
    f32 m_KeepLeftStarTime;  // 0xb24
    // The held stick (ui::UIKeepLeft): how many of the lights are lit.
    s32 m_KeepLeftLights;  // 0xb28
    u8 pad_b2c[0xbf8 - 0xb2c];
    // The mashed buttons (ui::UIRepeatDly): the button to press now, the two pressed in turn,
    // the gauge's goal and the gauge.
    u32 m_MashKey;      // 0xbf8
    u32 m_MashKeys[2];  // 0xbfc
    u8 pad_c04[0xc08 - 0xc04];
    f32 m_MashGoal;  // 0xc08
    u8 pad_c0c[0xc10 - 0xc0c];
    f32 m_MashGauge;  // 0xc10
    u8 pad_c14[0xc98 - 0xc14];
    // What the action commands' displays read (wld::btl::ui): the shot game's current target,
    // its cursor angle and which shots were good; the pendulum's frame; the air gauge and
    // whether its button is being mashed.
    s32 m_ShotIndex;  // 0xc98
    u8 pad_c9c[0xcb4 - 0xc9c];
    f32 m_ShotAngle;  // 0xcb4
    u8 pad_cb8[0xd10 - 0xcb8];
    bool m_ShotGood[3];  // 0xd10
    u8 pad_d13[0xd30 - 0xd13];
    // The aimed shot (ui::UIShotTarget): where the target and the cursor are in the battle, and
    // whether the cursor is on the target.
    math::Vec4 m_ShotTargetPos;  // 0xd30
    math::Vec4 m_ShotCursorPos;  // 0xd40
    bool m_ShotOnTarget;  // 0xd50
    u8 pad_d51[0xd84 - 0xd51];
    // The buttons pressed in order (ui::UIButtonDown): the one to press now, each button (a
    // BTLPAD_* key, 0 for none) and whether each was pressed right (1) or wrongly.
    u32 m_ButtonDownIndex;  // 0xd84
    u32 m_ButtonDownKeys[AC_BUTTON_DOWN_MAX];  // 0xd88
    u8 pad_da4[0xdbc - 0xda4];
    s32 m_ButtonDownResults[AC_BUTTON_DOWN_MAX];  // 0xdbc
    u8 pad_dd8[0xe50 - 0xdd8];
    f32 m_PendulumFrame;  // 0xe50
    u8 pad_e54[0xe74 - 0xe54];
    f32 m_AirGauge;  // 0xe74
    u8 pad_e78[0xe80 - 0xe78];
    bool m_AirMashing;  // 0xe80
    u8 pad_e81[0xe8c - 0xe81];
    // The held gauge (ui::UIPowerGauge): how full it is (0 to 100 and past it), the step of the
    // hold (2 once the button is down), whether the gauge is held rather than released at the
    // mark, and the buttons that hold it.
    f32 m_PowerGauge;  // 0xe8c
    u8 pad_e90[0xe9c - 0xe90];
    s32 m_PowerStep;      // 0xe9c
    s32 m_PowerHoldMode;  // 0xea0
    u32 m_PowerKeys;      // 0xea4
    u8 pad_ea8[0xf44 - 0xea8];
    // The stick gauge (ui::UIGaugeTiming): how full it is, whether the stick is held, whether
    // it has been let go early, and the gauge's last values (newest last) that the display
    // shows while the stick is held.
    f32 m_StickGauge;  // 0xf44
    u8 pad_f48[0xf50 - 0xf48];
    bool m_StickHeld;  // 0xf50
    u8 pad_f51[0xf5c - 0xf51];
    s32 m_StickReleased;  // 0xf5c
    f32 m_StickGaugeLog[AC_STICK_GAUGE_LOG_MAX];  // 0xf60
    u8 pad_fac[0xfb4 - 0xfac];
    // The timed gauge: how far it has run (0 to 100), the place on it where each button is to be
    // pressed, and whether each press was made in time (1), wrongly (-1) or missed.
    f32 m_TimingGauge;  // 0xfb4
    u8 pad_fb8[0xfc8 - 0xfb8];
    f32 m_TimingKeyPos[8];     // 0xfc8
    s32 m_TimingKeyResult[8];  // 0xfe8
    s32 m_TimingKeyMissed[8];  // 0x1008
    u8 pad_1028[0x10e0 - 0x1028];
    // Tattle's aim (ui::UIMonosiriTarget): where the cursor and the target are in the battle,
    // and whether the target shows its effect.
    math::Vec4 m_MonosiriCursorPos;  // 0x10e0
    math::Vec4 m_MonosiriTargetPos;  // 0x10f0
    u8 pad_1100[0x1104 - 0x1100];
    bool m_MonosiriTargetEffect;  // 0x1104
    u8 pad_1105[0x1130 - 0x1105];
    u32 m_GuardFlags;
    u8 pad_1134[0x1144 - 0x1134];
    // The special moves' games (the btl::sac natives). Each game has a step its natives set and
    // wait for (the step values are the scripts').
    s32 m_GenkiStep;  // 0x1144
    u8 pad_1148[0x114c - 0x1148];
    // get_score_genki's results.
    s32 m_GenkiHp;    // 0x114c
    s32 m_GenkiPhp;   // 0x1150
    s32 m_GenkiFp;    // 0x1154
    u8 pad_1158[0x1b80 - 0x1158];
    SacGenkiStar m_GenkiStars[SAC_GENKI_STAR_MAX];  // 0x1b80
    u8 pad_2050[0x2058 - 0x2050];
    s32 m_DekaStep;    // 0x2058
    u8 pad_205c[0x206c - 0x205c];
    s32 m_DekaResult;  // 0x206c (get_result)
    u8 pad_2070[0x25c0 - 0x2070];
    s32 m_DekaStarStoneStep;  // 0x25c0
    u8 pad_25c4[0x2d50 - 0x25c4];
    s32 m_BakuStarStoneStep;  // 0x2d50
    u8 pad_2d54[0x2e94 - 0x2d54];
    s32 m_MukiStep;  // 0x2e94
    u8 pad_2e98[0x2ea4 - 0x2e98];
    // wait_game_end_muki's results.
    f32 m_MukiPow;  // 0x2ea4
    u8 pad_2ea8[0x2eac - 0x2ea8];
    f32 m_MukiDef;  // 0x2eac
    u8 pad_2eb0[0x3560 - 0x2eb0];
    s32 m_MukiStarStoneStep;  // 0x3560
    u8 pad_3564[0x38ac - 0x3564];
    // The units the scissor game hit and the damage each takes (weaponGetPower_Scissor).
    s32 m_ScissorUnitIds[SAC_SCISSOR_UNIT_MAX];   // 0x38ac
    s32 m_ScissorDamages[SAC_SCISSOR_UNIT_MAX];   // 0x38ec
    u8 pad_392c[0x3940 - 0x392c];
    // The scissor game's stick input, its cursor and the cursor's trail (drawn by ui::UIScissor).
    f32 m_ScissorStickX;      // 0x3940
    f32 m_ScissorStickY;      // 0x3944
    f32 m_ScissorCursorX;     // 0x3948
    f32 m_ScissorCursorY;     // 0x394c
    u8 pad_3950[0x3970 - 0x3950];
    f32 m_ScissorTrailX[4];   // 0x3970
    f32 m_ScissorTrailY[4];   // 0x3980
    u8 pad_3990[0x39a8 - 0x3990];
    f32 m_ScissorTimer;  // 0x39a8
    u8 pad_39ac[0x39d0 - 0x39ac];
    s32 m_ScissorStep;  // 0x39d0
    u8 pad_39d4[0x3a90 - 0x39d4];
    s32 m_SukiStep;  // 0x3a90
    u8 pad_3a94[0x3a9c - 0x3a94];
    s32 m_SukiResult;  // 0x3a9c: wait_game_end_suki returns it plus one
    u8 pad_3aa0[0x3ac0 - 0x3aa0];
    // The points the star stone attacks (star_stone_get_attack_point).
    math::Vec3 m_SukiAttackPoints[SAC_SUKI_ATTACK_POINT_MAX];  // 0x3ac0
    u8 pad_suki[0x3d50 - 0x3ac0 - sizeof(math::Vec3) * SAC_SUKI_ATTACK_POINT_MAX];
    s32 m_SukiStarStoneStep;  // 0x3d50
    u8 pad_3d54[0x40b0 - 0x3d54];
    s32 m_ZubaStarACCount;  // 0x40b0 (zubastar_ac_count)
    u8 pad_40b4[0x4990 - 0x40b4];
    s32 m_ZubaStarStarStoneStep;  // 0x4990
};

}  // namespace btl
}  // namespace wld
