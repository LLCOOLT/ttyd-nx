#pragma once

// The game's user-interface objects: a 0x120-byte object created at start-up; it holds the HUD's
// items. Only the members the natives use are mapped.

#include "types.h"
#include "ui/hud/items.h"
#include "ui/hud/select_window.h"
#include "ui/mail_notice.h"

namespace ui {

class Layer;

namespace hud {

// The class is ui::hud::Manager: the std::function lambdas of its addBind are named
// ui::hud::Manager::addBind(char const*)::$_0.
class Manager {
public:
    // A layer the manager keeps under `name`, created on first use (0x71006a3a50).
    Layer* addBind(const char* name);

    u8 pad_0[0x70];
    hud::Caption* m_Caption;
    u8 pad_78[0x80 - 0x78];
    hud::Explain* m_Explain;
    hud::UseItem* m_UseItem;
    u8 pad_90[0xa0 - 0x90];
    hud::KpaUI* m_KpaUI;
    hud::Status* m_Status;
    hud::Skip* m_Skip;
    hud::SelectWindow* m_SelectWindow;
    hud::Keyboard* m_Keyboard;
    hud::TouRanking* m_TouRanking;
    u8 pad_d0[0xd8 - 0xd0];

    MailNotice* m_MailNotice;
};

}  // namespace hud

using Manager = hud::Manager;

// 0x7102525050.
extern Manager* g_Manager;

}  // namespace ui
