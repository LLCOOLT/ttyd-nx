#pragma once

// The layouts of the pause menu (the object at 0x710255c5a0, built by winModelInit and winOpen in
// unit ui/hud; its destructor is 0x7100476bb8). Member names follow the layout each member loads.
// Which members are arrays shows in the destructor (one base register per array) and in the
// unit's initialiser (0x7100493610), which keeps a loop only for the hundred item units.

#include "eft/effect.h"
#include "types.h"
#include "ui/layer.h"
#include "wld/res/res.h"

namespace ui {
namespace hud {

// The menus that the pause menu's tabs open, in tab order.
enum WinMenu {
    WIN_MENU_MARIO = 0,
    WIN_MENU_PARTY = 1,
    WIN_MENU_ITEM = 2,
    WIN_MENU_BADGE = 3,
    WIN_MENU_LOG = 4,
    WIN_MENU_SETTING = 5,
    WIN_MENU_COUNT = 6,
};

const s32 WIN_ITEM_UNIT_COUNT = 50;
const s32 WIN_BADGE_UNIT_COUNT = 12;
const s32 WIN_MAIL_UNIT_COUNT = 8;
const s32 WIN_LOG_BUTTON_COUNT = 8;
const s32 WIN_LOG_LIST_UNIT_COUNT = 35;
const s32 WIN_MEMO_BUTTON_COUNT = 10;
const s32 WIN_GALLERY_BUTTON_COUNT = 10;
const s32 WIN_ART_UNIT_COUNT = 12;
const s32 WIN_SOUND_BUTTON_COUNT = 7;
const s32 WIN_PARTY_CHR_COUNT = 7;
const s32 WIN_STONE_COUNT = 7;

// The party menu's locators for the partners, by party id ("None" for id 0).
extern const char* const g_WinPartyLocators[1 + WIN_PARTY_CHR_COUNT];

// One of the seven effects the menu started, at the end of WinModel: an effect and its id, as
// eft::Handle keeps them.
struct WinSlot {
    bool isValid() const { return ptr != nullptr && ptr->m_Id == count; }

    eft::Effect* ptr = nullptr;
    s32 count = 0;
    u64 pad_10;
};

struct WinModel {
    // Cleared by the constructor; no code seen so far reads them.
    u64 pad_0[2] = {};
    Layer m_Common;                                    // 0x10: MainMenu_Common
    Layer m_Menus[WIN_MENU_COUNT];                     // 0x170: MainMenu_Mario ... MainMenu_Setting
    Layer pad_9b0;
    Layer m_CursorFinger;                              // 0xb10
    // MainMenu_Item_Unit, by item menu list: the items (0xc70), then the important things (0x5130).
    Layer m_ItemUnits[2][WIN_ITEM_UNIT_COUNT];
    Layer m_BadgeUnits[WIN_BADGE_UNIT_COUNT];          // 0x95f0: MainMenu_Badge_Unit
    Layer m_BadgeWindowUnits[WIN_BADGE_UNIT_COUNT];    // 0xa670: the same, in Wdw_Badge
    Layer m_ItemWindow;                                // 0xb6f0: Wdw_Common
    Layer m_LugBook;                                   // 0xb850: Wdw_LUGbook
    Layer m_MailUnits[WIN_MAIL_UNIT_COUNT];            // 0xb9b0: Unit_Mail
    Layer m_MailOpenWindow;                            // 0xc4b0: MainMenu_Mail_OpenWdw
    Layer m_LogWindow;                                 // 0xc610: Wdw_Common
    Layer m_LogButtons[WIN_LOG_BUTTON_COUNT];          // 0xc770: Btn_Common_Log
    Layer m_LogMap;                                    // 0xd270: MainMenu_Log_Map
    Layer m_LogMapWorld;                               // 0xd3d0: MainMenu_Log_Map_World
    Layer m_LogStarStone;                              // 0xd530: MainMenu_Log_StarStone
    Layer m_LogListEnemy;                              // 0xd690: MainMenu_Log_List_Enemy
    Layer m_LogList;                                   // 0xd7f0: MainMenu_Log_List
    Layer m_LogListUnits[WIN_LOG_LIST_UNIT_COUNT];     // 0xd950: MainMenu_Log_List_Unit
    Layer m_LogMemo;                                   // 0x10970: MainMenu_Log_Memo
    Layer m_MemoStarPieceButtons[WIN_MEMO_BUTTON_COUNT];  // 0x10ad0: MainMenu_Log_Memo_Btn
    Layer m_MemoShineButtons[WIN_MEMO_BUTTON_COUNT];      // 0x11890
    Layer m_LogGallery;                                // 0x12650: MainMenu_Log_Gallery
    Layer m_GalleryButtons[WIN_GALLERY_BUTTON_COUNT];  // 0x127b0: Btn_Common_Gallery
    Layer m_ArtUnits[WIN_ART_UNIT_COUNT];              // 0x13570: Unit_ArtGallery
    Layer m_SystemKey;                                 // 0x145f0: Info_System_Key
    Layer m_SoundButtons[WIN_SOUND_BUTTON_COUNT];      // 0x14750: Btn_Select_SoundGallery
    Layer m_SettingWindow;                             // 0x150f0: Wdw_Common
    Layer m_SettingVibe;                               // 0x15250: Wdw_Setting_Vibe
    Layer m_SettingBright;                             // 0x153b0: Wdw_Setting_Bright
    Layer m_Fade;                                      // 0x15510: Fade
    Layer m_FrontFade;                                 // 0x15670: Fade
    Layer m_MarioChr;                                  // 0x157d0: Menu_Chr_Mario(_Dot)
    // Menu_Chr_*, by party id (0x15930); the first is not used.
    Layer m_PartyChrs[1 + WIN_PARTY_CHR_COUNT];
    Layer m_LevelUpMarioChr;                           // 0x16430: Menu_Chr_Mario(_Dot)
    Layer m_Stones[WIN_STONE_COUNT];                   // 0x16590: Menu_Model_Stone
    // Two resources the menu holds. They are separate members: main addresses each from its
    // own base.
    wld::res::ResHandle m_Res0;                        // 0x16f30
    wld::res::ResHandle m_Res1;                        // 0x16f50
    WinSlot m_Slots[7];                                // 0x16f70
};
static_assert(sizeof(WinModel) == 0x17020, "WinModel layout");
static_assert(offsetof(WinModel, m_CursorFinger) == 0xb10, "WinModel layout");
static_assert(offsetof(WinModel, m_ItemWindow) == 0xb6f0, "WinModel layout");
static_assert(offsetof(WinModel, m_LogMemo) == 0x10970, "WinModel layout");
static_assert(offsetof(WinModel, m_Fade) == 0x15510, "WinModel layout");
static_assert(offsetof(WinModel, m_Stones) == 0x16590, "WinModel layout");

extern __attribute__((visibility("hidden"))) WinModel g_WinModel;

// Loads the pause menu's layouts (0x7100477ea0), and the character and crystal-star models of an
// opening menu (0x710047b790).
void winModelInit();
void winOpen();

struct WinWork;

// Releases the character and crystal-star models winOpen loaded and kills the stars' effects
// (0x710047e630).
void winOpenFinalize();
// Releases every layout of the menu, the HUD manager's binds, the shop and item-locator
// processes, the keyboard and the Tou ranking window (0x710047da50).
void winModelFinalize();

// Plays the turning sound of crystal star `stone` and the star page's choice sound (0x7100483404).
void winLogStarStoneVoice(WinWork* wp, s32 stone);
// Moves the selection of the tattle log's enemy numbers from `prev` to `next`, -1 for none
// (0x7100484808).
void winLogEnemyCursorAnim(WinWork* wp, s32 prev, s32 next);
// Moves the selected unit of the badge (`list` 0) or recipe (1) log list to `row` (0x7100486848).
void winLogListCursorAnim(WinWork* wp, s32 list, s32 row);
// Moves the selected button of the memo's star piece and shine sprite lists to `index`
// (0x7100488814, 0x7100488fbc).
void winMemoStarPieceSelect(WinWork* wp, s32 index);
void winMemoShineSelect(WinWork* wp, s32 index);

// Records where the crystal star page's centre locator is, while the page is shown
// (0x7100483f38).
void winLogStarStoneCenterUpdate();
// Records `pos` as that centre unless it is the same or not a number; one off the screen is
// clamped (0x7100480a7c).
void winLogStoneCenterSet(WinWork* wp, const nn::util::Vector3f& pos);
// Scrolls the mail list a quarter of the way towards row `row` and places the mail units; when
// the first row shown changes, refreshes the list and selects `cursor` (0x710048daf4).
void winMailListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor);
// Moves the selected mail unit to `index` (0x710048e76c).
void winMailUnitSelect(WinWork* wp, s32 index);
// Puts the scroll bar of the log's list (0x7100486708) or of the memo's list on locator `part`
// (0x710048798c) at row `top` of `count`, `visible` rows shown.
void winLogListScrollBar(WinWork* wp, s32 top, s32 count, s32 visible);
void winMemoScrollBar(WinWork* wp, const std::string& part, s32 top, s32 count, s32 visible);

// The chapter the story is in, 1 to 9, and 10 once the last one has ended (0x710048907c); the
// same counted by the events that open each chapter's gallery entries (0x7100489344).
s32 winGetChapter();
s32 winGetGalleryChapter();

// Hides the menu's frame, fades, pages and item units (0x710047fe50).
void winModelHide();

// Hides the mail units that are shown (0x710048d70c).
void winMailUnitsHide();
// Opens the item window with the letter book over a thin black fade (0x710048c090).
void winLugBookOpen();

// Records `row` as the selected unit of the badge (`list` 0) or recipe (1) log list
// (src/ui/hud/win_effect.cpp).
void winLogListSelect(s32 list, s32 row);
// Lets go of what the emitters of `effect` follow (src/ui/hud/win_effect.cpp).
void winEffectUnbind(eft::Effect* effect);
// Hides the log's pages and kills the star stones' effects (0x710048173c).
void winLogPagesHide();
// Shows the log's enemy list in its window (0x71004846f4).
void winLogEnemyListOpen();
// Opens the log's crystal star page with the stars found sparkling (0x7100481258).
void winLogStarStoneOpen();
// Whether every layout of the menu has loaded (0x710047ccb0).
bool winModelIsLoaded();
// Shows the menu's frame and tabs with their opening animations; the party and badge tabs are
// off until the story or the pouch opens them (0x710047f528).
void winMenuIn(WinWork* wp);
// Starts the menu's closing animations and hides the page on screen (0x710047fc50).
void winMenuOut(WinWork* wp);
// Puts the star power gauge of Mario's page at `maxSp` and `sp` hundredths (0x7100489d3c).
void winMarioSpAnim(WinWork* wp, s32 sp, s32 maxSp);
// Opens the item window at `pos` with nothing in it (0x710048bd6c), and hides what it showed
// once its animation has ended, or at once (0x710048bef4).
void winItemWindowOpen(WinWork* wp, const math::Vec3& pos);
void winItemWindowClose(WinWork* wp, bool now);

// Stops the log's sounds, the first one last (0x71004834fc).
void winLogVoicesStop(WinWork* wp);
// Closes the log's window, fades the menu's effects and stops the log's sounds (0x71004836bc).
void winLogWindowOut();

}  // namespace hud
}  // namespace ui
