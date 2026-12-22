#pragma once

// The layouts of the pause menu (the object at 0x710255c5a0, built by winModelInit and winOpen in
// unit ui/hud; its destructor is 0x7100476bb8). Member names follow the layout each member loads.
// Which members are arrays shows in the destructor (one base register per array) and in the
// unit's initialiser (0x7100493610), which keeps a loop only for the hundred item units.

#include "eft/effect.h"
#include "types.h"
#include "ui/layer.h"
#include "wld/res/res.h"

namespace wld {
namespace btl {
namespace data {
struct WEAPON;
}
}  // namespace btl
namespace fld {
namespace data {
struct UIMailData;
struct UIGallerySoundData;
}
}  // namespace fld
}  // namespace wld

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
extern __attribute__((visibility("hidden"))) const char* const g_WinPartyLocators[1 + WIN_PARTY_CHR_COUNT];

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
struct WinSoundTrack;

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
void winLogStarStoneCenterUpdate(WinWork* wp);  // wp is not read (main passes it)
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
void winModelHide(WinWork* wp);

// Hides the mail units that are shown (0x710048d70c).
void winMailUnitsHide(WinWork* wp);
// Sheet `sheet` is in place: the cursor finger shows, unless the sheet is a badge list without badges.
void winSheetIn(s32 sheet);
// Opens the item window with the letter book over a thin black fade (0x710048c090).
void winLugBookOpen(WinWork* wp);

// Records `row` as the selected unit of the badge (`list` 0) or recipe (1) log list
// (src/ui/hud/win_effect.cpp).
void winLogListSelect(s32 list, s32 row);
// Slides the log's window out with its sound (src/ui/hud/win_effect.cpp).
void winLogWindowSlideOut();
// Lets go of what the emitters of `effect` follow (src/ui/hud/win_effect.cpp).
void winEffectUnbind(eft::Effect* effect);
// Hides the log's pages and kills the star stones' effects (0x710048173c).
void winLogPagesHide(WinWork* wp);  // wp unused (main passes it)
// Shows the log's enemy list in its window (0x71004846f4).
void winLogEnemyListOpen(WinWork* wp);
// Opens the log's crystal star page with the stars found sparkling (0x7100481258).
void winLogStarStoneOpen(WinWork* wp);
// Whether every layout of the menu has loaded (0x710047ccb0).
bool winModelIsLoaded();
// Shows the menu's frame and tabs with their opening animations; the party and badge tabs are
// off until the story or the pouch opens them (0x710047f528).
void winMenuIn(WinWork* wp);
// Starts the menu's closing animations and hides the page on screen (0x710047fc50).
void winMenuOut(WinWork* wp);
// Puts the star power gauge of Mario's page at `maxSp` and `sp` hundredths (0x7100489d3c).
void winMarioSpAnim(WinWork* wp, s32 sp, s32 maxSp);
// Scroll the memo's star piece and shine sprite lists a quarter of the way towards row `row`
// (0x7100488154, 0x71004888d4), and the art and sound galleries' lists (0x7100ab11b0,
// 0x7100ab5360). Names invented in the drafting of ui/hud_3; not decompiled yet.
void winMemoStarPieceScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor);
void winMemoShineScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor);
void winArtGalleryScroll(WinWork* wp);
void winSoundGalleryScroll(WinWork* wp);

// The log's art gallery: its page opened (0x7100ab0b10), a picture shown (0x7100aaf780) and its
// zoom moving (0x7100ab0750). The mains return 0 while the page stays open.
void winLogArtOpen(WinWork* wp);
s32 winArtViewMain(WinWork* wp);
s32 winArtViewZoomMain(WinWork* wp);
// The log's sound gallery: its page opened (0x7100ab4cb0), the chapter choice (0x7100ab2f40),
// the chapter's list opened (0x7100ab2500) and run (0x7100ab3920); the mains return 0 while the
// page stays open.
void winLogSoundOpen(WinWork* wp);
s32 winSoundChapterMain(WinWork* wp);
void winSoundListOpen(WinWork* wp);
s32 winSoundListMain(WinWork* wp);
// The log's memo (src/wld/fld/maplink/ctrl/link_bero_door.cpp; names invented): whether page
// `page` scrolls (0x7100aa6d90), its pages slid in and out (0x7100aa6e10, 0x7100aa7700), page
// `page` shown (0x7100aa7e70), the mains of the pages, of the lists and of a piece's window
// (0x7100aa8260, 0x7100aa92d0, 0x7100aaa690; -2 closes the log's page), a scroll bar put back
// (0x7100aac970) and the page opened (0x7100aacc30).
bool winMemoCanScroll(WinWork* wp, s32 page);
void winMemoPagesIn(WinWork* wp, s32 page);
void winMemoPagesOut(WinWork* wp, s32 page);
void winMemoPageSet(WinWork* wp, s32 page);
s32 winMemoMain(WinWork* wp);
s32 winMemoListMain(WinWork* wp);
s32 winMemoDetailMain(WinWork* wp);
// The memo page set up: its texts, lists and scroll bars (0x7100aaafc0).
void winMemoSetup(WinWork* wp);
void winMemoOpen(WinWork* wp);
// The log's art gallery (the same file; names invented): the units of a row shown
// (0x7100aad3f0), a chapter's list opened (0x7100aad690), the chapter cursor moved
// (0x7100aadc00), the chapter choice (0x7100aade10), the page opened (0x7100aae8f0), the
// picture under the cursor marked seen (0x7100aaea10) and the list's main (0x7100aaeb90).
void winArtUnitsSet(WinWork* wp, s32 row);
void winArtListOpen(WinWork* wp);
s32 winGalleryCursorMove(WinWork* wp, s32 dx, s32 dy, bool all);
s32 winArtChapterMain(WinWork* wp);
s32 winArtGalleryOpen(WinWork* wp);
void winArtSeenSet(WinWork* wp);
s32 winArtListMain(WinWork* wp);
// The chapter the chapter buttons' cursor moves to by (`dx`, `dy`), two buttons to a row, from
// soundChapter; with `wrap` it wraps round (0x7100ab2d30).
s32 winSoundChapterCursorMove(WinWork* wp, s32 dx, s32 dy, bool wrap);
// Whether tune `sound` cannot be played: an arranged list's tune held by both lists, or one whose
// flag is not set yet (0x7100ab1600).
bool winSoundIsLocked(WinWork* wp, const wld::fld::data::UIGallerySoundData* sound);
// The player's next play mode, with its tunes sorted or shuffled for it (0x7100ab1650).
void winSoundPlayModeChange(WinWork* wp);
// Plays `track` on the music box (0x7100ab1890).
void winSoundTrackPlay(const wld::fld::data::UIGallerySoundData* sound);
// Moves the player `step` tunes on from the one playing (0x7100ab18c0).
void winSoundTrackChange(WinWork* wp, s32 step);
// Moves the selected tune button to `button` (0x7100ab1e70).
void winSoundButtonSelect(WinWork* wp, s32 button);
// Shows the tune buttons for the rows from `top` (0x7100ab2070).
void winSoundButtonsUpdate(WinWork* wp, s32 top);
// Clears the new mark of the tune under the cursor (0x7100ab3800).
void winSoundNewClear(WinWork* wp);
// Puts the tattle log's enemy model back to its idle animation (0x710099b540) and the art
// gallery's picture viewer away (0x7100aad240), as the log closes. Names invented in the drafting
// of ui/hud_3; not decompiled yet.
void winLogMonosiriExit(WinWork* wp);
void winArtViewExit(WinWork* wp);  // wp unused (main passes it)
// Whether the log's recipe page can be opened (0x710099fc10; name invented in the drafting of
// ui/hud_3, not decompiled yet).
bool winLogFoodEnabled(WinWork* wp);
// Opens the item window at `pos` with nothing in it (0x710048bd6c), and hides what it showed
// once its animation has ended, or at once (0x710048bef4).
void winItemWindowOpen(WinWork* wp, math::Vec3 pos);
void winItemWindowClose(WinWork* wp, bool now);

// Stops the log's sounds, the first one last (0x71004834fc).
void winLogVoicesStop(WinWork* wp);
// Closes the log's window, fades the menu's effects and stops the log's sounds (0x71004836bc).
void winLogWindowOut(WinWork* wp);  // wp is not read (main passes it)

// Clears the menu's work for a new map (0x710047751c).
void winReInit(WinWork* wp);
// Fades out the thin black fade (0x7100477e60).
void winFadeThinOut();
// Runs the menu's layouts for a frame (0x710047bf70).
void winModelUpdate();
// Whether the menu may open now (0x710047eb60).
bool winCanOpen();
// The menu's frame, called by the field manager (0x710047ec50).
void winMain();
// Where locator `lct` of part `part` of menu `menu`'s layout is (0x710047f2d0).
// Where locator `lct` of part `part` of menu `menu`'s layout is (0x710047f2d0).
math::Vec3 winGetLocatorPos(WinWork* wp, s32 menu, const char* part, const char* lct);
// The width message `msgLabel` prints on node `node` of `part` of `layer`, with a text
// (0x7100480b18) or two values (0x7100480db4).
s32 winCalcTextWidth(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                     const char* text);
s32 winCalcTextWidth(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                     s32 value0, s32 value1);
// The same on a layer that may not be built yet (0 then); inlined at every use in main.
s32 winSetPartText(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                   const char* text);
s32 winSetPartText(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                   s32 value0, s32 value1);
// Layer::playAnim and playPartAnim on the layout of menu `menu`; inlined at every use in main.
void winMenuPlayAnim(WinWork* wp, s32 menu, const char* anim, s32 channel, bool force, bool sync, bool stop);
void winMenuPlayPartAnim(WinWork* wp, s32 menu, const char* part, const char* anim, s32 channel, bool force,
                         bool sync, bool stop);
// The weapon called `name`, null when there is none; inlined at every use in main.
const wld::btl::data::WEAPON* winGetWeapon(const char* name);
// The crystal stars' names (0x7100ecf9d0), and the star page's name of star `stone` from its
// first or second message (0x71004838b8).
extern const char* const g_WinStoneNames[WIN_STONE_COUNT];
void winLogStarStoneNameSet(WinWork* wp, s32 stone, bool first);
// Turns the star page's crystal stars to `angle` (0x7100484038).
void winLogStarStonePlace(WinWork* wp, f32 angle);
// Prints a message on node `node` ("part/node") of `layer`: alone (0x71004848c0), with a value
// (0x7100484b60) or with a text (0x7100483aa0).
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel);
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel, s32 value);
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel, const std::string& text);
// The tattle log's thumbnail of enemy `enemy`, -1 for unknown (0x7100484f50).
void winLogEnemyThumbSet(WinWork* wp, s32 enemy);
// The preview of row `row` of the badge (`list` 0) or recipe (1) log list (0x71004850f4).
void winLogListPreviewSet(WinWork* wp, s32 list, s32 row);
// Scrolls the badge or recipe log list towards `row` (0x7100485e78).
void winLogListScroll(WinWork* wp, s32 list, f32* scroll, s32* top, s32 row, s32 cursor, s32 count,
                      s32 visible, s32 rows);


// ---- 0x710048612c to 0x7100490000 (src/ui/hud.cpp).

// Shows the units of the badge (`list` 0) or recipe (1) log list from row `top` of `columns`
// (0x710048612c), and the preview of item `id` (0x710048693c).
void winLogListUnitsUpdate(WinWork* wp, s32 list, s32 top, s32 columns);
void winLogListPreviewShow(WinWork* wp, s32 id);
// Opens the log's memo page with its lists' first titles (0x7100486e24).
void winLogMemoOpen(WinWork* wp);
// The memo's texts: printed (squeezed to the memo with `fit`; 0x71004873e4), set as a text box
// (0x71004876cc), and the height of a text (0x7100487808).
void winMemoPrintText(WinWork* wp, const std::string& node, const std::string& label, math::Vec3 pos,
                      s32 width, s32 height, const char* label2, bool fit);
void winMemoTextBox(WinWork* wp, const std::string& node, const std::string& label, math::Vec3 origin,
                    s32 option0, s32 option1, const std::string& style);
f32 winMemoTextHeight(WinWork* wp, const std::string& node, const std::string& label);
// The memo's star piece and shine sprite lists: their buttons from row `top` (0x7100487ad4,
// 0x7100487e14) and their scrolling (0x7100488154, 0x71004888d4).
void winMemoStarPieceButtonsUpdate(WinWork* wp, s32 top);
void winMemoShineButtonsUpdate(WinWork* wp, s32 top);
void winMemoStarPieceListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor);
void winMemoShineListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor);
// Whether every star piece or shine sprite of chapter `chapter` is found, once the chapter is
// over (0x710048960c, 0x710048966c).
bool winMemoStarPieceChapterComplete(WinWork* wp, s32 chapter);
bool winMemoShineChapterComplete(WinWork* wp, s32 chapter);
// Whether chapter `chapter` of the sound gallery has a tune not heard yet (0x71004896cc).
bool winSoundGalleryHasNew(WinWork* wp, s32 chapter);
// The badge menu's BP gauge, `on` BP worn of `off` (0x7100489874).
void winBadgeBpGauge(WinWork* wp, s32 on, s32 off);
// Shows item `id` on unit `unit` at `pos` with its name printed on `node` from `label`, grey
// when not `enabled` (0x7100489ea8).
void winItemUnitSet(WinWork* wp, s32 index, math::Vec3 pos, s32 id, Layer* unit, const char* node,
                    const char* label, bool enabled);
// The name of the pouch's item in slot `slot`; inlined into the item menu at link time.
const std::string& winHaveItemName(s32 slot);
// Shows item `id` at `pos` on unit `index` of the item menu's list `list`; inlined into the item menu
// at link time.
void winItemListUnitSet(WinWork* wp, s32 list, s32 index, const math::Vec3& pos, s32 id);
// Shows or hides the badge units of the badge menu and the badge window (0x710048a3e0).
void winBadgeUnitsShow(WinWork* wp, bool show);
// Shows badge `id` on badge unit `index` (0x710048b5d8).
void winBadgeUnitSet(WinWork* wp, s32 index, math::Vec3 pos, s32 id, bool window, s32 bp, bool equipped,
                     bool disabled, bool selected, bool isNew);
// The mail list: its units set up (0x710048c398), their opened and new marks from mail `top`
// (0x710048ca6c) and the item menu's count of unread letters (0x710048cbe4).
void winMailUnitsSet(WinWork* wp);
void winMailStatesUpdate(WinWork* wp, s32 top);
void winMailUnreadUpdate();
// The open letter: opened (0x710048e824), closed (0x710048f758), scrolled (0x710048f7e8), and
// how far it scrolls (0x710048ff64).
void winMailOpen(WinWork* wp, const wld::fld::data::UIMailData* mail, s32 top, s32 row, s32 cursor);
void winMailClose(WinWork* wp);
void winMailScroll(WinWork* wp, const wld::fld::data::UIMailData* mail, f32 scroll);
f32 winMailScrollMax(WinWork* wp, const wld::fld::data::UIMailData* mail);

}  // namespace hud
}  // namespace ui
