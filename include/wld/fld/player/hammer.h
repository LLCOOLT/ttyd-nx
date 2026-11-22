#pragma once

// Mario's hammer (the object at Player + 0x1020; the class has no RTTI). Only what the hit natives
// read is mapped.

#include <string>

#include "math/vector.h"
#include "types.h"

namespace wld {
namespace fld {
namespace player {

// Bits of Hammer::m_HitFlags.
const u8 HAMMER_HIT = 0x4;  // hit::IsHammerHitAny

class Hammer {
public:
    u8 pad_0[0x40];
    u8 m_HitFlags;            // 0x40 (HAMMER_*)
    u8 pad_41[0x50 - 0x41];
    math::Vec3 m_HitNormal;   // 0x50 (hit::GetHammerHitNormal)
    math::Vec3 m_HitPos;      // 0x60 (hit::GetHammerHitPos)
    u8 pad_70[0xd4 - 0x70];
    f32 m_SwingTime;          // 0xd4: positive while the hammer swings (hit::IsHammerSwingAny)
    u8 pad_d8[0xe6 - 0xd8];
    bool m_Kept;              // 0xe6: left out when its state ended (STOP_KEEP_HAMMER)
    u8 pad_e7;
    std::string m_HitNode;    // 0xe8: the mesh the hammer hit (hit::GetHammerHitNode)
};

}  // namespace player
}  // namespace fld
}  // namespace wld
