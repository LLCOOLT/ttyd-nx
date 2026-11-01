#pragma once

// The staff credits (RTTI ui::staffcredit::Manager, a process named "StaffCreditsMgr"; its code
// is the unit at 0x71008bad0c). The script reads the credit being shown through it. Only the
// members the natives use are mapped.

#include <string>
#include <vector>

#include "sys/proc/proc.h"
#include "types.h"

namespace ui {
namespace staffcredit {

// One entry of the credits (0x58 bytes).
struct Credit {
    f32 startTime;
    s32 type;
    std::string label;
    s32 location;
    f32 speed;
    // Where the entry moves (2D); startFrame and appearRate are read from the same place.
    f32 start[2];
    f32 end[2];
    f32 lifeTime;
    f32 rotZ;
    f32 scale;
    // The scale in region 1's layout.
    f32 scaleRegion1;
    f32 baseX;
    s32 align;
    s32 moveType;
    s32 animeChannel;
};

class Manager : public sys::proc::Proc {
public:
    // The name the manager runs under.
    static constexpr const char* NAME = "StaffCreditsMgr";

    u8 pad_48[0x64 - sizeof(sys::proc::Proc)];
    s32 m_CurrentId;
    u8 pad_68[0x74 - 0x68];
    s32 m_Region;
    Credit* m_Current;
    std::vector<Credit> m_Credits;
    f32 m_ScrollSpeed;
    u8 pad_9c[0xa8 - 0x9c];
    f32 m_CenterSpace;
    f32 m_Time;
    u8 pad_b0[0x12c - 0xb0];
    bool m_UseDebugRegion;
};

}  // namespace staffcredit
}  // namespace ui
