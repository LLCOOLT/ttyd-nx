#pragma once

// The battle's action command (no RTTI): the work object behind BattleWork::m_AC that the
// btl::ac natives start, read and change. Members are named after those natives.

#include "types.h"

namespace wld {
namespace btl {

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
const s32 ACHELP_STATE_SHOWN = 3;

// The help display (0x71025c1848), defined with the btl::ac natives' file in main.
extern __attribute__((visibility("hidden"))) ACHelpDisp g_ACHelpDisp;

class ACWork {
public:
    u8 pad_0[0x10 - 0x0];
    s32 m_Timer;
    u8 pad_14[0x40 - 0x14];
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
    u8 m_GuardInput[0x5e8];
    u8 pad_6ac[0x88c - 0x6ac];
    s32 m_GuardInputCount;
    u64 m_GuardInputTime;
    u8 pad_898[0xaf6 - 0x898];
    bool m_GuardLectureMode;
    bool m_CounterLectureMode;
    bool m_GuardButtonMode;
    bool m_CounterButtonMode;
    u8 pad_afa[0xb00 - 0xafa];
    u32 m_TimingFlags;
    u8 pad_b04[0x1130 - 0xb04];
    u32 m_GuardFlags;
    u8 pad_1134[0x1138 - 0x1134];
};

}  // namespace btl
}  // namespace wld
