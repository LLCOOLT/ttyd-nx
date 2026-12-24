#pragma once

// The game's user-interface objects: a 0x120-byte object created at start-up; it holds the HUD's
// items.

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

/** The index of icon `name` in the HUD icon archive. */
s32 IconGetIndex(const char* name, bool);

class Balloon;
class MonosiriBalloon;

/** The HUD: the items it runs every frame (status bar, windows, balloons) and the layers it keeps by name. */
class Manager {
public:
    typedef nn::util::IntrusiveList<Item, nn::util::IntrusiveListBaseNodeTraits<Item> > ItemList;

    // Starts the process "hud->main", which calls main every frame.
    Manager();

    // One frame of the HUD: the status bar's timers, then the items.
    void main();

    // A layer the manager keeps under `name`, created on first use.
    Layer* addBind(const char* name);
    // The layer kept under `name`, or null.
    Layer* findBind(const char* name);
    // Releases the layer kept under `name` and forgets it.
    void removeBind(const char* name);
    // Releases and deletes every layer.
    void clearBinds();
    // Opens the pause menu on `page`, and on its item page at the item `item`.
    void openMenu(s32 page);
    void openItemMenu(const as::string& item);
    // The party, item, badge and journal pages from the field's shortcuts (`this` is not read, names
    // invented).
    void openPartyMenu();
    void openItemMenu();
    void openBadgeMenu();
    void openJournalMenu();
    // Binds texture `texture` of the HUD's icon archive (m_Files[0]) to the samplers called `sampler` of
    // every material of `model`.
    void setIconTexture(void* model, const char* sampler, const char* texture);
    // Binds texture `texture` of that archive to the samplers called `sampler` of the material `material`.
    void setIconTexture(void* model, const char* material, const char* sampler, const char* texture);
    // Deletes the items and forgets the item pointers.
    void reset();
    // Releases the files of m_FileLists and m_Files.
    void releaseFiles();
    // Opens the pictures of gallery page `index` (0 to 9) as m_Files[2].
    void loadIconFile(u32 index);
    // The texture called `name` of `file`, or null.
    void* findTexture(void* file, const char* name);
    // Binds texture `texture` of `file` to the samplers called `sampler` of every material of `model`.
    void bindTexture(void* model, const char* sampler, const char* texture, void* file);
    // The name of the texture of icon `icon` in the icon archive, the large ring for the small one when
    // `large`.
    const char* getIconTextureName(const char* icon, bool large);
    // Opens the two icon archives and makes the items of the HUD that are always there.
    void loadFiles();

    // Cleared by the constructor; no code seen so far reads it.
    u64 pad_0 = 0;
    // Files the manager holds.
    std::vector<fs::File*> m_FileLists[2];  // 0x08
    fs::File* m_Files[3] = {};              // 0x38
    ItemList m_Items;                       // 0x50: the items that run every frame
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
    PartySelect* m_PartySelect = nullptr;  // 0xd0
    hud::Incoming* m_MailNotice = nullptr;  // 0xd8
    hud::SaveEffect* m_SaveEffect = nullptr;  // 0xe0: shown while the game is saved
    // Set once every item has prepared.
    bool m_ItemsPrepared = false;  // 0xe8
    s32 pad_ec = 0;
    // The status bar's timers in frames (main).
    s32 m_StatusTimer = 0;  // 0xf0: until the bar comes in because Mario stands still
    s32 m_CoinTimer = 0;    // 0xf4: counts down from 120 when the number of coins changed
    s32 m_CoinSeen = 0;     // 0xf8: the coins main saw last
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

/** The HUD's manager. (ui::Manager is another class, the owner of the scene nodes: ui/ui.h.) */
extern hud::Manager* g_Manager;

}  // namespace ui
