#pragma once

// The table of units and parts a weapon can target (no RTTI; the GameCube version keeps it in
// BattleWork as `weapon_targets_work`). The detect and target-selection natives of btl::unit and
// btl::command read it.

#include "types.h"

namespace wld {
namespace btl {
namespace data {
struct WEAPON;
}  // namespace data

const s32 WEAPON_TARGET_MAX = 74;

struct WeaponTarget {
    s32 m_UnitId;
    s32 m_PartsId;
    // Where the part is (SamplingEnemy), and where it is aimed at (moved by m_OffsetX).
    f32 m_Position[3];     // 0x08
    f32 m_AimPosition[3];  // 0x14
    s32 m_OffsetX;         // 0x20
    // The forward level of the aim position (0 to 48, frontmost 48).
    s32 m_ForwardLv;  // 0x24
    // Whether the aim position is not behind z -30 (SamplingEnemy); a part is only dropped for
    // a nearer part of the same depth class.
    s32 m_InFront;  // 0x28
    // -1 from SamplingEnemy; UNKNOWN: its reader.
    s32 m_Reserved;  // 0x2c
};
static_assert(sizeof(WeaponTarget) == 0x30, "WeaponTarget layout");
static_assert(offsetof(WeaponTarget, m_InFront) == 0x28, "WeaponTarget layout");

struct WeaponTargetWork {
    // The weapon sampled for (CommandWork::selectWeaponDecide).
    data::WEAPON* m_Weapon;
    WeaponTarget m_Targets[WEAPON_TARGET_MAX];  // 0x08
    s32 m_TargetCount;
    // Indices into m_Targets, in selection order.
    s32 m_Order[WEAPON_TARGET_MAX];
    // The current position in m_Order.
    s32 m_Current;
    // The position of m_Current when GetSelectEnemy last ran.
    s32 m_Selected;
    // The unit the weapon is the attack of (ChoiceSamplingEnemy weighs the targets from it).
    s32 m_AttackUnitId;  // 0xf1c
    // The side the weapon's targets are on (BTL_BELONG_*, the attacker's other side).
    s32 m_TargetBelong;  // 0xf20
    union {
        // The unit sampled for; negative for none (SamplingEnemy then leaves no target).
        s32 m_SamplingUnitId;  // 0xf24
        // FIXME: CommandWork::selectWeaponDecide and checkWeaponTargetNum store the weapon's
        // m_TargetFlags here (its sign bit would be the "none" above).
        u32 m_TargetFlags;
    };
    u32 m_AttackFlags;  // 0xf28: the weapon's m_AttackFlags
    // The side the weapon faces: its sign turns the forward levels round, and a part of a
    // first-row unit is moved by 300 times it.
    s32 m_Dir;  // 0xf2c
};
static_assert(sizeof(WeaponTargetWork) == 0xf30, "WeaponTargetWork layout");
static_assert(offsetof(WeaponTargetWork, m_Dir) == 0xf2c, "WeaponTargetWork layout");

// The table (0x7102559ba0), reached directly from several btl units in main; the file that
// defines it is not decompiled.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
extern __attribute__((visibility("hidden"))) WeaponTargetWork g_WeaponTargetWork;

// Fills `work` with every part the weapon of its unit can target, with each part's position and
// forward level (0x71004558c0, after GameCube TTYD's _btlSamplingEnemy).
void SamplingEnemy(WeaponTargetWork* work);
// Picks the unit and part to target from `work` by `flags` (0x71004567f0, after
// BattleChoiceSamplingEnemy).
void ChoiceSamplingEnemy(WeaponTargetWork* work, u32 flags, s32* unit, s32* parts);

}  // namespace btl
}  // namespace wld
