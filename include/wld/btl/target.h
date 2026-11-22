#pragma once

// The table of units and parts a weapon can target (no RTTI; the GameCube version keeps it in
// BattleWork as `weapon_targets_work`). The detect and target-selection natives of btl::unit and
// btl::command read it.

#include "types.h"

namespace wld {
namespace btl {

const s32 WEAPON_TARGET_MAX = 74;

struct WeaponTarget {
    u8 pad_0[0x8 - 0x0];
    s32 m_UnitId;
    s32 m_PartsId;
    u8 pad_10[0x30 - 0x10];
};

struct WeaponTargetWork {
    WeaponTarget m_Targets[WEAPON_TARGET_MAX];
    u8 pad_de0[0xde8 - 0xde0];
    s32 m_TargetCount;
    // Indices into m_Targets, in selection order.
    s32 m_Order[WEAPON_TARGET_MAX];
    // The current position in m_Order.
    s32 m_Current;
    // The position of m_Current when GetSelectEnemy last ran.
    s32 m_Selected;
};

// The table (0x7102559ba0), reached directly from several btl units in main; the file that
// defines it is not decompiled.
extern __attribute__((visibility("hidden"))) WeaponTargetWork g_WeaponTargetWork;

}  // namespace btl
}  // namespace wld
