#pragma once

// The layouts of the pause menu, built by winModelInit and winOpen (src/ui/hud/win_main.cpp). The members are named
// after the layouts they load.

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
}  // namespace data
}  // namespace fld
}  // namespace wld

namespace ui {
namespace hud {

/** The menus that the pause menu's tabs open, in tab order. */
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

/** The party menu's locators for the partners, by party id ("None" for id 0). */
// Kept (possibly original): hidden visibility, here and below: the original reaches it as from its own file.
extern __attribute__((visibility("hidden"))) const char* const g_WinPartyLocators[1 + WIN_PARTY_CHR_COUNT];

/**
 * One of the seven effects the menu started, at the end of WinModel: an effect and its id, as eft::Handle
 * keeps them.
 */
struct WinSlot {
    // Whether the effect is still the one that was started.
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
    Layer m_LogMapMarioChr;                            // 0x16430: Menu_Chr_Mario(_Dot), on the log's map
    Layer m_Stones[WIN_STONE_COUNT];                   // 0x16590: Menu_Model_Stone
    // Two resources that the menu holds.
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

/** Loads the pause menu's layouts, and the character and crystal-star models of an opening menu. */
void winModelInit();
void winOpen();

struct WinWork;
struct WinSoundTrack;

/** Releases the character and crystal-star models winOpen loaded and kills the stars' effects. */
void winOpenFinalize();
/**
 * Releases every layout of the menu, the HUD manager's binds, the shop and item-locator processes, the
 * keyboard and the Tou ranking window.
 */
void winModelFinalize();

/** Plays the turning sound of crystal star `stone` and the star page's choice sound. */
void winLogStarStoneVoice(WinWork* wp, s32 stone);
/** Moves the selection of the tattle log's enemy numbers from `prev` to `next`, -1 for none. */
void winLogEnemyCursorAnim(WinWork* wp, s32 prev, s32 next);
/** Moves the selected unit of the badge (`list` 0) or recipe (1) log list to `row`. */
void winLogListCursorAnim(WinWork* wp, s32 list, s32 row);
/** Moves the selected button of the memo's star piece and shine sprite lists to `index`. */
void winMemoStarPieceSelect(WinWork* wp, s32 index);
void winMemoShineSelect(WinWork* wp, s32 index);

/** Sends the cursor finger to the crystal star page's locator for it, while the page is shown. */
void winLogStarStoneCursorUpdate(WinWork* wp);  // wp is not read
/**
 * Points the menu's cursor finger at `pos`, unless it points there already or `pos` is not a number; one far
 * off the screen is clamped.
 */
void winCursorPosSet(WinWork* wp, const nn::util::Vector3f& pos);
/**
 * Scrolls the mail list a quarter of the way towards row `row` and places the mail units; when the first row
 * shown changes, refreshes the list and selects `cursor`.
 */
void winMailListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor);
/** Moves the selected mail unit to `index`. */
void winMailUnitSelect(WinWork* wp, s32 index);
/**
 * Puts the scroll bar of the log's badge and recipe list, or the memo page's on locator `part`, at row `top` of
 * `count`, `visible` rows shown.
 */
void winLogListScrollBar(WinWork* wp, s32 top, s32 count, s32 visible);
void winMemoScrollBar(WinWork* wp, const std::string& part, s32 top, s32 count, s32 visible);

/**
 * The chapter the story is in, 1 to 9, and 10 once the last one has ended; the same counted by the events
 * that open each chapter's gallery entries.
 */
s32 winGetChapter();
s32 winGetGalleryChapter();

/** Hides the menu's frame, fades, pages and item units. */
void winModelHide(WinWork* wp);

/** Hides the mail units that are shown. */
void winMailUnitsHide(WinWork* wp);
/** Sheet `sheet` is in place: the cursor finger shows, unless the sheet is a badge list without badges. */
void winSheetIn(s32 sheet);
/** Opens the item window with the Luigi book over a thin black fade. */
void winLugBookOpen(WinWork* wp);

/**
 * Records `row` as the selected unit of the badge (`list` 0) or recipe (1) log list
 * (src/ui/hud/win_effect.cpp).
 */
void winLogListSelect(s32 list, s32 row);
/** Slides the log's window out with its sound (src/ui/hud/win_effect.cpp). */
void winLogWindowSlideOut();
/** Lets go of what the emitters of `effect` follow (src/ui/hud/win_effect.cpp). */
void winEffectUnbind(eft::Effect* effect);
/** Hides the log's pages and kills the star stones' effects. */
void winLogPagesHide(WinWork* wp);  // wp is not read
/** Shows the log's enemy list in its window. */
void winLogEnemyListOpen(WinWork* wp);
/** Opens the log's crystal star page with the stars found sparkling. */
void winLogStarStoneOpen(WinWork* wp);
/** Whether every layout of the menu has loaded. */
bool winModelIsLoaded();
/**
 * Shows the menu's frame and tabs with their opening animations; the party and badge tabs are off until the
 * story or the pouch opens them.
 */
void winMenuIn(WinWork* wp);
/** Starts the menu's closing animations and hides the page on screen. */
void winMenuOut(WinWork* wp);
/** Puts the star power gauge of Mario's page at `maxSp` and `sp` hundredths. */
void winMarioSpAnim(WinWork* wp, s32 sp, s32 maxSp);
/** Scroll the art and sound galleries' lists a quarter of the way towards their row. */
void winArtGalleryScroll(WinWork* wp);
void winSoundGalleryScroll(WinWork* wp);

/**
 * The log's art gallery: its page opened, a picture shown and its zoom moving. The mains return 0 while the
 * page stays open.
 */
void winLogArtOpen(WinWork* wp);
s32 winArtViewMain(WinWork* wp);
s32 winArtViewZoomMain(WinWork* wp);
/**
 * The log's sound gallery: its page opened, the chapter choice, the chapter's list opened and run; the mains
 * return 0 while the page stays open.
 */
void winLogSoundOpen(WinWork* wp);
s32 winSoundChapterMain(WinWork* wp);
void winSoundListOpen(WinWork* wp);
s32 winSoundListMain(WinWork* wp);
/**
 * The log's memo (src/wld/fld/maplink/ctrl/link_bero_door.cpp; names invented): whether page `page` scrolls,
 * its pages slid in and out, page `page` shown, the mains of the pages, of the lists and of a piece's window
 * (-2 closes the log's page), a scroll bar put back and the page opened.
 */
bool winMemoCanScroll(WinWork* wp, s32 page);
void winMemoPagesIn(WinWork* wp, s32 page);
void winMemoPagesOut(WinWork* wp, s32 page);
void winMemoPageSet(WinWork* wp, s32 page);
s32 winMemoMain(WinWork* wp);
s32 winMemoListMain(WinWork* wp);
s32 winMemoDetailMain(WinWork* wp);
/** The memo page set up: its texts, lists and scroll bars. */
void winMemoSetup(WinWork* wp);
void winMemoOpen(WinWork* wp);
/** Shows the art gallery's pictures from the row before `row` of the open chapter, four to a row. */
void winArtUnitsSet(WinWork* wp, s32 row);
/** Opens the list of the chosen chapter's pictures and loads the chapter's art file. */
void winArtListOpen(WinWork* wp);
/** Moves the cursor of a gallery's chapter buttons; with `trigger` it wraps around and sounds when it can't move. */
s32 winGalleryCursorMove(WinWork* wp, s32 dx, s32 dy, bool trigger);
/** A frame of the art gallery's choice of a chapter, of the wait for its art file and of its list of pictures. */
s32 winArtChapterMain(WinWork* wp);
s32 winArtGalleryOpen(WinWork* wp);
/** Marks the picture under the cursor as seen. */
void winArtSeenSet(WinWork* wp);
s32 winArtListMain(WinWork* wp);
/**
 * The chapter the chapter buttons' cursor moves to by (`dx`, `dy`), two buttons to a row, from soundChapter;
 * with `wrap` it wraps round.
 */
s32 winSoundChapterCursorMove(WinWork* wp, s32 dx, s32 dy, bool wrap);
/**
 * Whether tune `sound` cannot be played: a tune of both lists while the nostalgic one is shown, or one whose flag is not
 * set yet.
 */
bool winSoundIsLocked(WinWork* wp, const wld::fld::data::UIGallerySoundData* sound);
/** The player's next play mode, with its tunes sorted or shuffled for it. */
void winSoundPlayModeChange(WinWork* wp);
/** Plays the tune `sound` on the music box. */
void winSoundTrackPlay(const wld::fld::data::UIGallerySoundData* sound);
/** Moves the player `step` tunes on from the one playing. */
void winSoundTrackChange(WinWork* wp, s32 step);
/** Moves the selected tune button to `button`. */
void winSoundButtonSelect(WinWork* wp, s32 button);
/** Shows the tune buttons for the rows from `top`. */
void winSoundButtonsUpdate(WinWork* wp, s32 top);
/** Clears the new mark of the tune under the cursor. */
void winSoundNewClear(WinWork* wp);
/**
 * As the log closes: hides the map page and puts its Mario model back to its own textures and idle animation
 * (not the tattle log, as the name says); puts the art gallery's picture viewer away.
 */
void winLogMonosiriExit(WinWork* wp);
void winArtViewExit(WinWork* wp);  // wp is not read
/**
 * Fills and sorts the log's badge and recipe lists as the pause menu opens. Returns whether any dish has been
 * collected, without which the recipe page can't be opened.
 */
bool winLogFoodEnabled(WinWork* wp);
/**
 * Opens the item window at `pos` with nothing in it, and hides what it showed once its animation has ended,
 * or at once.
 */
void winItemWindowOpen(WinWork* wp, math::Vec3 pos);
void winItemWindowClose(WinWork* wp, bool now);

/** Stops the log's sounds, the first one last. */
void winLogVoicesStop(WinWork* wp);
/** Closes the log's window, fades the menu's effects and stops the log's sounds. */
void winLogWindowOut(WinWork* wp);  // wp is not read

/** Clears the menu's work for a new map. */
void winReInit(WinWork* wp);
/** Fades out the thin black fade. */
void winFadeThinOut();
/** Runs the menu's layouts for a frame. */
void winModelUpdate();
/** Whether the menu may open now. */
bool winCanOpen();
/** The menu's frame, called by the field manager. */
void winMain();
/**
 * Where locator `lct` of part `part` of menu `menu`'s layout is; where the part itself is without `lct`.
 */
math::Vec3 winGetLocatorPos(WinWork* wp, s32 menu, const char* part, const char* lct);
/**
 * Prints message `msgLabel`, with a text or two values, on node `node` of `part` of `layer` and returns its width;
 * empties the node without a message.
 */
s32 winCalcTextWidth(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                     const char* text);
s32 winCalcTextWidth(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                     s32 value0, s32 value1);
/** winCalcTextWidth, but nothing and 0 while the layer is not built. */
s32 winSetPartText(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                   const char* text);
s32 winSetPartText(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                   s32 value0, s32 value1);
/** Layer::playAnim and playPartAnim on the layout of menu `menu`. */
void winMenuPlayAnim(WinWork* wp, s32 menu, const char* anim, s32 channel, bool force, bool sync, bool stop);
void winMenuPlayPartAnim(WinWork* wp, s32 menu, const char* part, const char* anim, s32 channel, bool force,
                         bool sync, bool stop);
/** The weapon called `name`, null when there is none. */
const wld::btl::data::WEAPON* winGetWeapon(const char* name);
/** The crystal stars' names, and the star page's name of star `stone` from its first or second message. */
extern const char* const g_WinStoneNames[WIN_STONE_COUNT];
void winLogStarStoneNameSet(WinWork* wp, s32 stone, bool first);
/** Turns the star page's crystal stars to `angle`. */
void winLogStarStonePlace(WinWork* wp, f32 angle);
/** Prints a message on node `node` ("part/node") of `layer`: alone, with a value or with a text. */
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel);
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel, s32 value);
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel, const std::string& text);
/** The tattle log's thumbnail of enemy `enemy`, -1 for unknown. */
void winLogEnemyThumbSet(WinWork* wp, s32 enemy);
/** The preview of row `row` of the badge (`list` 0) or recipe (1) log list. */
void winLogListPreviewSet(WinWork* wp, s32 list, s32 row);
/** Scrolls the badge or recipe log list towards `row`. */
void winLogListScroll(WinWork* wp, s32 list, f32* scroll, s32* top, s32 row, s32 cursor, s32 count,
                      s32 visible, s32 rows);

// ---- The log's lists and memo, the units and the open letter (src/ui/hud/win_main.cpp).

/**
 * Shows the units of the badge (`list` 0) or recipe (1) log list from row `top` of `columns`, and the preview
 * of item `id`.
 */
void winLogListUnitsUpdate(WinWork* wp, s32 list, s32 top, s32 columns);
void winLogListPreviewShow(WinWork* wp, s32 id);
/** Opens the log's memo page with its lists' first titles. */
void winLogMemoOpen(WinWork* wp);
/**
 * The memo's texts: printed (squeezed to the memo with `fit`), set as a text box, and the height of a text.
 */
void winMemoPrintText(WinWork* wp, const std::string& node, const std::string& label, math::Vec3 pos,
                      s32 width, s32 height, const char* label2, bool fit);
void winMemoTextBox(WinWork* wp, const std::string& node, const std::string& label, math::Vec3 origin,
                    s32 option0, s32 option1, const std::string& style);
f32 winMemoTextHeight(WinWork* wp, const std::string& node, const std::string& label);
/** The memo's star piece and shine sprite lists: their buttons from row `top` and their scrolling. */
void winMemoStarPieceButtonsUpdate(WinWork* wp, s32 top);
void winMemoShineButtonsUpdate(WinWork* wp, s32 top);
void winMemoStarPieceListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor);
void winMemoShineListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor);
/** Whether every star piece or shine sprite of chapter `chapter` is found, once the chapter is over. */
bool winMemoStarPieceChapterComplete(WinWork* wp, s32 chapter);
bool winMemoShineChapterComplete(WinWork* wp, s32 chapter);
/** Whether chapter `chapter` of the sound gallery has a tune not heard yet. */
bool winSoundGalleryHasNew(WinWork* wp, s32 chapter);
/** The badge menu's BP gauge, `on` BP worn of `off`. */
void winBadgeBpGauge(WinWork* wp, s32 on, s32 off);
/**
 * Shows item `id` on unit `unit` at `pos` with its name printed on `node` from `label`, grey when not
 * `enabled`.
 */
void winItemUnitSet(WinWork* wp, s32 index, math::Vec3 pos, s32 id, Layer* unit, const char* node,
                    const char* label, bool enabled);
/** The name of the pouch's item in slot `slot`. */
const std::string& winHaveItemName(s32 slot);
/** Shows item `id` at `pos` on unit `index` of the item menu's list `list`. */
void winItemListUnitSet(WinWork* wp, s32 list, s32 index, const math::Vec3& pos, s32 id);
/** Shows or hides the badge units of the badge menu and the badge window. */
void winBadgeUnitsShow(WinWork* wp, bool show);
/** Shows badge `id` on badge unit `index`. */
void winBadgeUnitSet(WinWork* wp, s32 index, math::Vec3 pos, s32 id, bool window, s32 bp, bool equipped,
                     bool disabled, bool selected, bool isNew);
/**
 * The mail list: its units set up, their opened and new marks from mail `top` and the item menu's count of
 * unread letters.
 */
void winMailUnitsSet(WinWork* wp);
void winMailStatesUpdate(WinWork* wp, s32 top);
void winMailUnreadUpdate();
/** The open letter: opened, closed, scrolled, and how far it scrolls. */
void winMailOpen(WinWork* wp, const wld::fld::data::UIMailData* mail, s32 top, s32 row, s32 cursor);
void winMailClose(WinWork* wp);
void winMailScroll(WinWork* wp, const wld::fld::data::UIMailData* mail, f32 scroll);
f32 winMailScrollMax(WinWork* wp, const wld::fld::data::UIMailData* mail);

}  // namespace hud
}  // namespace ui
