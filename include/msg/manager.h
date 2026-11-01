#pragma once

// The message system (msg::Manager, 0x7102525048 holds it). Only the members the natives read
// are mapped.

#include "types.h"

namespace msg {

class Manager {
public:
    u8 pad_0[0x52];
    // Debug: no balloons in cut scenes.
    bool m_DebugHideDemoBalloon;
    u8 pad_53[0xd0 - 0x53];
    // The frames a lecture message waits.
    s32 m_LectureWait;
};

extern Manager* g_Manager;

}  // namespace msg
