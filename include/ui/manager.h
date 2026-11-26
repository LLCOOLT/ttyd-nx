#pragma once

// The game's user-interface objects: a 0x120-byte object created at start-up; it holds the HUD's
// items. Only the members the natives use are mapped.

#include <map>
#include <string>
#include <vector>

#include "types.h"
#include "ui/hud/items.h"
#include "ui/hud/select_window.h"
#include "ui/mail_notice.h"

namespace fs {
class File;
}

namespace ui {

class Layer;

namespace hud {

// The class is ui::hud::Manager: the std::function lambdas of its addBind are named
// ui::hud::Manager::addBind(char const*)::$_0.
class Manager {
public:
    typedef nn::util::IntrusiveList<Item, nn::util::IntrusiveListBaseNodeTraits<Item> > ItemList;

    // Starts the process "hud->main" that runs main() every frame (0x71006a1cfc).
    Manager();

    // One frame of the HUD (0x71006a1e90): the status bar's timers, then the items.
    void main();

    // A layer the manager keeps under `name`, created on first use (0x71006a3a50).
    Layer* addBind(const char* name);
    // The layer kept under `name`, or null (0x71006a3f4c).
    Layer* findBind(const char* name);
    // Releases the layer kept under `name` and forgets it (0x71006a4060).
    void removeBind(const char* name);
    // Releases and deletes every layer (0x71006a445c).
    void clearBinds();

    // Cleared by the constructor; no code seen so far reads it.
    u64 pad_0 = 0;
    // Files the manager holds, released by 0x71006a2300.
    std::vector<fs::File*> m_FileLists[2];  // 0x08
    fs::File* m_Files[3] = {};              // 0x38
    ItemList m_Items;                       // 0x50: the items main() runs
    u64 pad_60[2] = {};
    hud::Caption* m_Caption = nullptr;  // 0x70
    u64 pad_78 = 0;
    hud::Explain* m_Explain = nullptr;  // 0x80
    hud::UseItem* m_UseItem = nullptr;
    u64 pad_90 = 0;
    hud::Timer* m_Timer = nullptr;  // 0x98: the count-down's timer (sub::SetCountDownEvent)
    hud::KpaUI* m_KpaUI = nullptr;  // 0xa0
    hud::Status* m_Status = nullptr;
    hud::Skip* m_Skip = nullptr;
    hud::SelectWindow* m_SelectWindow = nullptr;
    hud::Keyboard* m_Keyboard = nullptr;
    hud::TouRanking* m_TouRanking = nullptr;
    u64 pad_d0 = 0;

    MailNotice* m_MailNotice = nullptr;  // 0xd8
    u64 pad_e0 = 0;
    // Set by main() once every item has prepared.
    bool m_ItemsPrepared = false;  // 0xe8
    s32 pad_ec = 0;
    // The status bar's timers in frames (main()).
    s32 m_StatusTimer = 0;     // 0xf0
    s32 m_MapChangeTimer = 0;  // 0xf4
    s32 m_MapId = 0;           // 0xf8
    u8 pad_fc[2] = {};
    bool pad_fe = false;
    bool m_StatusAuto = true;  // 0xff
    // The layers addBind created, by name.
    std::map<std::string, Layer*> m_Binds;  // 0x100
    u16 pad_118 = 0;
};

}  // namespace hud

using Manager = hud::Manager;

// 0x7102525050.
extern Manager* g_Manager;

}  // namespace ui
