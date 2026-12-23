#pragma once

// The game's user-interface objects: a 0x120-byte object created at start-up; it holds the HUD's
// items. Only the members the natives use are mapped.

#include <map>
#include <string>
#include <vector>

#include "types.h"
#include "ui/hud/items.h"
#include "ui/hud/select_window.h"

namespace as {
class string;
}  // namespace as

namespace fs {
class File;
}

namespace ui {

class Layer;

namespace hud {

// The index of icon `name` in the HUD icon archive (0x710096db60).
s32 IconGetIndex(const char* name, bool);

class Balloon;
class MonosiriBalloon;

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
    // Opens the pause menu on `page`, and on its item page at the item `item` (0x71006a345c,
    // 0x71006a372c; names invented).
    void openMenu(s32 page);
    void openItemMenu(const as::string& item);
    // The party, item, badge and journal pages from the field's shortcuts (0x71006a3514,
    // 0x71006a3674, 0x71006a37f0, 0x71006a3998; `this` is not read, names invented).
    void openPartyMenu();
    void openItemMenu();
    void openBadgeMenu();
    void openJournalMenu();
    // Binds texture `texture` of the HUD's icon archive (m_Files[0]) to the samplers called
    // `sampler` of every material of `model` (0x71006a2740; not decompiled yet, name invented).
    void setIconTexture(void* model, const char* sampler, const char* texture);
    // The same for the material `material` only (0x71006a251c).
    void setIconTexture(void* model, const char* material, const char* sampler, const char* texture);
    // Deletes the items and forgets the item pointers (0x71006a219c).
    void reset();
    // Releases the files of m_FileLists and m_Files (0x71006a2300).
    void releaseFiles();
    // Opens icon archive `index` (below 10) into m_FileLists (0x71006a2444).
    void loadIconFile(u32 index);
    // The texture called `name` of `file`, or null (0x71006a2968).
    void* findTexture(void* file, const char* name);
    // Binds the texture `texture` of `file` to the sampler `sampler` of material `material` of
    // `model` (0x71006a2a88).
    void bindTexture(void* file, const char* material, const char* sampler, void* model);
    // The name of the texture of icon `icon` in the icon archive, the large ring for the small
    // one when `large` (0x71006a2c98).
    const char* getIconTextureName(const char* icon, bool large);
    // Opens the HUD's files: the icon archives and Info_Access.bfres (0x71006a2d08).
    void loadFiles();

    // Cleared by the constructor; no code seen so far reads it.
    u64 pad_0 = 0;
    // Files the manager holds, released by 0x71006a2300.
    std::vector<fs::File*> m_FileLists[2];  // 0x08
    fs::File* m_Files[3] = {};              // 0x38
    ItemList m_Items;                       // 0x50: the items main() runs
    // The access balloon over Mario (player::EnableBalloonForceOff closes it).
    Balloon* m_Balloon = nullptr;                  // 0x60
    MonosiriBalloon* m_MonosiriBalloon = nullptr;  // 0x68
    hud::Caption* m_Caption = nullptr;  // 0x70
    hud::Telop* m_Telop = nullptr;  // 0x78
    hud::Explain* m_Explain = nullptr;  // 0x80
    hud::UseItem* m_UseItem = nullptr;
    hud::PuniCounter* m_PuniCounter = nullptr;  // 0x90 (mri::DispPuniNum)
    hud::Timer* m_Timer = nullptr;  // 0x98: the count-down's timer (sub::SetCountDownEvent)
    hud::KpaUI* m_KpaUI = nullptr;  // 0xa0
    hud::Status* m_Status = nullptr;
    hud::Skip* m_Skip = nullptr;
    hud::SelectWindow* m_SelectWindow = nullptr;
    hud::Keyboard* m_Keyboard = nullptr;
    hud::TouRanking* m_TouRanking = nullptr;
    u64 pad_d0 = 0;

    hud::Incoming* m_MailNotice = nullptr;  // 0xd8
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
static_assert(sizeof(Manager) == 0x120, "Manager layout");
static_assert(offsetof(Manager, m_Timer) == 0x98, "Manager layout");
static_assert(offsetof(Manager, m_Binds) == 0x100, "Manager layout");

}  // namespace hud

// 0x7102525050. (ui::Manager is another class, the owner of the scene nodes: ui/ui.h.)
extern hud::Manager* g_Manager;

}  // namespace ui
