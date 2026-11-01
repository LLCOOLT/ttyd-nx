#pragma once

// The "new mail" notice (its show is ui::hud::Incoming's, 0x71009b1b1c unit; RTTI
// ui::hud::Incoming).

#include "types.h"

namespace ui {

class MailNotice {
public:
    // Shows the notice for mail `id` (0x71009b2b88).
    void show(const char* id);

    u8 pad_0[0x1f4];
    // Set while a cut scene shows the notice (StartDemoIncomingMail).
    s32 m_DemoMode;
};

}  // namespace ui
