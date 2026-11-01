#pragma once

// The battle's fixed data tables (wld::btl::data, RTTI names from snd::fnd::StringFind
// instances). Only the members the natives use are mapped.

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace btl {
namespace data {

// The fixed data of a unit kind.
struct UNITDATA {
    u8 pad_0[0x3c];
    // The coins a defeated unit drops: m_CoinBase, plus one per roll of m_CoinRolls that
    // falls below m_CoinRate (out of 100).
    u32 m_CoinRolls;
    s32 m_CoinRate;
    s32 m_CoinBase;
    u8 pad_48[0x4c - 0x48];
    s32 m_RenzokuCount;
    u8 pad_50[0xc0 - 0x50];
    f32 m_KageNukeOffsetX;
    f32 m_KageNukeOffsetY;
    u8 pad_c8[0x11c - 0xc8];
    s32 m_ItemStealSuccessGaugeWidth;
    math::Vec3 m_StarPointDispOffset;
    u8 pad_130[0x158 - 0x130];
    const char* m_DeadSound;
};

// The fixed data of one part of a unit kind.
struct UNITPARTSFIXDATA {
    s32 m_Id;
    u8 pad_4[0x50 - 0x4];
    s32 m_JumpOffset;
    s32 m_HammerOffset;
};

// A unit's resistances.
struct REGISTSTATUS {
    u8 pad_0[0x40];
    s32 m_Blow;
};

}  // namespace data
}  // namespace btl
}  // namespace wld
