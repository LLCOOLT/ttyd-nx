#pragma once

// The "new mail" notice (its show is ui::hud::Incoming's).

#include "types.h"

namespace ui {

class MailNotice {
public:
    // Shows the notice for mail `id`.
    void show(const char* id);

    u8 pad_0[0x1f4];
    // Set while a cut scene shows the notice (StartDemoIncomingMail).
    s32 m_DemoMode;
};

}  // namespace ui
