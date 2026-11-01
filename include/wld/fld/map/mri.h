#pragma once

// The Great Tree (mri) and its puni minigames. Every unit that includes this header gets its own
// copy of the data below (internal linkage), which its static initialiser builds: the maze origin
// of each mri map and the names of the field characters the puni system spawns. The puni system
// itself (the units at 0x7100a8d3b8 onward and wld::fld::sentai::puni) is not decompiled yet.
// Names are invented (docs/NAME_PROVENANCE.md).

#include <string>

#include "math/random.h"
#include "math/vector.h"
#include "nn/os/os_Tick.h"
#include "pouch/pouch.h"
#include "types.h"

namespace mri {

// Positions of the puni system's map scripts. Position4 and Position5 bound the area the punis
// are placed in (Setup); SetMaze takes the floor height of a maze from Position4, Position5,
// Position8 or Position9. The two areas are quadrilaterals on the XZ plane.
// FAKE: `used` keeps each of them in the units that never read them, as every unit of the game
// does.
__attribute__((used)) static math::Vec3 s_Position1(24.6f, 0.0f, 2.5f);
__attribute__((used)) static math::Vec3 s_Position2(-24.0f, 0.0f, -1.0f);
__attribute__((used)) static math::Vec3 s_Position3(21.0f, 14.0f, 13.0f);
__attribute__((used)) static math::Vec3 s_Position4(-30.0f, 0.0f, 12.0f);
__attribute__((used)) static math::Vec3 s_Position5(27.0f, -10.0f, -7.7f);
__attribute__((used)) static math::Vec3 s_Position6(-14.0f, 0.0f, 0.0f);
__attribute__((used)) static math::Vec3 s_Position7(35.0f, 0.0f, 0.0f);
__attribute__((used)) static math::Vec3 s_Position8(25.0f, -8.0f, 12.5f);
__attribute__((used)) static math::Vec3 s_Position9(14.0f, 0.0f, 0.0f);
__attribute__((used)) static math::Vec3 s_AreaA[4] = {
    math::Vec3(66.5f, 0.0f, -10.0f), math::Vec3(72.5f, 0.0f, 20.0f),
    math::Vec3(-5.5f, 0.0f, 20.0f), math::Vec3(-2.5f, 0.0f, -10.0f),
};
__attribute__((used)) static math::Vec3 s_AreaB[4] = {
    math::Vec3(-1.0f, 0.0f, -10.0f), math::Vec3(6.0f, 0.0f, 20.0f),
    math::Vec3(-72.0f, 0.0f, 20.0f), math::Vec3(-67.0f, 0.0f, -10.0f),
};

// For each kind of character: the NPC name, the character data name(s), and the motions the puni
// system plays (in the order it lists them).
const std::string s_PuniNpc = "プニsp";
const std::string s_PuniChr = "プニ族ライト";
const std::string s_PuniStrayChr = "はぐれプニ族ライト";
const std::string s_PuniMotionWaitA1 = "N_WaitA1";
const std::string s_PuniMotionWaitA2 = "N_WaitA2";
const std::string s_PuniMotionWalkA1 = "N_WalkA1";
const std::string s_PuniMotionWalkA2 = "N_WalkA2";
const std::string s_PuniMotionRunA1 = "N_RunA1";
const std::string s_PuniMotionRunA2 = "N_RunA2";
const std::string s_PuniMotionDamageA2 = "N_DamageA2";
const std::string s_PuniMotionDownC1 = "N_DownC1";
const std::string s_PuniMotionDownA1 = "N_DownA1";
const std::string s_PuniMotionEndureA1 = "N_EndureA1";
const std::string s_PuniMotionWaitA1_2 = "N_WaitA1";
const std::string s_PuniMotionJumpA1 = "N_JumpA1";
const std::string s_PuniMotionJumpA2 = "N_JumpA2";
const std::string s_PuniMotionSurpriseA1 = "N_SurpriseA1";
const std::string s_PuniMotionBubbleA1 = "N_BubbleA1";

const std::string s_TogeNpc = "トゲsp";
const std::string s_TogeChr = "トゲ族ライト";
const std::string s_TogeMotionWaitA1 = "N_WaitA1";
const std::string s_TogeMotionWalkA1 = "N_WalkA1";
const std::string s_TogeMotionRunA1 = "N_RunA1";
const std::string s_TogeMotionDamageA1 = "N_DamageA1";
const std::string s_TogeMotionDownA1 = "N_DownA1";
const std::string s_TogeMotionConfuseA1 = "N_ConfuseA1";
const std::string s_TogeMotionDeadA1 = "N_DeadA1";
const std::string s_TogeMotionWaitA1_2 = "N_WaitA1";

const std::string s_GuideNpc = "ガイドsp";
const std::string s_GuideChr = "ガイド";
const std::string s_GuideMotionWaitA1 = "N_WaitA1";
const std::string s_GuideMotionWaitA2 = "N_WaitA2";
const std::string s_GuideMotionWalkA1 = "N_WalkA1";
const std::string s_GuideMotionWalkA2 = "N_WalkA2";
const std::string s_GuideMotionRunA1 = "N_RunA1";
const std::string s_GuideMotionRunA2 = "N_RunA2";
const std::string s_GuideMotionDamageA2 = "N_DamageA2";
const std::string s_GuideMotionDownC1 = "N_DownC1";
const std::string s_GuideMotionEndureA1 = "N_EndureA1";
const std::string s_GuideMotionDownA1 = "N_DownA1";
const std::string s_GuideMotionWaitA1_2 = "N_WaitA1";
const std::string s_GuideMotionJumpA1 = "N_JumpA1";
const std::string s_GuideMotionJumpA2 = "N_JumpA2";
const std::string s_GuideMotionSurpriseA1 = "N_SurpriseA1";
const std::string s_GuideMotionBubbleA1 = "N_BubbleA1";

const std::string s_GuideSisterNpc = "ガイド妹sp";
const std::string s_GuideSisterChr = "ガイド妹";
const std::string s_GuideSisterMotionWaitA1 = "N_WaitA1";
const std::string s_GuideSisterMotionWaitA2 = "N_WaitA2";
const std::string s_GuideSisterMotionWalkA1 = "N_WalkA1";
const std::string s_GuideSisterMotionWalkA2 = "N_WalkA2";
const std::string s_GuideSisterMotionRunA1 = "N_RunA1";
const std::string s_GuideSisterMotionRunA2 = "N_RunA2";
const std::string s_GuideSisterMotionDamageA2 = "N_DamageA2";
const std::string s_GuideSisterMotionDownC1 = "N_DownC1";
const std::string s_GuideSisterMotionDownA1 = "N_DownA1";
const std::string s_GuideSisterMotionEndureA1 = "N_EndureA1";
const std::string s_GuideSisterMotionWaitA1_2 = "N_WaitA1";
const std::string s_GuideSisterMotionJumpA1 = "N_JumpA1";
const std::string s_GuideSisterMotionJumpA2 = "N_JumpA2";
const std::string s_GuideSisterMotionSurpriseA1 = "N_SurpriseA1";
const std::string s_GuideSisterMotionBubbleA1 = "N_BubbleA1";

const std::string s_ChibiTogeNpc = "ちびトゲsp";
const std::string s_ChibiTogeChr = "ちびトゲ";
const std::string s_ChibiTogeMotionWaitA1 = "N_WaitA1";
const std::string s_ChibiTogeMotionWalkA1 = "N_WalkA1";
const std::string s_ChibiTogeMotionRunA1 = "N_RunA1";
const std::string s_ChibiTogeMotionDamageA1 = "N_DamageA1";
const std::string s_ChibiTogeMotionDeadA1 = "N_DeadA1";
const std::string s_ChibiTogeMotionEndureA1 = "N_EndureA1";
const std::string s_ChibiTogeMotionFallA1 = "N_FallA1";
const std::string s_ChibiTogeMotionWaitA1_2 = "N_WaitA1";
const std::string s_ChibiTogeMotionJumpA1 = "N_JumpA1";
const std::string s_ChibiTogeMotionJumpA2 = "N_JumpA2";
const std::string s_ChibiTogeMotionSurpriseA1 = "N_SurpriseA1";
const std::string s_ChibiTogeMotionBubbleA1 = "N_BubbleA1";

const std::string s_RivalNpc = "ライバルsp";
const std::string s_RivalChr = "ライバル";
const std::string s_RivalMotionWaitA1 = "N_WaitA1";
const std::string s_RivalMotionWaitA2 = "N_WaitA2";
const std::string s_RivalMotionWalkA1 = "N_WalkA1";
const std::string s_RivalMotionWalkA2 = "N_WalkA2";
const std::string s_RivalMotionRunA1 = "N_RunA1";
const std::string s_RivalMotionRunA2 = "N_RunA2";
const std::string s_RivalMotionDamageA2 = "N_DamageA2";
const std::string s_RivalMotionDownC1 = "N_DownC1";
const std::string s_RivalMotionEndureA1 = "N_EndureA1";
const std::string s_RivalMotionDownA1 = "N_DownA1";
const std::string s_RivalMotionWaitA1_2 = "N_WaitA1";
const std::string s_RivalMotionJumpA1 = "N_JumpA1";
const std::string s_RivalMotionJumpA2 = "N_JumpA2";
const std::string s_RivalMotionSurpriseA1 = "N_SurpriseA1";
const std::string s_RivalMotionBubbleA1 = "N_BubbleA1";

const std::string s_MinionNpc = "第三勢力部下sp";
const std::string s_MinionChr = "c_zako_n";
const std::string s_MinionAnim = "S_1";

// m_Flags of a puni.
const u32 PUNI_FLAG_ACTIVE = 0x400;
const u32 PUNI_FLAG_WIN_JUMP = 0x4000;  // PuniWinAttack makes it jump
const u32 PUNI_FLAG_RETSU = 0x80000;    // in a line (TogeMakeRetsu)
const u32 PUNI_FLAG_ROUTE = 0x100000;

// m_Flags2 of a puni.
const u32 PUNI_FLAG2_WIN = 1;

// One character of the puni system (punis, jabbis and the others): 0x290 bytes. Only the members
// the natives use are mapped.
struct Puni {
    u8 pad_0[0x8];
    u32 m_Flags;   // PUNI_FLAG_*
    u32 m_Flags2;  // PUNI_FLAG2_*
    s32 m_Mode;    // GetMode, SetMode
    u8 pad_14[0x18 - 0x14];
    s32 m_SubMode;  // GetSubMode: the step of the mode
    s32 m_Random;   // a per-character random number
    s32 m_Side;     // the line or side the character belongs to
    u8 pad_24[0x28 - 0x24];
    s32 m_Order;     // the place in its line
    s32 m_Anim;      // GetAnim, SetAnim
    s32 m_AnimTime;  // SetAnim sets 1000
    u8 pad_34[0x3c - 0x34];
    s32 m_JumpFrame;
    u8 pad_40[0x50 - 0x40];
    math::Vec3 m_Pos;
    math::Vec3 m_PrevPos;
    u8 pad_70[0x74 - 0x70];
    f32 m_RollSpeed;
    u8 pad_78[0x90 - 0x78];
    math::Vec3 m_Velocity;
    u8 pad_a0[0xb0 - 0xa0];
    f32 m_Speed;
    u8 pad_b4[0xbc - 0xb4];
    f32 m_Dir;  // GetDir, SetDir
    u8 pad_c0[0xc4 - 0xc0];
    f32 m_Roll;
    f32 m_RollScale;
    u8 pad_cc[0xd0 - 0xcc];
    f32 m_Radius;
    u8 pad_d4[0xec - 0xd4];
    f32 m_LeaderDistance;
    u8 pad_f0[0x110 - 0xf0];
    u64 m_StartTime;  // pouch::PouchData::fieldTime when a timed move started
    // The character it follows in a line, and the one following it.
    Puni* m_Leader;
    Puni* m_Follower;
    u8 pad_128[0x150 - 0x128];
    // The point of a route the character walks to, and the last one (see mri_03); a jump uses
    // m_RouteEnd as its landed flag.
    s32 m_RouteIndex;
    s32 m_RouteEnd;
    u8 pad_158[0x15c - 0x158];
    // A jump: y = m_JumpBaseY + t * (t * m_JumpA + m_JumpB).
    f32 m_JumpBaseY;
    f32 m_JumpA;
    f32 m_JumpB;
    u8 pad_168[0x170 - 0x168];
    // A timed move from m_MoveStart to m_MoveEnd.
    math::Vec3 m_MoveStart;
    math::Vec3 m_MoveEnd;
    u8 pad_190[0x1e0 - 0x190];
    // What the character does each frame, and how it moves.
    void (*m_StateFunc)(Puni* puni);
    void (*m_MoveFunc)(Puni* puni);
    u8 pad_1f0[0x258 - 0x1f0];
    s32 m_Hp;
    s32 m_MaxHp;
    u8 pad_260[0x290 - 0x260];
};
static_assert(sizeof(Puni) == 0x290, "Puni layout");

// The default m_MoveFunc (0x710083f150): the puni squad manager turns the character.
void MovePuniDefault(Puni* puni);
// Resets the character's motion (0x710083ec60).
void ResetPuni(Puni* puni);

// The characters: index 0 is unused, the player's side is 1 to PUNI_ALLY_COUNT, the enemies
// PUNI_ENEMY_FIRST onward.
const s32 PUNI_ALLY_COUNT = 102;
const s32 PUNI_ENEMY_FIRST = 110;
const s32 PUNI_ENEMY_COUNT = 100;

// The characters of the puni system (0x71025e1f68; the system's unit allocates them).
extern Puni* g_Punis;

// The state of the puni system (0x71025e1f98). Only the members the natives use are mapped.
struct PuniSystem {
    u8 pad_0[0x760];
    s32 m_Attack;  // AttackOn, AttackOff
    u8 pad_764[0x7d0 - 0x764];
    s32 m_WinState;
    u8 pad_7d4[0x7e0 - 0x7d4];
    // Where the winning punis come from and go (PuniWinAttack), and how fast.
    math::Vec3 m_WinStart;
    math::Vec3 m_WinEnd;
    u8 pad_800[0x820 - 0x800];
    f32 m_WinStartSpeed;
    f32 m_WinEndSpeed;
};

extern PuniSystem* g_PuniSystem;

// The milliseconds since `start` on the field clock.
inline s32 FieldMsecSince(u64 start) {
    nn::os::Tick tick = {static_cast<int64_t>(pouch::g_PouchData->fieldTime - start)};
    return nn::os::ConvertToTimeSpan(tick).m_NanoSeconds / 1000000;
}

// A random number from `min` to `max`.
inline f32 RandRange(f32 min, f32 max) {
    std::uniform_int_distribution<s32> dist(0, 0x7fff);
    return min + (max - min) * (dist(math::g_RandomEngine) / 32767.0f);
}
// The floor switch that sinks under the punis' weight (mri_02, mri_14).
struct SwitchWork {
    s32 m_State;   // cleared with the others when the script starts the switch
    f32 m_Weight;  // setPuniWeight: the number of punis on it
    f32 m_Target;  // how deep the weight would push it
    f32 m_Depth;   // how deep it is; getSwitch: on at 1
    f32 m_BaseY;   // the switch object's height at rest
};

// 0x71025e1f38. Hidden: main reaches it directly from the natives.
extern __attribute__((visibility("hidden"))) SwitchWork* g_SwitchWork;

}  // namespace mri
