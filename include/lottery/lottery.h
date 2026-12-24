#pragma once

// The lottery of Rogueport's lottery shop, kept in the pouch (pouch::PouchData::lottery). The
// script namespace `lottery` registers it as the reference type `Lottery`; the member names are
// the script's property names.

#include "types.h"

namespace lottery {

// The ways the lottery is checked (indices of Lottery::accesstime).
const s32 LOTTERY_ACCESS_TYPE_TALK = 0;
const s32 LOTTERY_ACCESS_TYPE_KEIJIBAN = 1;
const s32 LOTTERY_ACCESS_TYPE_COUNT = 2;

// Lottery::flag bits.
const s32 LOTTERY_FLAG_Init = 1;
const s32 LOTTERY_FLAG_Buy = 2;
const s32 LOTTERY_FLAG_Error = 4;
const s32 LOTTERY_FLAG_ReBuy = 8;
const s32 LOTTERY_FLAG_TodayFirst = 0x10;
const s32 LOTTERY_FLAG_ATARI_1 = 0x1000;
const s32 LOTTERY_FLAG_ATARI_2 = 0x2000;
const s32 LOTTERY_FLAG_ATARI_3 = 0x4000;
const s32 LOTTERY_FLAG_ATARI_4 = 0x8000;

class Lottery {
public:
    /** When the lottery was last checked in the way `index` (LOTTERY_ACCESS_TYPE_*), and setting it. */
    u64 get_accesstime(s32 index) const;
    void set_accesstime(s32 index, u64 v);

    u16 flag;  // LOTTERY_FLAG_*
    u8 pad_2[0x8 - 0x2];
    u64 todaytime;
    s16 todaynum;
    u8 pad_12[0x18 - 0x12];
    u64 buytime;
    s16 buynum;
    // The winning numbers.
    s16 first;
    s16 second;
    s16 third;
    s16 forth;
    u8 pad_2a[0x30 - 0x2a];
    // The save data keeps four (pouch::PouchData's serialize).
    u64 accesstime[4];

    // Hands every field to a save archive (include "pouch/serialize.h" to use it).
    template <class Archive>
    void serialize(Archive& archive);
};
static_assert(sizeof(Lottery) == 0x50, "Lottery layout");

}  // namespace lottery
