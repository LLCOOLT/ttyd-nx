// The pause menu's log (journal) and badge menus.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>

#include "fake.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/shapes/text_pane.h"
#include "msg/manager.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/fnd/string_find.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "sys/qqsort.h"
#include "sys/system.h"
#include "ui/hud/win_root.h"
#include "ui/hud/items.h"
#include "ui/hud/monosiri.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/btl/data/unit_data.h"
#include "wld/chr/color.h"
#include "wld/chr/pera_model.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/item/data.h"
#include "wld/fld/item/item.h"
#include "wld/fld/party/manager.h"
#include "wld/fld/party/party.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_texture.h"
#include "gfx/scene_obj.h"

#include "win_menu.h"

namespace ui {
namespace hud {

/**
 * Moves the log's cursor by `dx` columns and `dy` rows to the next button that can be chosen; a fresh press
 * (`trigger`) wraps around and plays the refusal sound when nothing moves.
 */
void winLogCursorMove(WinWork* wp, s32 dx, s32 dy, bool trigger) {
    s32 old = wp->logCursor;
    s32 col = old % 2;
    s32 row = old / 2;
    s32 cursor = old;
    s32 next;
    do {
        if (dx != 0) {
            col += dx;
            if (col < 0) {
                col = trigger ? 1 : 0;
            } else if (col >= 2) {
                col = trigger ? 0 : 1;
            }
        }
        if (dy != 0) {
            row += dy;
            if (row < 0) {
                row = trigger ? 3 : 0;
            } else if (row >= 4) {
                row = trigger ? 0 : 3;
            }
        }
        next = col + row * 2;
        if (cursor == next) {
            next = old;
            break;
        }
        cursor = next;
    } while (!wp->logTexts[next].enabled);
    wp->logCursor = next;
    if (old != next) {
        snd::se::Play("", "SE_SYS_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
    } else if (trigger) {
        snd::se::Play("", "SE_SYS_Menu_Cursor_NG", snd::Fade(0.0f), 0.0f, 1.0f);
    }
}

/** The log's sort sound. */
void winLogSortSe(WinWork* wp) {
    switch (wp->logMenu) {
    case WIN_LOG_STATE_BADGE:
        snd::se::Play("", "SE_SYS_Menu_BadgeList_Sort", snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case WIN_LOG_STATE_FOOD:
        snd::se::Play("", "SE_SYS_Menu_FoodList_Sort", snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case WIN_LOG_STATE_ENEMY:
        snd::se::Play("", "SE_SYS_Menu_EnemyList_Sort", snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    }
}

/** Redraws the log's open list: the tattle log's, the badges' or the recipes'. */
void winLogListUpdate(WinWork* wp) {
    switch (wp->logMenu) {
    case WIN_LOG_STATE_BADGE:
        winLogBadgeListUpdate(wp);
        break;
    case WIN_LOG_STATE_ENEMY:
        winLogEnemyListUpdate(wp);
        break;
    case WIN_LOG_STATE_FOOD:
        winLogFoodListUpdate(wp);
        break;
    }
}

namespace {

/** Where the story stands against the event called `name`: -1 before it, 0 at it, 1 after it. */
inline s32 CompareLogEvent(const as::string& name) {
    // FAKE: CompareNo works on the global pouch and never reads its object.
    const pouch::GswEvent* event;
    return event->CompareNo(name.c_str());
}

/** Makes the log's button for page `page`, titled by the message `label` (winLogAddMenu on the GameCube). */
inline void AddLogText(WinWork* wp, s32 page, const char* label, s32 enabled) {
    WinLogText& text = wp->logTexts[page];
    std::string name = "";
    name = label;
    text.page = page;
    // The page's flag comes in as a number and is made a bool here.
    bool on = enabled;
    text.text = name;
    s32 count = wp->logTextCount;
    text.enabled = on;
    wp->logTextCount = count + 1;
}

}  // namespace

/** Makes the log's pages as the pause menu opens. */
void winLogListMake(WinWork* wp) {
    wp->logState = WIN_LOG_STATE_PAGES;
    wp->logCursor = 0;
    wp->logTextCount = 0;
    bool food = winLogFoodEnabled(wp);
    AddLogText(wp, WIN_LOG_PAGE_MAP, "msg_menu_kiroku_map", true);
    // The pages open as the prologue's events pass.
    AddLogText(wp, WIN_LOG_PAGE_STONE, "msg_menu_kiroku_stone",
               static_cast<u32>(CompareLogEvent(as::string("STG0_16"))) < 2);
    AddLogText(wp, WIN_LOG_PAGE_ENEMY, "msg_menu_kiroku_mono",
               static_cast<u32>(CompareLogEvent(as::string("STG0_07"))) < 2);
    AddLogText(wp, WIN_LOG_PAGE_BADGE, "msg_menu_kiroku_badge",
               static_cast<u32>(CompareLogEvent(as::string("STG0_17"))) < 2);
    AddLogText(wp, WIN_LOG_PAGE_FOOD, "msg_menu_kiroku_ryori", food);
    AddLogText(wp, WIN_LOG_PAGE_MEMO, "msg_menu_kiroku_memo",
               pouch::g_Switch->getGswf("GSWF_IRI_1ST") || pouch::g_Switch->getGswf("GSWF_EVT_URANAISI_FIRST"));
    AddLogText(wp, WIN_LOG_PAGE_ART, "msg_menu_kiroku_artgallery", true);
    AddLogText(wp, WIN_LOG_PAGE_SOUND, "msg_menu_kiroku_soundgallery", true);
    // The map page opens on its map; the star stone, enemy and memo pages set themselves up.
    wp->logMapPlateState = WIN_LOG_MAP_PLATE_OUT;
    wp->logMapState = WIN_LOG_MAP_STATE_MOVE;
    wp->logMapOpen = true;
    wp->logMapScroll = wld::fld::item::SetupZeroPos();
    wp->logMapZoomFrom = wld::fld::item::SetupZeroPos();
    wp->logMapZoomTo = wld::fld::item::SetupZeroPos();
    wp->logEntries.clear();
    wp->logMapZoomed = true;
    wp->logMapZooming = true;
    winLogStarStoneMake(wp);
    winLogEnemyListMake(wp);
    winMemoSetup(wp);
    // The art and sound galleries start empty.
    wp->artZoomed = false;
    wp->artZoomTime = 0.0f;
    wp->galleryCount = 0;
    wp->artChapter = 0;
    wp->artSelected = -1;
    wp->artView = nullptr;
    wp->logPos = wld::fld::item::SetupZeroPos();
    // Each list is cleared up to its settled flag, without the padding after it.
    for (s32 i = 0; i < 10; i++) {
        std::memset(&wp->artLists[i].cursor, 0, offsetof(WinGalleryList, settled) + 1);
    }
    winArtViewExit(wp);
    wp->galleryCount = 0;
    wp->soundPaused = false;
    wp->soundPlayMode = 0;
    for (s32 i = 0; i < 10; i++) {
        std::memset(&wp->soundLists[i].cursor, 0, offsetof(WinGalleryList, settled) + 1);
    }
    wp->soundTrack = nullptr;
    wp->soundChapter = 0;
    wp->soundTracks.clear();
    wp->soundTitleScroll = 0.0f;
}

/** Hides the log's pages as the log closes. */
void winLogExit(WinWork* wp) {
    WinModel& model = g_WinModel;
    for (s32 i = 0; i < WIN_LOG_BUTTON_COUNT; i++) {
        model.m_LogButtons[i].hideOutOfLine();
    }
    winLogMonosiriExit(wp);
    winArtViewExit(wp);
    winLogPagesHide(wp);
}

/** Shows the log's buttons, locked or not, as its tab opens. */
void winLogInit(WinWork* wp) {
    WinModel& model = g_WinModel;
    // Each page's button: its title, and locked until the page opens.
    // FAKE: a 64-bit counter hidden after its step, used as a 32-bit index for the button and the tests of 6
    // and 7: the original computes the two kinds of index apart.
    for (s64 i = 0; i != WIN_LOG_BUTTON_COUNT;) {
        Layer& button = model.m_LogButtons[static_cast<s32>(i)];
        const WinLogText& text = wp->logTexts[i];
        button.show();
        std::string anim = i == static_cast<u32>(wp->logCursor) ? "Btn_Common_Log_Select" : "Btn_Common_Log_Default";
        button.playAnim(anim.c_str(), 0, false, false, false);
        std::string lockAnim = text.enabled ? "Btn_Common_Log_Unlock" : "Btn_Common_Log_Lock";
        button.playAnim(lockAnim.c_str(), 1, false, false, false);
        std::string label = std::move(std::to_string(static_cast<s32>(i + 1)).insert(0, "MainMenuLog_Btn0"));
        button.setText("Txt_Btn", label.c_str());
        button.setText("Txt_Btn_Sdw", label.c_str());
        const char* newAnim = "Info_New_Off";
        if (static_cast<s32>(i) == WIN_LOG_PAGE_ART) {
            for (s32 ch = 0; ch < 10; ch++) {
                s32 chapter = winGetChapter();
                s32 galleryChapter = winGetGalleryChapter();
                if ((galleryChapter > ch + 1 || chapter == 10) &&
                    (ch > 8 || wld::fld::data::IsStarpieceAllGot(ch)) &&
                    !pouch::g_PouchData->isGalleryArtAllOpen(ch)) {
                    newAnim = "Info_New_On";
                    break;
                }
            }
        } else if (static_cast<s32>(i) == WIN_LOG_PAGE_SOUND) {
            for (s32 ch = 0; ch < 10; ch++) {
                s32 chapter = winGetChapter();
                s32 galleryChapter = winGetGalleryChapter();
                if ((galleryChapter > ch + 1 || chapter == 10) &&
                    (ch > 8 || wld::fld::data::IsShineAllGot(ch)) && winSoundGalleryHasNew(wp, ch)) {
                    newAnim = "Info_New_On";
                    break;
                }
            }
        }
        button.playPartAnim("Lct_New", newAnim, 0, false, false, false);
        i++;
        // FAKE: an empty asm hides `i` from the optimiser (see above).
        FAKE_VALUE(i);
    }
    Explain* explain = g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_HeldByMenu = true;
    explain->m_Shown = true;
    winExplainSet(wp, 0, wp->logTexts[wp->logCursor].text.c_str(), "", "", -1);
}

/** One frame of the map page: moves its cursor, or zooms the map in or out. */
inline s32 winLogMapPageMain(WinWork* wp) {
    s32 mapState = wp->logMapState;
    if (mapState == WIN_LOG_MAP_STATE_MOVE) {
        return winLogMapMain(wp);
    } else if (mapState == WIN_LOG_MAP_STATE_ZOOM) {
        winLogMapZoomMain(wp);
    }
    return 0;
}

/** Closes the log's page window with its sound and fades out the thin black fade behind it. */
inline void LogSortWindowOut() {
    g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Menu_Record_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
}

/** One frame of the log: its buttons, or the page that is open. Returns -2 to close the menu. */
s32 winLogMain(WinWork* wp) {
    switch (wp->logState) {
    case WIN_LOG_STATE_PAGES: {
        // Choosing a page.
        s32 cursor = wp->logCursor;
        g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
        if (g_WinWork.sheets[0].state == WIN_SHEET_STATE_SHOWN) {
            u32 trigger = wp->trigger;
            if ((trigger & WIN_KEY_B) != 0) {
                return -2;
            }
            if ((trigger & WIN_KEY_L) != 0) {
                return -1;
            }
            if ((trigger & WIN_KEY_R) != 0) {
                return 1;
            }
            if ((trigger & WIN_KEY_CLOSE) != 0) {
                return -2;
            }
            // The last argument is the same direction's bit in `repeat`: pressed just now.
            u32 stick = wp->stickRepeat;
            if ((stick & WIN_KEY_STICK_RIGHT) != 0) {
                winLogCursorMove(wp, 1, 0, (wp->repeat >> 19) & 1);
            } else if ((stick & WIN_KEY_STICK_LEFT) != 0) {
                winLogCursorMove(wp, -1, 0, (wp->repeat >> 18) & 1);
            } else if ((stick & WIN_KEY_STICK_DOWN) != 0) {
                winLogCursorMove(wp, 0, 1, (wp->repeat >> 17) & 1);
            } else if ((stick & WIN_KEY_STICK_UP) != 0) {
                winLogCursorMove(wp, 0, -1, (wp->repeat >> 16) & 1);
            } else if ((trigger & WIN_KEY_A) != 0) {
                snd::se::Play("", "SE_SYS_Menu_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                g_WinModel.m_LogButtons[wp->logCursor].playAnim("Btn_Common_Log_Push", 0, true, false, false);
                wp->logState = WIN_LOG_STATE_PUSH;
            }
        }
        Layer& btn = g_WinModel.m_LogButtons[wp->logCursor];
        gfx::lct::Locator* lct = btn.findLocator("Lct_C_");
        winCursorPosSet(wp, lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero);
        if (cursor != wp->logCursor) {
            btn.playAnim("Btn_Common_Log_Select", 0, false, false, false);
            g_WinModel.m_LogButtons[cursor].playAnim("Btn_Common_Log_Default", 0, false, false, false);
            winExplainSet(wp, 0, wp->logTexts[wp->logCursor].text.c_str(), "", "", -1);
        }
        break;
    }
    case WIN_LOG_STATE_MAP:
        return winLogMapPageMain(wp);
    case WIN_LOG_STATE_ENEMY:
        return winLogEnemyListMain(wp);
    case WIN_LOG_STATE_STONE:
        return winLogStarStoneMain(wp);
    case WIN_LOG_STATE_BADGE:
        return winLogBadgeListMain(wp);
    case WIN_LOG_STATE_MEMO:
        if (wp->memoState == WIN_MEMO_STATE_PAGE) {
            return winMemoMain(wp);
        } else if (wp->memoState == WIN_MEMO_STATE_DETAIL) {
            return winMemoDetailMain(wp);
        } else if (wp->memoState == WIN_MEMO_STATE_LIST) {
            return winMemoListMain(wp);
        }
        break;
    case WIN_LOG_STATE_FOOD:
        return winLogFoodListMain(wp);
    case WIN_LOG_STATE_SOUND:
        if (wp->galleryState == WIN_SOUND_STATE_CHAPTER) {
            return winSoundChapterMain(wp);
        } else if (wp->galleryState == WIN_SOUND_STATE_LIST) {
            return winSoundListMain(wp);
        }
        break;
    case WIN_LOG_STATE_LIST_SORT:
    case WIN_LOG_STATE_ENEMY_SORT:
        if (!winSortCheck(wp)) {
            wp->logState = wp->logMenu;
            if (wp->logState == WIN_LOG_STATE_BADGE) {
                WinListView& list = wp->logBadgeView;
                winLogListPreviewShow(wp, wp->logBadgeIds[list.cursor]);
                if (list.top == list.topPrev) {
                    winLogListCursorAnim(wp, 0, list.cursor - list.top * 7 + 7);
                }
            } else if (wp->logState == WIN_LOG_STATE_ENEMY) {
                g_Manager->m_Explain->out(1);
                winLogEnemyInfoUpdate(wp);
                winLogEnemyCursorAnim(wp, -1, wp->logEnemyCursor % 16);
            } else if (wp->logState == WIN_LOG_STATE_FOOD) {
                WinListView& list = wp->logFoodView;
                winLogListPreviewShow(wp, wp->logFoodIds[list.cursor]);
                if (list.top == list.topPrev) {
                    winLogListCursorAnim(wp, 1, list.cursor - list.top * 7 + 7);
                }
            }
        }
        if ((wp->trigger & WIN_KEY_CLOSE) != 0) {
            winSortClose(wp);
            LogSortWindowOut();
            return -2;
        }
        break;
    case WIN_LOG_STATE_PUSH: {
        Layer& btn = g_WinModel.m_LogButtons[wp->logCursor];
        bool done = btn.m_Parts.empty();
        if (!done) {
            gfx::models::DefaultObj* obj = btn.m_Model->m_Obj;
            gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[0].get();
            done = anim == nullptr || anim->isEnd();
        }
        if (done) {
            FadeInBehind(121.0f);
            switch (wp->logCursor) {
            case WIN_LOG_PAGE_MAP:
                winLogMapOpen(wp);
                break;
            case WIN_LOG_PAGE_ENEMY:
                winLogEnemyPageStart(wp);
                break;
            case WIN_LOG_PAGE_STONE:
                winLogStarStoneStart(wp);
                break;
            case WIN_LOG_PAGE_BADGE:
                winLogBadgeListOpen(wp);
                break;
            case WIN_LOG_PAGE_MEMO:
                winMemoOpen(wp);
                break;
            case WIN_LOG_PAGE_FOOD:
                winLogFoodListOpen(wp);
                break;
            case WIN_LOG_PAGE_ART:
                winLogArtOpen(wp);
                break;
            case WIN_LOG_PAGE_SOUND:
                winLogSoundOpen(wp);
                break;
            }
        }
        break;
    }
    case WIN_LOG_STATE_ART:
        switch (wp->galleryState) {
        case WIN_ART_STATE_CHAPTER:
            return winArtChapterMain(wp);
        case WIN_ART_STATE_LOAD:
            winArtGalleryOpen(wp);
            break;
        case WIN_ART_STATE_LIST:
            return winArtListMain(wp);
        case WIN_ART_STATE_VIEW:
            winArtViewMain(wp);
            break;
        case WIN_ART_STATE_ZOOM:
            winArtViewZoomMain(wp);
            break;
        }
        break;
    case WIN_LOG_STATE_CLOSING: {
        Layer& win = g_WinModel.m_LogWindow;
        if (!win.m_Parts.empty()) {
            gfx::ModelAnim* anim = win.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (anim == nullptr || anim->isEnd()) {
                winExplainSet(wp, 0, wp->logTexts[wp->logCursor].text.c_str(), "", "", -1);
                winLogPagesHide(wp);
                wp->logState = WIN_LOG_STATE_PAGES;
                if (wp->logCursor == WIN_LOG_PAGE_MAP) {
                    winLogMapExit(wp);
                }
            }
        }
        break;
    }
    }
    return 0;
}

/** Scrolls the lists of the log's open page and turns its crystal stars; winRootMain calls it every frame. */
void winLogMain2(WinWork* wp) {
    switch (wp->logCursor) {
    case WIN_LOG_PAGE_STONE: {
        // The stars turn the short way round to the chosen one.
        f32 to = static_cast<f32>(wp->stoneCursor) * (360.0f / WIN_STONE_COUNT);
        f32 angle = wp->stoneAngle;
        f32 diff = to - angle;
        if (diff > 180.0f) {
            angle += 360.0f;
        } else if (diff < -180.0f) {
            angle -= 360.0f;
        }
        angle += (to - angle) * 0.25f;
        wp->stoneAngle = angle;
        winLogStarStonePlace(wp, angle);
        break;
    }
    case WIN_LOG_PAGE_BADGE: {
        WinListView& list = wp->logBadgeView;
        winLogListScroll(wp, 0, &list.scroll, &list.top, list.topPrev, list.cursor, wp->logBadgeCount, 7, 3);
        break;
    }
    case WIN_LOG_PAGE_MEMO:
        if (!wp->memoStarPieces.empty()) {
            winMemoStarPieceListScroll(wp, &wp->memoStarPieceScroll, &wp->memoStarPieceTop, wp->memoStarPieceRow,
                                       wp->memoStarPieceIndex);
        }
        if (!wp->memoShines.empty()) {
            winMemoShineListScroll(wp, &wp->memoShineScroll, &wp->memoShineTop, wp->memoShineRow, wp->memoShineIndex);
        }
        break;
    case WIN_LOG_PAGE_FOOD: {
        WinListView& list = wp->logFoodView;
        winLogListScroll(wp, 1, &list.scroll, &list.top, list.topPrev, list.cursor, wp->logFoodCount, 7, 3);
        break;
    }
    case WIN_LOG_PAGE_ART:
        winArtGalleryScroll(wp);
        break;
    case WIN_LOG_PAGE_SOUND:
        winSoundGalleryScroll(wp);
        break;
    }
}

namespace {

/** winBadgeListRefresh's body, which winBadgeInit repeats. */
inline void RefreshBadgeEntries(WinWork* wp) {
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch::g_PouchData->equipBadges[i] != "ITEM_NULL") {
            wp->badgeEntries[count].have = true;
            wp->badgeEntries[count].slot = i;
            std::string name = pouch::g_PouchData->equipBadges[i];
            wp->badgeEntries[count].id = GetItemIndex(name.c_str());
            count++;
        }
    }
    wp->badgeEntryCount = count;
}

}  // namespace

/** Rebuilds the badge menu's list from the pouch. */
void winBadgeListRefresh(WinWork* wp) {
    RefreshBadgeEntries(wp);
}

/** Builds the badge menu's list and puts its cursors back at the top. */
void winBadgeListMake(WinWork* wp) {
    wp->itemWindowOpen = false;
    wp->badgeState = WIN_BADGE_STATE_LIST;
    wp->badgeList = 0;
    wp->badgeCursor[0] = 0;
    wp->badgeCursor[1] = 0;
    wp->badgeTop[0] = 0;
    wp->badgeTop[1] = 0;
    RefreshBadgeEntries(wp);
    g_WinModel.m_Menus[WIN_MENU_BADGE].playPartAnim("Lct_Scroll", "Scroll_L_Type_Badge", 0, false, false, false);
}

/** How many badges the pouch holds. */
inline s32 CountHaveBadges() {
    s32 count = 0;
    pouch::PouchData* pouch = pouch::g_PouchData;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->haveBadges[i] != "ITEM_NULL") {
            count++;
        }
    }
    return count;
}

/** Shows button `to` of badge list `list` as chosen and button `from` as not. */
void winBadgeCursorMove(WinWork* wp, bool list, s32 from, s32 to) {
    bool fromDisabled = winBadgeIsDisabled(wp, list, from);
    s32 fromIdx = from % WIN_BADGE_UNIT_COUNT;
    Layer* fromUnit = list ? &g_WinModel.m_BadgeWindowUnits[fromIdx] : &g_WinModel.m_BadgeUnits[fromIdx];
    const char* fromDefault = "Btn_Select_Badge_Default";
    const char* fromDisable = "Btn_Select_Badge_Disable";
    // FAKE: an empty asm hides `fromDefault` from the optimiser.
    FAKE_VALUE(fromDefault);
    FAKE_VALUE(fromDisable);
    bool toDisabled = winBadgeIsDisabled(wp, list, to);
    const char* toSelect = "Btn_Select_Badge_Select";
    const char* toDisableSelect = "Btn_Select_Badge_DisableSelect";
    FAKE_VALUE(toSelect);
    // FAKE: an empty asm hides `toDisableSelect` from the optimiser.
    FAKE_VALUE(toDisableSelect);
    fromUnit->playAnim(fromDisabled ? fromDisable : fromDefault, 0, false, false, false);
    s32 toIdx = to % WIN_BADGE_UNIT_COUNT;
    Layer* toUnit = list ? &g_WinModel.m_BadgeWindowUnits[toIdx] : &g_WinModel.m_BadgeUnits[toIdx];
    toUnit->playAnim(toDisabled ? toDisableSelect : toSelect, 0, false, false, false);
}

namespace {

/** winBadgeButtonsUpdate's body, which winBadgeInit repeats. */
inline void UpdateBadgeButtons(WinWork* wp) {
    bool list = wp->badgeList != 0;
    s32 count = wp->badgeEntryCount;
    if (!list) {
        count = CountHaveBadges();
    }
    s32 first = static_cast<s32>((wp->badgeScroll[list] - 36.0f) / 72.0f);
    s32 last = std::min(count, first + 10);
    for (s32 i = first; i < last; i++) {
        const char* anim = winBadgeIsDisabled(wp, list, i) ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default";
        Layer* unit = &g_WinModel.m_BadgeWindowUnits[i % WIN_BADGE_UNIT_COUNT];
        if (!list) {
            unit = &g_WinModel.m_BadgeUnits[i % WIN_BADGE_UNIT_COUNT];
        }
        unit->playAnim(anim, 0, false, false, false);
    }
}

}  // namespace

/** Shows the badge menu's lists and explanation as its tab opens. */
void winBadgeInit(WinWork* wp) {
    s32 badges = CountHaveBadges();
    Explain* explain = g_Manager->m_Explain;
    if (badges > 0) {
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_HeldByMenu = true;
        explain->m_Shown = true;
    } else {
        explain->out(1);
    }
    wp->badgeScroll[0] = wp->badgeScrollTo[0] = static_cast<f32>(wp->badgeTop[0] * 72);
    wp->badgeScroll[1] = wp->badgeScrollTo[1] = static_cast<f32>(wp->badgeTop[1] * 72);
    RefreshBadgeEntries(wp);
    UpdateBadgeButtons(wp);
}

namespace {

/** winBadgeButtonsUpdateList's body, which winBadgeListMain repeats. */
inline void UpdateBadgeListButtons(WinWork* wp, bool list, s32 count) {
    s32 first = static_cast<s32>((wp->badgeScroll[list] - 36.0f) / 72.0f);
    s32 last = std::min(count, first + 10);
    for (s32 i = first; i < last; i++) {
        const char* anim = winBadgeIsDisabled(wp, list, i) ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default";
        Layer* unit = &g_WinModel.m_BadgeWindowUnits[i % WIN_BADGE_UNIT_COUNT];
        if (!list) {
            unit = &g_WinModel.m_BadgeUnits[i % WIN_BADGE_UNIT_COUNT];
        }
        unit->playAnim(anim, 0, false, false, false);
    }
}

}  // namespace

/** Shows the visible buttons of badge list `list` as usable or not. */
void winBadgeButtonsUpdateList(WinWork* wp, bool list) {
    s32 count = wp->badgeEntryCount;
    if (!list) {
        count = CountHaveBadges();
    }
    UpdateBadgeListButtons(wp, list, count);
}

/** Shows the visible buttons of the open badge list as usable or not. */
void winBadgeButtonsUpdate(WinWork* wp) {
    UpdateBadgeButtons(wp);
}

/** The badge menu's state while the worn badges' window closes. */
const s32 WIN_BADGE_STATE_WINDOW_OUT = 2010;

namespace {

/** The index of badge `name` in the item table, or -1. */
inline s32 FindBadgeItemIndex(const char* name) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    if (data != nullptr) {
        for (s32 i = 0; data[i].id != nullptr; i++) {
            if (std::strcmp(data[i].id, name) == 0) {
                return i;
            }
        }
    }
    return -1;
}

/** How many badges `id` Mario has on. */
inline s32 CountEquippedBadges(const char* id) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->equipBadges[i] == id) {
            count++;
        }
    }
    return count;
}

/** Presses the button of the badge at `index`; returns whether it is disabled. */
inline bool PushBadgeButton(WinWork* wp, bool list, s32 index) {
    const char* anim = "Btn_Select_Badge_DisablePush";
    bool disabled = winBadgeIsDisabled(wp, list, index);
    if (!disabled) {
        anim = "Btn_Select_Badge_Push";
    }
    Layer* unit = &g_WinModel.m_BadgeWindowUnits[index % WIN_BADGE_UNIT_COUNT];
    if (!list) {
        unit = &g_WinModel.m_BadgeUnits[index % WIN_BADGE_UNIT_COUNT];
    }
    unit->playAnim(anim, 1, true, false, false);
    return disabled;
}

/** The badge at `index` has been looked at. */
inline void ClearNewBadge(pouch::PouchData* pouch, s32 index) {
    pouch->newBadge[index] = false;
}

/** Takes off the badge at place `index` of the pouch. */
// FAKE: called through a member pointer with another return type, so that it is not inlined.
inline void UnequipBadgeIndex(pouch::PouchData* pouch, s32 index) {
    auto fn = reinterpret_cast<s32 (pouch::PouchData::*)(s32)>(&pouch::PouchData::unequipBadgeIndex);
    s32 removed = (pouch->*fn)(index);
    FAKE_VALUE(removed);
}

/** Whether Mario wears the W Emblem. */
// FAKE: called through a member pointer with another return type, so that it is not inlined.
inline bool IsWEmblemEquipped(pouch::PouchData* pouch) {
    auto fn = reinterpret_cast<s32 (pouch::PouchData::*)()>(&pouch::PouchData::isWEmblemEquipped);
    return ((pouch->*fn)() & 1) != 0;
}

/** Puts the cursor finger at (x, y). */
inline void SetBadgeCursorPos(WinWork* wp, f32 x, f32 y) {
    if (wp->cursorX == x && wp->cursorY == y) {
        return;
    }
    if (x != x || y != y) {
        return;
    }
    if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
        x = std::fmax(std::min(x, 1920.0f), -1920.0f);
        y = std::fmax(std::min(x, 1080.0f), -1080.0f);  // BUG: from x, not y
    }
    wp->cursorX = x;
    wp->cursorY = y;
}

}  // namespace

/** The sound of putting a badge on. */
void winBadgeOnSe() {
    PlayMenuSe("SE_SYS_Menu_Badge_On");
}

/** Plays the sound of a badge that is taken off. */
// FAKE: noinline: the original calls it as a function from winBadgeListMain.
__attribute__((noinline)) void winBadgeOffSe() {
    PlayMenuSe("SE_SYS_Menu_Badge_Off");
}

/** The keys of badge list `list`: moves the cursor, puts badges on and takes them off. */
s32 winBadgeListMain(WinWork* wp, bool list) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 index = list ? 1 : 0;
    s32 count = list ? wp->badgeEntryCount : CountHaveBadges();
    if (g_WinWork.sheets[0].state == WIN_SHEET_STATE_SHOWN &&
        (g_WinModel.m_ItemWindow.m_Parts.empty() ||
         g_WinModel.m_ItemWindow.m_Model->m_Obj->m_AnimSet->m_Anims[0].get() == nullptr ||
         g_WinModel.m_ItemWindow.m_Model->m_Obj->m_AnimSet->m_Anims[0]->isEnd())) {
        if (count > 0) {
            g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
            u32 trigger = wp->trigger;
            if ((trigger & WIN_KEY_A) != 0) {
                bool ok = true;
                s32 n = 0;
                if (list) {
                    if (wp->badgeEntryCount > 0) {
                        s32 cursor = wp->badgeCursor[1];
                        s32 slot = wp->badgeEntries[cursor].slot;
                        bool worn = wp->badgeEntries[cursor].have;
                        s32 id = FindBadgeItemIndex(std::string(pouch::g_PouchData->haveBadges[slot]).c_str());
                        ClearNewBadge(pouch::g_PouchData, slot);
                        if (worn) {
                            winBadgeOffSe();
                            UnequipBadgeIndex(pouch::g_PouchData, slot);
                            wp->badgeEntries[wp->badgeCursor[1]].have = false;
                        } else if (pouch->unallocatedBp < wld::fld::data::GetItemData(id)->needBp) {
                            pouch::g_PouchData->reviseMarioParam();
                            pouch::g_PouchData->revisePartyParam();
                            ok = false;
                        } else {
                            winBadgeOnSe();
                            pouch::g_PouchData->equipBadgeIndex(slot);
                            wp->badgeEntries[wp->badgeCursor[1]].have = true;
                        }
                        if (ok) {
                            pouch::g_PouchData->reviseMarioParam();
                            pouch::g_PouchData->revisePartyParam();
                            n = wp->badgeEntryCount;
                        }
                    } else {
                        ok = false;
                    }
                } else {
                    s32 cursor = wp->badgeCursor[0];
                    s32 id = FindBadgeItemIndex(std::string(pouch::g_PouchData->haveBadges[cursor]).c_str());
                    ClearNewBadge(pouch::g_PouchData, cursor);
                    if (pouch::g_PouchData->equipBadges[cursor] == "ITEM_NULL") {
                        if (pouch->unallocatedBp < wld::fld::data::GetItemData(id)->needBp) {
                            snd::se::Play("", "SE_SYS_Menu_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                        } else {
                            winBadgeOnSe();
                            pouch::g_PouchData->equipBadgeIndex(cursor);
                        }
                    } else {
                        winBadgeOffSe();
                        UnequipBadgeIndex(pouch::g_PouchData, cursor);
                    }
                    pouch::g_PouchData->reviseMarioParam();
                    pouch::g_PouchData->revisePartyParam();
                    {
                        s32 entryCount = 0;
                        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                            if (pouch::g_PouchData->equipBadges[i] != "ITEM_NULL") {
                                wp->badgeEntries[entryCount].have = true;
                                wp->badgeEntries[entryCount].slot = i;
                                std::string name = pouch::g_PouchData->equipBadges[i];
                                wp->badgeEntries[entryCount].id = GetItemIndex(name.c_str());
                                entryCount++;
                            }
                        }
                        wp->badgeEntryCount = entryCount;
                    }
                    n = CountHaveBadges();
                }

                if (ok) {
                    UpdateBadgeListButtons(wp, list, n);
                    bool curDisabled = PushBadgeButton(wp, list, wp->badgeCursor[index]);
                    if (curDisabled) {
                        g_WinModel.m_Menus[WIN_MENU_BADGE].playAnim("MainMenu_Badge_BPlack", 0, true, false, false);
                    }
                }

                if (pouch::g_PouchData->isLWEmblemEquipped()) {
                    fs::g_Manager->preLoadFile("contents:/character/pera/MAR.WL.bntx",
                                               std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
                } else if (!(CountEquippedBadges("ITEM_BADGE_SUPER_EMBLEM_L") <= 0)) {
                    fs::g_Manager->preLoadFile("contents:/character/pera/MAR.L.bntx",
                                               std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
                } else if (IsWEmblemEquipped(pouch::g_PouchData)) {
                    fs::g_Manager->preLoadFile("contents:/character/pera/MAR.W.bntx",
                                               std::function<void(fs::CacheFile*)>(), &fs::g_Memory);
                }
                goto update_cursor;
            }
        }

        u32 trigger = wp->trigger;
        if ((trigger & WIN_KEY_B) != 0) {
            if (list) {
                if (count > 0) {
                    ClearNewBadge(pouch::g_PouchData, wp->badgeEntries[wp->badgeCursor[1]].slot);
                }
                snd::se::Play("", "SE_SYS_Menu_Badge_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
                return -1;
            }
            if (count > 0) {
                ClearNewBadge(pouch::g_PouchData, wp->badgeCursor[0]);
            }
            return -2;
        }
        if (!list && (trigger & WIN_KEY_L) != 0) {
            if (count > 0) {
                ClearNewBadge(pouch::g_PouchData, wp->badgeCursor[0]);
            }
            return -1;
        }
        if (!list && (trigger & WIN_KEY_R) != 0) {
            if (count > 0) {
                ClearNewBadge(pouch::g_PouchData, wp->badgeCursor[0]);
            }
            return 1;
        }
        if ((trigger & WIN_KEY_CLOSE) != 0) {
            if (count > 0) {
                if (list) {
                    ClearNewBadge(pouch::g_PouchData, wp->badgeEntries[wp->badgeCursor[1]].slot);
                } else {
                    ClearNewBadge(pouch::g_PouchData, wp->badgeCursor[0]);
                }
            }
            return -2;
        }

        u32 stickRepeat = wp->stickRepeat;
        if ((stickRepeat & (WIN_KEY_STICK_UP | WIN_KEY_PAD_LEFT)) != 0) {
            u32 wrapMask = (stickRepeat & WIN_KEY_PAD_LEFT) != 0 ? WIN_KEY_PAD_LEFT : WIN_KEY_STICK_UP;
            s32 step = (stickRepeat & WIN_KEY_PAD_LEFT) != 0 ? -5 : -1;
            bool wrap = (wp->repeat & wrapMask) != 0;
            if (count > 0) {
                s32 prev = wp->badgeCursor[index];
                if (wrap) {
                    ClearNewBadge(pouch::g_PouchData, list ? wp->badgeEntries[prev].slot : prev);
                }
                wp->badgeCursor[index] += step;
                if (wp->badgeCursor[index] < 0) {
                    if (prev != 0 || !wrap) {
                        wp->badgeCursor[index] = 0;
                    } else {
                        wp->badgeCursor[index] = count - 1;
                    }
                } else if (wp->badgeCursor[index] >= count) {
                    wp->badgeCursor[index] = count - 1;
                }
                s32 cur = wp->badgeCursor[index];
                if (prev != cur) {
                    winBadgeCursorMove(wp, list, prev, cur);
                    snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
        } else if ((stickRepeat & (WIN_KEY_STICK_DOWN | WIN_KEY_PAD_RIGHT)) != 0) {
            u32 wrapMask = (stickRepeat & WIN_KEY_PAD_RIGHT) != 0 ? WIN_KEY_PAD_RIGHT : WIN_KEY_STICK_DOWN;
            s32 step = (stickRepeat & WIN_KEY_PAD_RIGHT) != 0 ? 5 : 1;
            bool wrap = (wp->repeat & wrapMask) != 0;
            if (count > 0) {
                s32 prev = wp->badgeCursor[index];
                if (wrap) {
                    ClearNewBadge(pouch::g_PouchData, list ? wp->badgeEntries[prev].slot : prev);
                }
                wp->badgeCursor[index] += step;
                if (wp->badgeCursor[index] < 0) {
                    wp->badgeCursor[index] = 0;
                } else if (wp->badgeCursor[index] >= count) {
                    if (prev != count - 1 || !wrap) {
                        wp->badgeCursor[index] = count - 1;
                    } else {
                        wp->badgeCursor[index] = 0;
                    }
                }
                s32 cur = wp->badgeCursor[index];
                if (prev != cur) {
                    winBadgeCursorMove(wp, list, prev, cur);
                    snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
        } else if ((trigger & WIN_KEY_X) != 0) {
            s32 kind = WIN_SORT_KIND_BADGE;
            if (list) {
                if (wp->badgeEntryCount < 1) {
                    goto update_cursor;
                }
                kind = WIN_SORT_KIND_BADGE_LIST;
            }
            winSortEntry(wp, kind, -310.0f, 150.0f);
            wp->sortReturnState = wp->badgeState;
            wp->badgeState = WIN_BADGE_STATE_SORT;
            winBadgeButtonsUpdateList(wp, wp->badgeList != 0);
        } else if ((trigger & WIN_KEY_Y) != 0) {
            if (!list) {
                wp->badgeCursor[1] = 0;
                wp->badgeState = WIN_BADGE_STATE_WINDOW;
                wp->badgeTop[1] = 0;
                wp->badgeScroll[1] = wp->badgeScrollTo[1] = 0.0f;
                wp->sortTypes[WIN_SORT_KIND_BADGE_LIST] = wp->sortTypes[WIN_SORT_KIND_BADGE];
                wp->sortUsed[WIN_SORT_KIND_BADGE_LIST] = wp->sortUsed[WIN_SORT_KIND_BADGE];
                if (Layer* window = g_Manager->findBind("Wdw_Badge")) {
                    math::Vec3 pos = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Pos_Wdw", nullptr);
                    winItemWindowOpen(wp, pos);
                    window->show();
                    if (window->m_Model != nullptr) {
                        window->m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 147.0f, 0.0f};
                    }
                    s32 entryCount = wp->badgeEntryCount;
                    g_WinWork.flags |= WIN_CURSOR_HIDDEN;
                    window->playAnim(entryCount > 0 ? "Wdw_Badge_View_Default" : "Wdw_Badge_View_None", 1, false, false,
                                     false);
                    if (wp->badgeEntryCount >= 8) {
                        window->showLocator("Lct_Scroll");
                    } else {
                        window->hideLocator("Lct_Scroll");
                    }
                    snd::se::Play("", "SE_SYS_Menu_Badge_Window_Open", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else {
                snd::se::Play("", "SE_SYS_Menu_Badge_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
                return -1;
            }
        }
    }

update_cursor:
    if (wp->badgeCursor[index] < 0) {
        wp->badgeCursor[index] = count - 1;
    } else if (wp->badgeCursor[index] >= count) {
        wp->badgeCursor[index] = 0;
    }
    if (wp->badgeTop[index] > wp->badgeCursor[index]) {
        wp->badgeTop[index] = wp->badgeCursor[index];
    }
    if (list) {
        if (wp->badgeTop[index] + 6 < wp->badgeCursor[index]) {
            wp->badgeTop[index] = wp->badgeCursor[index] - 6;
        }
    } else {
        if (wp->badgeTop[index] + 7 < wp->badgeCursor[index]) {
            wp->badgeTop[index] = wp->badgeCursor[index] - 7;
        }
    }

    f32 targetScroll0 = static_cast<f32>(wp->badgeTop[0] * 72);
    wp->badgeScrollTo[0] = targetScroll0;
    if (std::fabs(targetScroll0 - wp->badgeScroll[0]) < 1.0f) {
        wp->badgeScroll[0] = targetScroll0;
    } else {
        wp->badgeScroll[0] += (targetScroll0 - wp->badgeScroll[0]) * 0.25f;
    }

    f32 targetScroll1 = static_cast<f32>(wp->badgeTop[1] * 72);
    wp->badgeScrollTo[1] = targetScroll1;
    if (std::fabs(targetScroll1 - wp->badgeScroll[1]) < 1.0f) {
        wp->badgeScroll[1] = targetScroll1;
    } else {
        wp->badgeScroll[1] += (targetScroll1 - wp->badgeScroll[1]) * 0.25f;
    }

    if (count > 0) {
        s32 unitIdx = wp->badgeCursor[index] % WIN_BADGE_UNIT_COUNT;
        Layer* unit = list ? &g_WinModel.m_BadgeWindowUnits[unitIdx] : &g_WinModel.m_BadgeUnits[unitIdx];
        gfx::lct::Locator* lct = unit->findLocator("Lct_C_");
        nn::util::Vector3f pos = lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero;
        s32 itemId;
        if (list) {
            if (g_Manager->findBind("Wdw_Badge") != nullptr) {
                gfx::lct::Locator* lct0 = g_Manager->findBind("Wdw_Badge")->findLocator("Lct_Badge00");
                f32 y0 = (lct0 != nullptr ? lct0->m_WorldPos : nn::util::Vector3f::ConstantZero).GetY();
                gfx::lct::Locator* lct1 = g_Manager->findBind("Wdw_Badge")->findLocator("Lct_Badge01");
                f32 y1 = (lct1 != nullptr ? lct1->m_WorldPos : nn::util::Vector3f::ConstantZero).GetY();
                f32 x = pos.GetX();
                f32 y = (y0 + (y1 - y0) * static_cast<f32>(wp->badgeCursor[index])) + wp->badgeScrollTo[index];
                SetBadgeCursorPos(wp, x, y);
            }
            itemId = wp->badgeEntries[wp->badgeCursor[index]].id;
        } else {
            {
                math::Vec3 pos0 = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Badge00", nullptr);
                math::Vec3 pos1 = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Badge01", nullptr);
                f32 x = pos.GetX();
                f32 rowHeight = pos1.get_y() - pos0.get_y();
                f32 y = (pos0.get_y() + rowHeight * static_cast<f32>(wp->badgeCursor[index])) + wp->badgeScrollTo[index];
                SetBadgeCursorPos(wp, x, y);
            }
            itemId = FindBadgeItemIndex(std::string(pouch::g_PouchData->haveBadges[wp->badgeCursor[index]]).c_str());
        }
        winExplainSet(wp, itemId, GetItemDataAt(itemId)->monosiriLabel, "", "", -1);
    }
    return 0;
}

namespace {

/** The held badges' scroll bar; it is off when they all fit on the page. */
inline void BadgeScrollUpdate(WinWork* wp) {
    s32 top = wp->badgeTop[0];
    s32 badges = CountHaveBadges();
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_BADGE];
    menu.playPartAnim("Lct_Scroll", badges < 9 ? "Scroll_L_Off" : "Scroll_L_Type_Badge", 0, false, false, false);
    winMenuScrollBar(wp, WIN_MENU_BADGE, "Lct_Scroll", top, badges, 8, "Scroll_L");
}

/** The worn badges' window scroll bar, when they do not fit in it. */
inline void BadgeWindowScrollUpdate(WinWork* wp) {
    Layer* window = g_Manager->findBind("Wdw_Badge");
    if (window != nullptr && wp->badgeEntryCount > 7) {
        winScrollBar(window->findPartModel("Lct_Scroll"), wp->badgeTop[1], wp->badgeEntryCount, 7, "Scroll_S");
    }
}

}  // namespace

/** One frame of the badge menu. Returns -2 to close the menu. */
s32 winBadgeMain(WinWork* wp) {
    BadgeScrollUpdate(wp);
    switch (wp->badgeState) {
    case WIN_BADGE_STATE_WINDOW_OUT: {
        // Back in the list once the window's closing animation has ended.
        Layer& window = g_WinModel.m_ItemWindow;
        bool ended = window.m_Parts.empty();
        if (!ended) {
            gfx::ModelAnim* anim = window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            ended = anim == nullptr || anim->isEnd();
        }
        if (ended) {
            RefreshBadgeEntries(wp);
            wp->badgeState = WIN_BADGE_STATE_LIST;
        }
        break;
    }
    case WIN_BADGE_STATE_LIST: {
        s32 result = winBadgeListMain(wp, false);
        if (result != 0) {
            return result;
        }
        break;
    }
    case WIN_BADGE_STATE_SORT:
        if (!winSortCheck(wp)) {
            wp->badgeState = wp->sortReturnState;
        }
        if (wp->trigger & WIN_KEY_CLOSE) {
            winSortClose(wp);
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            return -2;
        }
        break;
    case WIN_BADGE_STATE_WINDOW: {
        BadgeWindowScrollUpdate(wp);
        s32 result = winBadgeListMain(wp, true);
        if (result == -1) {
            g_WinWork.flags |= WIN_CURSOR_HIDDEN;
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            wp->badgeState = WIN_BADGE_STATE_WINDOW_OUT;
        } else if (result == -2) {
            RefreshBadgeEntries(wp);
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            return -2;
        } else if (result != 0) {
            return result;
        }
        break;
    }
    }
    winItemWindowClose(wp, false);
    return 0;
}

/** Draws the badge menu on sheet `sheet`: the BP and the two lists. */
void winBadgeDisp(s32 camera, WinWork* wp, s32 sheet) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    SetMenuPos(WIN_MENU_BADGE, wp, sheet, sheet != 0 ? -50.0f : 0.0f);
    winMenuSetText(wp, WIN_MENU_BADGE, "Txt_BP", "MainMenuBadge_01", pouch->maxBp, 0);
    winMenuSetText(wp, WIN_MENU_BADGE, "Txt_BP_Sdw", "MainMenuBadge_01", pouch->maxBp, 0);
    winMenuSetText(wp, WIN_MENU_BADGE, "Txt_BPUnused", "MainMenuBadge_02", pouch->unallocatedBp, 0);
    winMenuSetText(wp, WIN_MENU_BADGE, "Txt_BPUnused_Sdw", "MainMenuBadge_02", pouch->unallocatedBp, 0);
    winBadgeBpGauge(wp, pouch->unallocatedBp, pouch->maxBp);
    // The held badges' rows are as far apart as the menu's first two badge locators.
    math::Vec3 pos = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Badge00", nullptr);
    f32 firstY = pos.get_y();
    math::Vec3 second = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Badge01", nullptr);
    f32 rowHeight = firstY - second.get_y();
    // FAKE: the zero offset is written into `second`: a variable of its own would take another place on the stack.
    static_cast<nn::util::Vector3f&>(second) = math::Vec3Static::Zero();
    winBadgeListDisp(wp, false, second, rowHeight);
    // The worn badges' window spaces its rows by its own locators (zero for a missing one).
    Layer* window = g_Manager->findBind("Wdw_Badge");
    gfx::lct::Locator* lct0 = window->findLocator("Lct_Badge00");
    nn::util::Vector3f pos0 = lct0 != nullptr ? static_cast<const nn::util::Vector3f&>(lct0->m_WorldPos)
                                              : nn::util::Vector3f::ConstantZero;
    // FAKE: a store that nothing reads, which the original has too.
    pos = math::Vec3(pos0);
    gfx::lct::Locator* lct1 = window->findLocator("Lct_Badge01");
    nn::util::Vector3f pos1 = lct1 != nullptr ? static_cast<const nn::util::Vector3f&>(lct1->m_WorldPos)
                                              : nn::util::Vector3f::ConstantZero;
    winBadgeListDisp(wp, true, math::Vec3(math::Vec3Static::Zero()), pos0.GetY() - pos1.GetY());
}

namespace {

/** The index in the item table of the item called `name`, found by its name; -1 when it has none. */
inline s32 FindItemIndex(const char* name) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    if (data != nullptr) {
        for (s32 i = 0; data[i].id != nullptr; i++) {
            if (std::strcmp(data[i].id, name) == 0) {
                return i;
            }
        }
    }
    return -1;
}

}  // namespace

/** Places the units of badge list `list` from `offset`, `rowHeight` apart. */
void winBadgeListDisp(WinWork* wp, bool list, const math::Vec3& offset, f32 rowHeight) {
    s32 count;
    if (list) {
        count = wp->badgeEntryCount;
    } else {
        count = 0;
        std::string* badges = pouch::g_PouchData->haveBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] != "ITEM_NULL") {
                count++;
            }
        }
    }
    // The worn badges' window draws its rows only while it is open.
    s32 shown = 0;
    if (wp->badgeState == WIN_BADGE_STATE_WINDOW_OUT || wp->badgeState == WIN_BADGE_STATE_WINDOW ||
        (wp->badgeState == WIN_BADGE_STATE_SORT && wp->sortReturnState == WIN_BADGE_STATE_WINDOW)) {
        if (g_Manager->findBind("Wdw_Badge") != nullptr) {
            shown = count;
        }
    }
    if (!list) {
        shown = count;
    }
    for (s32 row = 0; row < WIN_BADGE_UNIT_COUNT; row++) {
        winBadgeUnitSet(wp, row, math::Vec3(), 0, list, -1, false, false, false, false);
    }
    f32 scroll = wp->badgeScroll[list];
    s32 first = static_cast<s32>((scroll - 36.0f) / 72.0f);
    s32 last = first + 10;
    if (last >= shown) {
        last = shown;
    }
    for (s32 i = first; i < last; i++) {
        if (i < 0) {
            continue;
        }
        s32 id;
        bool isNew;
        bool worn;
        bool disabled;
        if (!list) {
            id = FindItemIndex(std::string(pouch::g_PouchData->haveBadges[i]).c_str());
            // FAKE: the PouchStatus base is kept as a value of its own, so that the fields are addressed from it.
            pouch::PouchStatus* status = &static_cast<pouch::PouchStatus&>(*pouch::g_PouchData);
            FAKE_VALUE(status);
            isNew = status->newBadge[i];
            if (status->equipBadges[i] == "ITEM_NULL") {
                worn = false;
                disabled = GetItemDataAt(id)->needBp > pouch::g_PouchData->unallocatedBp;
            } else {
                worn = true;
                disabled = false;
            }
        } else {
            WinBadgeEntry& entry = wp->badgeEntries[i];
            id = entry.id;
            // FAKE: an empty asm hides the pouch pointer, for the original's operand order.
            pouch::PouchData* pd = pouch::g_PouchData;
            FAKE_VALUE(pd);
            isNew = pd->newBadge[entry.slot];
            worn = entry.have;
            disabled = !worn && GetItemDataAt(id)->needBp > pouch::g_PouchData->unallocatedBp;
        }
        // One call for both lists.
        winBadgeUnitSet(wp, i,
                        math::Vec3(offset.get_x(), scroll + (offset.get_y() - static_cast<f32>(i) * rowHeight),
                                   offset.get_z()),
                        id, list, GetItemDataAt(id)->needBp, worn, disabled, i == wp->badgeCursor[list], isNew);
    }
}

/** Whether badge `index` of badge list `list` shows as disabled, costing more BP than are left. */
bool winBadgeIsDisabled(WinWork* wp, bool list, s32 index) {
    s32 id;
    bool worn;
    if (list) {
        worn = wp->badgeEntries[index].have;
        id = wp->badgeEntries[index].id;
    } else {
        id = FindItemIndex(std::string(pouch::g_PouchData->haveBadges[index]).c_str());
        worn = pouch::g_PouchData->equipBadges[index] != "ITEM_NULL";
    }
    if (worn) {
        return false;
    }
    s32 needBp = GetItemDataAt(id)->needBp;
    return pouch::g_PouchData->unallocatedBp < needBp;
}

}  // namespace hud
}  // namespace ui
