// The pause menu's main loop, its tabs, sheets and sort window, and the sorts of its lists. The menus themselves
// are in win_mario.cpp, win_party.cpp, win_item.cpp and win_log.cpp (the badge menu and the log).

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <string_view>
#include <unordered_map>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/shapes/text_pane.h"
#include "math/interp.h"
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
#include "snd/manager.h"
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
#include "wld/gfx_obj_event.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_texture.h"
#include "gfx/scene_obj.h"

#include "win_menu.h"

namespace ui {
namespace hud {

/** WinWork::rootTextState: the explanation line slides in from the left, scrolls on input, and slides out. */
const s32 WIN_ROOT_TEXT_STATE_OPEN = 0;
const s32 WIN_ROOT_TEXT_STATE_IN = 1;
const s32 WIN_ROOT_TEXT_STATE_SHOWN = 2;
const s32 WIN_ROOT_TEXT_STATE_CLOSE = 10;
const s32 WIN_ROOT_TEXT_STATE_OUT = 11;

/** The name of the sort window's button `index` of `count`. */
static std::string winSortButtonName(s32 count, s32 index);

namespace {

/** The sound of tab `menu`. */
inline const char* GetTabSe(s32 menu) {
    switch (menu) {
    case WIN_MENU_MARIO:
        return "SE_SYS_Menu_Tab_Mario";
    case WIN_MENU_PARTY:
        return "SE_SYS_Menu_Tab_Party";
    case WIN_MENU_ITEM:
        return "SE_SYS_Menu_Tab_Item";
    case WIN_MENU_BADGE:
        return "SE_SYS_Menu_Tab_Badge";
    case WIN_MENU_LOG:
        return "SE_SYS_Menu_Tab_Record";
    default:
        return "SE_SYS_Menu_Tab_Option";
    }
}

/** Moves the layout of menu `menu` to (x, y, z) once it is built; x and y are read only then. */
inline void SetMenuPosRef(s32 menu, const f32& x, const f32& y, f32 z) {
    if (!(static_cast<u32>(menu) > 5) && !g_WinModel.m_Menus[menu].m_Parts.empty() &&
        g_WinModel.m_Menus[menu].m_Model != nullptr) {
        float32x4_t pos = {x, y, z, 0.0f};
        g_WinModel.m_Menus[menu].m_Model->m_Translate = pos;
    }
}

/**
 * Pushes the sheets back and puts the open tab's on top in state `state` (WIN_SHEET_STATE_*); then places the two
 * top sheets' menus, flips the sheets with `anim` and plays the tab's sound.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) inline void PushSheet(WinWork* wp, s32 state, const char* anim) {
    for (s32 i = 5; i > 0; i--) {
        wp->sheets[i] = wp->sheets[i - 1];
    }
    WinSheet& top = wp->sheets[0];
    top.state = state;
    top.menu = wp->tabs[wp->tab].menu;
    winTabSelect(wp, wp->tabs[wp->tab].menu);
    // FAKE: an empty asm hides the address of x, so that it is not worked out again after winTabSelect.
    const f32* xp = &top.x;
    FAKE_VALUE(xp);
    SetMenuPosRef(top.menu, *xp, wp->sheets[0].y, 0.0f);
    SetMenuPos(wp->sheets[1].menu, wp->sheets[1], -50.0f);
    g_WinModel.m_Common.m_Model->m_Obj->m_AnimSet->play(anim, 0, 0);
    PlayMenuSe(GetTabSe(top.menu));
}

}  // namespace

/** Opens the tab before the open one. */
void winTabPrev(WinWork* wp) {
    if (wp->tab-- <= 0) {
        wp->tab = wp->tabCount - 1;
    }
    PushSheet(wp, WIN_SHEET_STATE_PREV, "MainMenu_Common_SheetL");
}

/** Opens the tab after the open one. */
void winTabNext(WinWork* wp) {
    wp->tab = wp->tab + 1 >= wp->tabCount ? 0 : wp->tab + 1;
    PushSheet(wp, WIN_SHEET_STATE_NEXT, "MainMenu_Common_SheetR");
}

/** Sets up the menu of the open tab. */
void winTabInit(WinWork* wp) {
    s32 menu = wp->tabs[wp->tab].menu;
    wp->state = WIN_STATE_MENU + menu;
    switch (menu) {
    case WIN_MENU_MARIO:
        winMarioInit(wp);
        break;
    case WIN_MENU_PARTY:
        winPartyInit(wp);
        break;
    case WIN_MENU_ITEM:
        winItemInit(wp);
        break;
    case WIN_MENU_BADGE:
        winBadgeInit(wp);
        break;
    case WIN_MENU_LOG:
        winLogInit(wp);
        break;
    case WIN_MENU_SETTING:
        winSettingInit(wp);
        break;
    }
}

namespace {

/** Moves the layout of menu `menu` to `pos` once it is built. */
inline void SetMenuPos(s32 menu, const math::Vec3& pos) {
    if (!(static_cast<u32>(menu) > 5) && !g_WinModel.m_Menus[menu].m_Parts.empty() &&
        g_WinModel.m_Menus[menu].m_Model != nullptr) {
        g_WinModel.m_Menus[menu].m_Model->m_Translate = pos._v;
    }
}
/** Moves the layout `layer` to `pos` once it is built. */
inline void SetLayerPos(Layer* layer, const math::Vec3& pos) {
    if (!layer->m_Parts.empty() && layer->m_Model != nullptr) {
        layer->m_Model->m_Translate = pos._v;
    }
}

/** Draws the menu on sheet `sheet`. */
inline void DispSheet(s32 camera, WinWork* wp, s32 sheet) {
    const WinSheet& at = wp->sheets[sheet];
    f32 z = sheet != 0 ? -50.0f : 0.0f;
    switch (at.menu) {
    case WIN_MENU_MARIO:
        winMarioDisp(camera, wp, sheet);
        break;
    case WIN_MENU_PARTY:
        winPartyDisp(camera, wp, sheet);
        break;
    case WIN_MENU_ITEM: {
        f32 x = at.x;
        f32 y = at.y;
        SetMenuPos(WIN_MENU_ITEM, math::Vec3(x, y, z));
        winItemDisp(wp, WIN_ITEM_LIST_ITEM, x, y);
        winItemDisp(wp, WIN_ITEM_LIST_KEY, x, y);
        break;
    }
    case WIN_MENU_BADGE:
        winBadgeDisp(camera, wp, sheet);
        break;
    case WIN_MENU_LOG: {
        f32 x = at.x;
        f32 y = at.y;
        SetMenuPos(WIN_MENU_LOG, math::Vec3(x, y, z));
        if (wp->logState == WIN_LOG_STATE_ENEMY || wp->logState == WIN_LOG_STATE_ENEMY_SORT) {
            SetLayerPos(&g_WinModel.m_LogListEnemy, math::Vec3(x, y, 121.0f));
        }
        break;
    }
    case WIN_MENU_SETTING:
        SetMenuPos(WIN_MENU_SETTING, at, z);
        break;
    }
}

/** Prints a sort button's label on node `node` of part `part`; the label is read only once the node is found. */
inline void SetSortLabel(Layer* layer, const char* part, const char* node, const WinSortData& data) {
    UI* ui = layer->findUI(part, node);
    if (ui != nullptr) {
        msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer.get();
        writer->StartPrint();
        writer->resetCursor();
        msg::PrintLabel(writer, data.label);
        writer->EndPrint();
    }
}

}  // namespace

/** Draws the pause menu's sheets back to front; `camera` is passed on to each menu. */
void winRootDisp(s32 camera, WinWork* wp) {
    if (wp->state == WIN_STATE_OPEN) {
        return;
    }
    // Back to front. A sheet is drawn unless it is not in use, the one in front of it is in its place
    // and covers it, or the menu is closing (then only the front one is).
    // Kept (possibly original): the loop is unrolled as in the original.
    #pragma clang loop unroll(full)
    for (s32 sheet = 5; sheet >= 0; sheet--) {
        const WinSheet& at = wp->sheets[sheet];
        if (at.state == WIN_SHEET_STATE_NONE) {
            continue;
        }
        if (sheet > 0 && (wp->sheets[sheet - 1].state == WIN_SHEET_STATE_SHOWN ||
                          (at.state & ~1) == WIN_SHEET_STATE_CLOSE)) {
            continue;
        }
        DispSheet(camera, wp, sheet);
    }
    // The sort window's button texts.
    Layer* sort = g_Manager->findBind("Wdw_Sort");
    if (sort != nullptr) {
        for (s32 i = 0; i < wp->sortCount; i++) {
            std::string button = winSortButtonName(wp->sortCount, i);
            const WinSortData& data = g_WinSortData[wp->sortKind][i];
            SetSortLabel(sort, button.c_str(), "Txt_Btn", data);
            SetSortLabel(sort, button.c_str(), "Txt_Btn_Sdw", data);
        }
    }
    // The cursor finger, while the menu takes input and the open sheet is in place.
    Layer& finger = g_WinModel.m_CursorFinger;
    if ((wp->flags & WIN_CURSOR_HIDDEN) != 0 || g_WinWork.sheets[0].state != WIN_SHEET_STATE_SHOWN) {
        finger.hideOutOfLine();
    } else {
        if (finger.m_Model != nullptr) {
            // The place winRootMain moves the finger to.
            f32 y = wp->cursorPosY - 2.0f;
            f32 x = wp->cursorPosX + 0.0f + 2.0f;
            float32x4_t pos = {x, y, wp->cursorPosZ, 0.0f};
            finger.m_Model->m_Translate = pos;
        }
        finger.show();
    }
}

namespace {
/** The state of a tab. */
inline s32& TabState(WinTab& t) { return t.state; }
/** The timer of a tab. */
inline s32& TabTimer(WinTab& t) { return t.timer; }
/** The timer of a sheet. */
inline s32& SheetTimer(WinSheet& s) { return s.timer; }
/** How many partners are in the party and not away. */
// FAKE: the first two are counted apart, through empty asms: the original reads both flags of the first at
// once.
inline s32 CountParty() {
    const pouch::PouchParty& first = pouch::g_PouchData->party[1];
    bool joined = first.joined;
    u8 in = !first.away;
    if (!joined) {
        in = 0;
    }
    s32 count = in;
    // FAKE: an empty asm hides `count` from the optimiser.
    FAKE_VALUE(count);
    if (pouch::g_PouchData->party[2].joined) {
        s32 here = !pouch::g_PouchData->party[2].away;
        FAKE_VALUE(here);
        count = here + count;
    }
    for (s32 i = 3; i < pouch::PARTY_COUNT; i++) {
        if (pouch::g_PouchData->party[i].joined) {
            count += !pouch::g_PouchData->party[i].away;
        }
    }
    return count;
}
/** The number of badges the pouch holds. */
inline s32 CountBadges() {
    s32 n = 0;
    const std::string* badges = pouch::g_PouchData->haveBadges;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (badges[i] != "ITEM_NULL") {
            n++;
        }
    }
    return n;
}
}  // namespace

/** Hides everything once the fade has ended; what the menu ended with, 0 while it waits. */
s32 winRootExit(WinWork* wp);
/**
 * Puts the pause menu away: 0 while its closing animation runs, then -3 when an item is to be used, -2 when
 * the partner is to change, else -1.
 */
s32 winRootExit(WinWork* wp) {
    if (wld::WorkBlock* block = wp->workBlock) {
        if (block->ptr != nullptr) {
            operator delete(block->ptr);
        }
        block->ptr = nullptr;
        block->lifetime = wld::WORK_BLOCK_FREE;
        wp->workBlock = nullptr;
        wp->rootStarted = false;
    }
    if (!g_WinModel.m_Common.m_Parts.empty()) {
        gfx::ModelAnim* anim = g_WinModel.m_Common.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && !anim->isEnd()) {
            return 0;
        }
    }
    winModelHide(wp);
    winMarioExit(wp);
    winPartyExit(wp);
    wp->mails.clear();
    winMailUnitsHide(wp);
    s32 window = wp->useWindows[0];
    g_CounterEntries[window].flags &= ~1;
    window = wp->useWindows[1];
    g_CounterEntries[window].flags &= ~1;
    winItemWindowClose(wp, true);
    winBadgeUnitsShow(wp, false);
    winLogExit(wp);
    if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
        mario->m_StopWait->restart(mario, "Menu", true);
    }
    sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_MENU;
    if (wp->partyChanged != 0 && wp->partyCursor != wp->partyFront) {
        return -2;
    }
    return wp->useItem != 0 ? -3 : -1;
}

/** The event that resets the scene's drawing, which ui::hud::Manager sends too (hud/manager.cpp). */
static gfx::SceneDrawEvent MakeResetSceneDrawEvent(s32 arg) {
    gfx::SceneDrawEvent ev;
    ev.m_Width = 0.0f;
    ev.m_Height = 0.0f;
    ev.m_Param0 = 0.0f;
    ev.m_Param1 = 0.0f;
    ev.m_Param2 = 0.0f;
    ev.m_Param3 = 0.0f;
    ev.pad_18[0] = 0;
    ev.pad_18[1] = 0;
    ev.m_ParamCount = arg;
    return ev;
}

/** Where a tab and the help text wait outside the screen. */
// FAKE: a struct, copied whole for the last tab and the text: the original stores the two numbers as one.
struct AwayPlace {
    f32 x, y;
};
static const AwayPlace s_Away = {1000.0f, 1000.0f};

/**
 * The tabs' titles. The settings have none: winRootMain reads one past the end, which is the first word of the
 * sort window's table after it.
 */
static const char* const s_TabMsgs[] = {
    "msg_menu_mario", "msg_menu_nakama", "msg_menu_mochimono", "msg_menu_badge", "msg_menu_kiroku",
};

/** Runs the pause menu for a frame. */
s32 winRootMain(WinWork* wp) {
    f32& menuTextX = wp->rootTextX;
    f32& menuTextY = wp->rootTextY;
    s32& menuTextState = wp->rootTextState;
    s32& menuTextTimer = wp->rootTextTimer;
    f32& cursorPosX = wp->cursorPosX;
    f32& cursorPosY = wp->cursorPosY;
    auto& partyDispCount = wp->marioSkillCount;

    switch (wp->state) {
    case WIN_STATE_OPEN: {
        wld::GfxObj* gfxObj = g_Wld->m_GfxObj;
        {
            // FAKE: the hiding and the renderer sit in m_ParamCount's initializer, as in winSettingBrightOpen.
            gfx::Renderer* renderer;
            gfx::SceneDrawEvent ev = {0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, {},
                                      (gfxObj->m_Scenes[0].m_Scene2dEarly->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT,
                                       gfxObj->m_Scenes[1].m_Scene2dEarly->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT,
                                       renderer = gfx::g_Manager->m_Renderer, 0)};
            ev.m_Width = 1.0f;
            ev.m_Height = 8.0f;
            ev.m_Param0 = 8.0f;
            ev.m_Param1 = 0.0f;
            ev.m_Param2 = 0.75f;
            ev.m_Param3 = 0.0f;
            ev.m_ParamCount = 6;
            renderer->sendEvent(gfx::Renderer::EVENT_BLUR, &ev);
        }
        f32 volume = snd::data::GetDefineData("SND_VOLUME_MENU_BGM")->value.f;
        snd::g_GogoS->PauseMenuIn(0.0f, volume);
        winMenuIn(wp);
        wp->partyChanged = 0;
        snd::se::Play("", "SE_SYS_Menu_Open", snd::Fade(0.0f), 0.0f, 1.0f);

        wp->tabs[0].menu = WIN_MENU_MARIO;
        wp->tabs[0].x = 1000.0f;
        wp->tabs[0].y = 1000.0f;
        wp->tabs[0].state = WIN_TAB_STATE_OPEN;
        wp->tabs[0].msg = s_TabMsgs[WIN_MENU_MARIO];
        wp->tabCount = 1;

        // FAKE: CompareNo never reads its object, and the original passes none.
        const pouch::GswEvent* event;
        bool haveBadge =
            static_cast<u32>(event->CompareNo(as::string("STG0_17").c_str())) < 2 || CountBadges() > 0;

        s32 partyCount = CountParty();
        if (!(partyCount <= 0)) {
            WinTab& t = wp->tabs[wp->tabCount];
            t.menu = WIN_MENU_PARTY;
            t.x = 1000.0f;
            t.y = 1000.0f;
            t.state = WIN_TAB_STATE_OPEN;
            t.msg = s_TabMsgs[WIN_MENU_PARTY];
            wp->tabCount++;
        }
        {
            WinTab& t = wp->tabs[wp->tabCount];
            t.menu = WIN_MENU_ITEM;
            t.x = 1000.0f;
            t.y = 1000.0f;
            t.state = WIN_TAB_STATE_OPEN;
            t.msg = s_TabMsgs[WIN_MENU_ITEM];
            wp->tabCount++;
        }
        if (haveBadge) {
            WinTab& t = wp->tabs[wp->tabCount];
            t.menu = WIN_MENU_BADGE;
            t.x = 1000.0f;
            t.y = 1000.0f;
            t.state = WIN_TAB_STATE_OPEN;
            t.msg = s_TabMsgs[WIN_MENU_BADGE];
            wp->tabCount++;
        }
        {
            WinTab& t = wp->tabs[wp->tabCount];
            t.menu = WIN_MENU_LOG;
            t.x = 1000.0f;
            t.state = WIN_TAB_STATE_OPEN;
            t.y = 1000.0f;
            t.msg = s_TabMsgs[WIN_MENU_LOG];
            wp->tabCount++;
        }
        {
            WinTab& t = wp->tabs[wp->tabCount];
            t.menu = WIN_MENU_SETTING;
            t.state = WIN_TAB_STATE_OPEN;
            __builtin_memcpy(&t.x, &s_Away, sizeof(s_Away));
            t.msg = s_TabMsgs[WIN_MENU_SETTING];  // BUG: one past the end
            wp->tabCount++;
        }

        for (s32 i = 0; i < wp->tabCount; i++) {
            if (wp->tabs[i].menu == wp->openPage) {
                wp->tab = i;
            }
        }

        wp->cursorPosZ = 160.0f;
        // Kept (possibly original): the loop is unrolled as in the original.
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 6; i++) {
            wp->sheets[i].state = WIN_SHEET_STATE_NONE;
            wp->sheets[i].menu = -1;
        }
        // FAKE: hides the address of x, as in PushSheet.
        const f32* sheetX = &wp->sheets[0].x;
        FAKE_VALUE(sheetX);
        wp->sheets[0].x = 0.0f;
        wp->sheets[0].y = 0.0f;
        wp->sheets[0].state = WIN_SHEET_STATE_OPEN;
        wp->sheets[0].menu = wp->tabs[wp->tab].menu;
        winTabSelect(wp, wp->tabs[wp->tab].menu);
        SetMenuPosRef(wp->sheets[0].menu, *sheetX, wp->sheets[0].y, 0.0f);
        SetMenuPosRef(wp->sheets[1].menu, wp->sheets[1].x, wp->sheets[1].y, -50.0f);

        menuTextState = WIN_ROOT_TEXT_STATE_OPEN;
        __builtin_memcpy(&menuTextX, &s_Away, sizeof(s_Away));
        wp->menuText = "";
        wp->reserved_230 = 0;
        wp->marioState = 0;
        wp->reserved_238 = 0;
        partyDispCount = 0;
        for (s32 i = 0; i < WIN_MARIO_SKILL_COUNT; i++) {
            if (pouch::g_PouchData->starStones & (1 << i)) {
                partyDispCount++;
            }
        }

        wp->marioCursor = WIN_MARIO_CURSOR_CONTROLS;
        winPartyListMake(wp);
        winItemListMake(wp);
        winBadgeListMake(wp);
        winLogListMake(wp);
        winSettingSetup(wp);
        wp->sortState = WIN_SORT_STATE_CLOSED;
        cursorPosY = 300.0f;
        wp->sortX = -1000.0f;
        wp->sortY = -1000.0f;
        wp->sortToX = -1000.0f;
        wp->sortToY = -1000.0f;
        // Kept (possibly original): the loop is unrolled as in the original.
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 4; i++) {
            wp->sortUsed[i] = false;
            wp->sortUsed[i + 4] = true;
            wp->sortTypes[i] = 0;
        }
        wp->state = WIN_STATE_TABS;
        switch (wp->openPage) {
        case WIN_MENU_MARIO:
            winMarioInit(wp);
            break;
        case WIN_MENU_PARTY:
            winPartyInit(wp);
            wp->state = WIN_STATE_MENU + WIN_MENU_PARTY;
            wp->flags |= WIN_DIRECT_OPEN;
            break;
        case WIN_MENU_ITEM:
            winItemInit(wp);
            wp->state = WIN_STATE_MENU + WIN_MENU_ITEM;
            wp->flags |= WIN_DIRECT_OPEN;
            break;
        case WIN_MENU_BADGE:
            winBadgeInit(wp);
            wp->state = WIN_STATE_MENU + WIN_MENU_BADGE;
            wp->flags |= WIN_DIRECT_OPEN;
            break;
        case WIN_MENU_LOG:
            winLogInit(wp);
            wp->state = WIN_STATE_MENU + WIN_MENU_LOG;
            wp->flags |= WIN_DIRECT_OPEN;
            break;
        }
        winTabInit(wp);
        wp->rootStarted = true;
        break;
    }
    case WIN_STATE_SHEET_IN:
        if (wp->sheets[wp->tab].state == WIN_SHEET_STATE_SHOWN) {
            wp->state = WIN_STATE_TABS;
        }
        break;
    case WIN_STATE_TABS:
        if (wp->trigger & (WIN_KEY_B | WIN_KEY_CLOSE)) {
            if (wp->sheets[0].state == WIN_SHEET_STATE_SHOWN) {
                wp->state = WIN_STATE_CLOSE;
            }
        } else if (wp->trigger & WIN_KEY_A) {
            winTabInit(wp);
        } else if (wp->stickRepeat & WIN_KEY_STICK_LEFT) {
            winTabPrev(wp);
        } else if (wp->stickRepeat & WIN_KEY_STICK_RIGHT) {
            winTabNext(wp);
        }
        break;
    case WIN_STATE_MENU + WIN_MENU_MARIO:
    case WIN_STATE_MENU + WIN_MENU_PARTY:
    case WIN_STATE_MENU + WIN_MENU_ITEM:
    case WIN_STATE_MENU + WIN_MENU_BADGE:
    case WIN_STATE_MENU + WIN_MENU_LOG:
    case WIN_STATE_MENU + WIN_MENU_SETTING: {
        s32 result = 0;
        switch (wp->state) {
        case WIN_STATE_MENU + WIN_MENU_MARIO:
            result = winMarioMain(wp);
            break;
        case WIN_STATE_MENU + WIN_MENU_PARTY:
            result = winPartyMain(wp);
            break;
        case WIN_STATE_MENU + WIN_MENU_ITEM:
            result = winItemMain(wp);
            break;
        case WIN_STATE_MENU + WIN_MENU_BADGE:
            result = winBadgeMain(wp);
            break;
        case WIN_STATE_MENU + WIN_MENU_LOG:
            result = winLogMain(wp);
            break;
        case WIN_STATE_MENU + WIN_MENU_SETTING:
            switch (wp->settingState) {
            case WIN_SETTING_STATE_PAGE:
                result = winSettingMain(wp);
                break;
            case WIN_SETTING_STATE_VIBE:
                result = winSettingVibeMain(wp);
                break;
            case WIN_SETTING_STATE_BRIGHT:
                result = winSettingBrightMain(wp);
                break;
            case WIN_SETTING_STATE_TITLEBACK:
                winSettingTitleBackMain(wp);
                break;
            }
            break;
        }
        s32 lock;
        if (!(wp->lockCount <= 0)) {
            lock = wp->lockCount - 1;
            wp->lockCount = lock;
        } else {
            lock = 0;
            if (wp->lockCount < 0) {
                wp->lockCount = lock;
            }
        }
        switch (result) {
        case -1:
            if (lock == 0) {
                wp->lockCount = 6;
                winTabPrev(wp);
                winTabInit(wp);
            }
            break;
        case -2:
            wp->state = WIN_STATE_CLOSE;
            wp->flags &= ~WIN_DIRECT_OPEN;
            break;
        case 1:
            if (lock == 0) {
                wp->lockCount = 6;
                winTabNext(wp);
                winTabInit(wp);
            }
            break;
        }
        break;
    }
    case WIN_STATE_CLOSE: {
        winMenuOut(wp);
        wld::GfxObj* gfxObj = g_Wld->m_GfxObj;
        gfx::g_Manager->m_Renderer->sendEvent(
            gfx::Renderer::EVENT_BLUR,
            &static_cast<const gfx::SceneDrawEvent&>(MakeResetSceneDrawEvent(1)));
        gfxObj->m_Scenes[0].m_Scene2dEarly->setHiddenByScript(gfxObj->m_SceneIndex);
        gfxObj->m_Scenes[1].m_Scene2dEarly->setHiddenByScript(gfxObj->m_SceneIndex ^ 1);
        if (wp->partyChanged == 0) {
            snd::se::Play("", "SE_SYS_Menu_Close", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
            wld::chr::color::SetBadgeColor(wld::chr::ChrHandle(mario));
        }
        if (wld::fld::party::Party* partner = wld::fld::g_Manager->m_PartyManager->m_Following) {
            wld::chr::color::SetBadgeColor(wld::chr::ChrHandle(partner));
        }
        if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
            wld::chr::ModelCtrl* models = &mario->m_ModelLoads;
            s32 goldCount = 0;
            const std::string* badges = pouch::g_PouchData->equipBadges;
            for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                if (badges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
                    goldCount++;
                }
                // FAKE: another use of `models`, so that its address is computed before the loop.
                FAKE_USE_VOLATILE(models);
            }
            wld::chr::pera_model::SetEffectEnable(models, gfx::models::PeraChara::EFFECT_TYPE_GOLD,
                                                  goldCount > 0);
        }
        if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
            wld::chr::color::SetGoldTexture(wld::chr::ChrHandle(mario));
        }

        for (s32 i = 0; i < wp->tabCount; i++) {
            TabState(wp->tabs[i]) = WIN_TAB_STATE_CLOSE;
        }
        // Kept (possibly original): the loop is unrolled as in the original.
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 6; i++) {
            wp->sheets[i].state = WIN_SHEET_STATE_CLOSE;
        }
        menuTextState = WIN_ROOT_TEXT_STATE_CLOSE;
        s32 musicCount = 0;
        const std::string* badges = pouch::g_PouchData->equipBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] == "ITEM_BADGE_MUSIC_CHANGE") {
                musicCount++;
            }
        }
        if (musicCount > 0) {
            if (!snd::g_GogoS->m_BadgeBGMPM2) {
                snd::g_GogoS->RefreshBGMChannels();
            }
        } else if (snd::g_GogoS->m_BadgeBGMPM2) {
            snd::g_GogoS->RefreshBGMChannels();
        }
        wp->state++;
        break;
    }
    case WIN_STATE_CLOSING: {
        if (!g_WinModel.m_Common.m_Parts.empty()) {
            gfx::ModelAnim* anim = g_WinModel.m_Common.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            if (anim != nullptr && !anim->isEnd()) {
                break;
            }
        }
        f32 fade = snd::data::GetDefineData("SND_FADE_MENU_OUT")->value.f;
        snd::g_GogoS->ResumeMenuOut(fade);
        s32 musicCount = 0;
        const std::string* badges = pouch::g_PouchData->equipBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] == "ITEM_BADGE_MUSIC_CHANGE") {
                musicCount++;
            }
        }
        snd::GogoS* gogo = snd::g_GogoS;
        // FAKE: a branch weight: as a rare call, ResetBadgeBGM is not inlined.
        if (__builtin_expect_with_probability(musicCount <= 0, 1, 0.29)) {
            gogo->ResetBadgeBGM();
        } else {
            if (!gogo->m_BadgeBGMPM2) {
                snd::g_Manager->m_BadgeBGMMode = 1;
                gogo->ChangeBadgeBGM();
                if (snd::fx::FxMSEQ* fx = snd::GogoS::GetFxMSEQ(gogo->m_FxMSEQ)) {
                    fx->SetData("FXMSEQ_PM2");
                }
                gogo->m_BadgeBGMPM2 = true;
            }
        }
        wp->state++;
    }
    default: {
        s32 exit = winRootExit(wp);
        if (exit != 0) {
            return exit;
        }
        break;
    }
    }

    for (s32 i = 0; i < 6; i++) {
        WinTab& tab = wp->tabs[i];
        switch (TabState(tab)) {
        case WIN_TAB_STATE_OPEN:
            tab.x = static_cast<f32>(i) * 105.0f - 205.0f;
            tab.y = 300.0f;
            TabTimer(tab) = i * 4;
            TabState(tab) = WIN_TAB_STATE_WAIT_IN;
            break;
        case WIN_TAB_STATE_WAIT_IN:
        case WIN_TAB_STATE_WAIT_OUT:
            TabTimer(tab) -= static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
            if (TabTimer(tab) < 0) {
                TabTimer(tab) = 0;
                TabState(tab)++;
            }
            break;
        case WIN_TAB_STATE_IN:
            tab.y = IntplValue(300.0f, 185.0f, math::MOVE_TYPE_SIN, TabTimer(tab), 10, false);
            TabTimer(tab) += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
            if (TabTimer(tab) >= 11) {
                TabState(tab)++;
            }
            break;
        case WIN_TAB_STATE_CLOSE:
            TabTimer(tab) = 16 - i * 4;
            TabState(tab) = WIN_TAB_STATE_WAIT_OUT;
            break;
        case WIN_TAB_STATE_OUT:
            tab.y = IntplValue(180.0f, 300.0f, math::MOVE_TYPE_SIN, TabTimer(tab), 10, false);
            TabTimer(tab) += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
            if (TabTimer(tab) >= 11) {
                TabState(tab)++;
            }
            break;
        }
    }

    for (s32 i = 0; i < 6; i++) {
        WinSheet& sheet = wp->sheets[i];
        switch (sheet.state) {
        case WIN_SHEET_STATE_OPEN:
            SheetTimer(sheet) = 0;
            sheet.state = WIN_SHEET_STATE_OPENING;
            break;
        case WIN_SHEET_STATE_OPENING:
            SheetTimer(sheet) += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
            if (SheetTimer(sheet) >= 31) {
                winSheetIn(i);
                sheet.state = WIN_SHEET_STATE_SHOWN;
            }
            break;
        case WIN_SHEET_STATE_CLOSE:
            SheetTimer(sheet) = 0;
            sheet.state = WIN_SHEET_STATE_CLOSING;
            break;
        case WIN_SHEET_STATE_CLOSING:
            SheetTimer(sheet) += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
            if (SheetTimer(sheet) > 16) {
                sheet.state = WIN_SHEET_STATE_NONE;
            }
            break;
        case WIN_SHEET_STATE_NEXT:
            SheetTimer(sheet) = 0;
            sheet.state = WIN_SHEET_STATE_NEXT_TURNING;
            break;
        case WIN_SHEET_STATE_NEXT_TURNING:
            SheetTimer(sheet) += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
            if (SheetTimer(sheet) >= 25) {
                winSheetIn(i);
                sheet.state = WIN_SHEET_STATE_SHOWN;
            }
            break;
        case WIN_SHEET_STATE_PREV:
            SheetTimer(sheet) = 0;
            sheet.state = WIN_SHEET_STATE_PREV_TURNING;
            break;
        case WIN_SHEET_STATE_PREV_TURNING:
            SheetTimer(sheet) += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
            if (SheetTimer(sheet) >= 25) {
                winSheetIn(i);
                sheet.state = WIN_SHEET_STATE_SHOWN;
            }
            break;
        case WIN_SHEET_STATE_AWAY:
            SheetTimer(sheet) = 0;
            sheet.state = WIN_SHEET_STATE_AWAY_TURNING;
            break;
        case WIN_SHEET_STATE_AWAY_TURNING:
            SheetTimer(sheet) += static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
            if (SheetTimer(sheet) >= 17) {
                sheet.state = WIN_SHEET_STATE_NONE;
            }
            break;
        }
    }

    switch (menuTextState) {
    case WIN_ROOT_TEXT_STATE_OPEN:
        menuTextX = -1920.0f;
        menuTextY = -170.0f;
        menuTextState = WIN_ROOT_TEXT_STATE_IN;
        menuTextTimer = 0;
        break;
    case WIN_ROOT_TEXT_STATE_IN:
        menuTextX = IntplValue(-1920.0f, 0.0f, math::MOVE_TYPE_SIN, menuTextTimer++, 16, false);
        if (menuTextTimer >= 17) {
            menuTextState++;
        }
        break;
    case WIN_ROOT_TEXT_STATE_SHOWN: {
        u32 stick = pouch::g_PouchData->stickTrigger;
        if (stick & WIN_KEY_SUBSTICK_UP) {
            wp->menuTextLine -= 2;
            if (wp->menuTextLine < 0) {
                wp->menuTextLine = 0;
            }
        } else if (stick & WIN_KEY_SUBSTICK_DOWN) {
            if (wp->menuTextLine / 2 < (wp->menuTextLines + 1) / 2 - 1) {
                wp->menuTextLine += 2;
            }
        }
        break;
    }
    case WIN_ROOT_TEXT_STATE_CLOSE:
        menuTextState = WIN_ROOT_TEXT_STATE_OUT;
        menuTextTimer = 0;
        break;
    case WIN_ROOT_TEXT_STATE_OUT:
        menuTextX = IntplValue(0.0f, -1920.0f, math::MOVE_TYPE_SIN, menuTextTimer++, 16, false);
        if (menuTextTimer >= 17) {
            menuTextState++;
        }
        break;
    }

    wp->partyAngle += (wp->partyAngleTo - wp->partyAngle) / 3.0f;
    // Kept (possibly original): the loop is unrolled as in the original.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        wp->itemScrollTo[i] = wp->itemRowHeight * static_cast<f32>(wp->itemTop[i]);
        wp->itemScroll[i] += (wp->itemScrollTo[i] - wp->itemScroll[i]) * 0.5f;
    }
    winMailListScroll(wp, &wp->mailScroll, &wp->mailCursor, wp->mailTop, wp->mailSelect);
    // Kept (possibly original): the loop is unrolled as in the original.
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        f32 target = static_cast<f32>(wp->badgeTop[i] * 72);
        wp->badgeScrollTo[i] = target;
        if (std::fabs(target - wp->badgeScroll[i]) < 1.0f) {
            wp->badgeScroll[i] = target;
        } else {
            wp->badgeScroll[i] += (target - wp->badgeScroll[i]) * 0.25f;
        }
    }
    winLogMain2(wp);

    switch (wp->sortState) {
    case WIN_SORT_STATE_OPENING: {
        Layer* sort = g_Manager->findBind("Wdw_Sort");
        if (sort != nullptr) {
            bool ended = sort->m_Parts.empty();
            if (!ended) {
                gfx::ModelAnim* anim = sort->m_Model->m_Obj->m_AnimSet->m_Anims[1].get();
                ended = (anim == nullptr || anim->isEnd());
            }
            if (ended) {
                g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
                wp->sortState = WIN_SORT_STATE_OPEN;
            }
        }
        winSortMain(wp, 0, 0);
        break;
    }
    case WIN_SORT_STATE_OPEN:
        u32 repeat = wp->stickRepeat;
        winSortMain(wp, wp->trigger, repeat);
        break;
    }

    // The cursor and the sort window go to their places; while the menu closes, the cursor goes with
    // the sheet or, above it, with the tab.
    s32 step = static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
    if (step > 0) {
        s32 state = wp->state;
        f32 toX = wp->sortToX;
        f32 toY = wp->sortToY;
        f32 sortY = wp->sortY;
        // FAKE: an empty asm, which only steers the compiler.
        FAKE_VALUE_FP(sortY);
        f32 sortX = wp->sortX;
        if (state < WIN_STATE_CLOSE) {
            f32 x = wp->cursorX;
            f32 y = wp->cursorY;
            if (!(wp->flags & WIN_DIRECT_OPEN)) {
                for (s32 i = 0; i < step; i++) {
                    cursorPosX += x - cursorPosX;
                    cursorPosY += (y + (wp->tabs[wp->tab].y - 185.0f)) - cursorPosY;
                    sortX += (toX - sortX) * 0.25f;
                    sortY += (toY - sortY) * 0.25f;
                }
            } else {
                for (s32 i = 0; i < step; i++) {
                    cursorPosX += x - cursorPosX;
                    cursorPosY += y - cursorPosY;
                    sortX += (toX - sortX) * 0.25f;
                    sortY += (toY - sortY) * 0.25f;
                }
            }
        } else {
            for (s32 i = 0; i < step; i++) {
                f32 y;
                if (cursorPosY > 180.0f) {
                    cursorPosX += wp->cursorX - cursorPosX;
                    y = wp->cursorY + (wp->tabs[wp->tab].y - 185.0f);
                } else {
                    cursorPosX += (wp->cursorX + wp->sheets[0].x) - cursorPosX;
                    y = wp->cursorY;
                }
                cursorPosY += y - cursorPosY;
                sortX += (toX - sortX) * 0.25f;
                sortY += (toY - sortY) * 0.25f;
            }
        }
        wp->sortX = sortX;
        wp->sortY = sortY;
    }
    return 0;
}

/**
 * Shows the messages `label`, `label1` and `label2` in the explanation window for menu `menu`, with `needBp`
 * BP shown as needed (none when negative).
 */
void winExplainSet(WinWork* wp, s32 menu, const char* label, const char* label1, const char* label2,
                   s32 needBp) {
    if (label == nullptr) {
        return;
    }
    std::string text = label;
    if (label1 != nullptr) {
        text += label1;
    }
    if (label2 != nullptr) {
        text += label2;
    }
    if (text != wp->menuText.c_str()) {
        wp->menuText = text.c_str();
        wp->menuTextMenu = menu;
        const u16* p = msg::g_Manager->getText(label);
        u16 lines = 1;
        for (;;) {
            u16 c = *p;
            size_t step;
            if (c == LMS_CHAR_TAG) {
                step = p[3] / 2 + 4;
            } else if (c == 0) {
                break;
            } else if (c == '\n') {
                p++;
                lines++;
                continue;
            } else {
                step = 1;
            }
            step += (c == LMS_CHAR_TAG_END) * 2;
            p += step;
        }
        wp->menuTextLine = 0;
        wp->menuTextLines = lines + 1;
        if (!g_WinModel.m_Common.m_Parts.empty()) {
            Explain* explain = g_Manager->m_Explain;
            if (explain != nullptr) {
                explain->m_NeedBp = needBp;
                explain->m_ShowHands = false;
                explain->m_ShowShine = false;
                explain->setTexts(nullptr, label, label1, label2);
                explain->updateTexts();
            }
        }
    }
}

/** Orders two items (by index in the item table) by kind. */
s32 winCompKindItem(const void* a, const void* b) {
    return CompareKind(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

/** Orders two items by kind, as winCompKindItem does. */
s32 winCompKindItem2(const void* a, const void* b) {
    return CompareKind(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

/** Orders two entries of the badge menu's list by kind. */
s32 winCompKindBadge(const void* a, const void* b) {
    return CompareKind(static_cast<const WinBadgeEntry*>(a)->id, static_cast<const WinBadgeEntry*>(b)->id);
}

/** Orders two entries of the badge menu's list by kind, last to first. */
s32 winCompKindBadgeReverse(const void* a, const void* b) {
    return CompareKindReverse(static_cast<const WinBadgeEntry*>(a)->id,
                              static_cast<const WinBadgeEntry*>(b)->id);
}

/** Orders two items by kind, last to first. */
s32 winCompKindItemReverse(const void* a, const void* b) {
    return CompareKindReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

/** Orders two items by kind, last to first, as winCompKindItemReverse does. */
s32 winCompKindItemReverse2(const void* a, const void* b) {
    return CompareKindReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

namespace {

/** Writes the name of item `id` in UTF-8, or nothing when the item has no name. */
inline void GetItemName(char* name, s32 size, s32 id) {
    msg::Manager* manager = msg::g_Manager;
    const char* label = GetItemDataAt(static_cast<s16>(id))->labelName;
    if (label != nullptr) {
        u16 text[0x400];
        manager->copyLabelText(text, sizeof(text), label, false, true, false);
        nn::util::ConvertStringUtf16NativeToUtf8(name, size, text);
    } else {
        name[0] = '\0';
    }
}

/** Orders two items by their names. */
inline s32 CompareName(s32 a, s32 b) {
    char nameA[0x80];
    char nameB[0x80];
    GetItemName(nameA, sizeof(nameA), a);
    GetItemName(nameB, sizeof(nameB), b);
    return std::strcmp(nameA, nameB);
}

/** Orders two items by their names, last to first. */
inline s32 CompareNameReverse(s32 a, s32 b) {
    char nameA[0x80];
    char nameB[0x80];
    GetItemName(nameA, sizeof(nameA), a);
    GetItemName(nameB, sizeof(nameB), b);
    return std::strcmp(nameB, nameA);
}

}  // namespace

/** Orders two entries of the badge menu's list by name. */
s32 winCompNameBadge(const void* a, const void* b) {
    return CompareName(static_cast<const WinBadgeEntry*>(a)->id, static_cast<const WinBadgeEntry*>(b)->id);
}

/** Orders two entries of the badge menu's list by name, last to first. */
s32 winCompNameBadgeReverse(const void* a, const void* b) {
    return CompareNameReverse(static_cast<const WinBadgeEntry*>(a)->id,
                              static_cast<const WinBadgeEntry*>(b)->id);
}

/** Sorts the badge menu's list by name. */
void winSortBadgeListAiueo(WinWork* wp) {
    QQSortCompare compare = winCompNameBadge;
    if (wp->sortDescending != 0) {
        compare = winCompNameBadgeReverse;
    }
    qqsort(wp->badgeEntries, wp->badgeEntryCount, sizeof(wp->badgeEntries[0]), compare);
    wp->badgeCursor[1] = 0;
    wp->badgeTop[1] = 0;
}

/** Sorts the badge menu's list by kind. */
void winSortBadgeListKind(WinWork* wp) {
    QQSortCompare compare = winCompKindBadge;
    if (wp->sortDescending != 0) {
        compare = winCompKindBadgeReverse;
    }
    qqsort(wp->badgeEntries, wp->badgeEntryCount, sizeof(wp->badgeEntries[0]), compare);
    wp->badgeCursor[1] = 0;
    wp->badgeTop[1] = 0;
}

namespace {

/** Sorts the `count` items of a list and puts its cursor back at the top. */
inline void SortItemList(s16* ids, const s32& count, WinListView& view, QQSortCompare compare) {
    qqsort(ids, count, sizeof(ids[0]), compare);
    view.cursor = 0;
    view.scroll = 0.0f;
    view.top = 0;
    view.topPrev = 0;
}

}  // namespace

namespace {

/**
 * Whether the game's language sorts names by their places in the message sort table instead of by their text:
 * Chinese and Korean.
 */
inline bool IsSortTableLanguage() {
    switch (sys::g_Language) {
    case nn::settings::Language_Chinese:
    case nn::settings::Language_Korean:
    case nn::settings::Language_Taiwanese:
    case nn::settings::Language_SimplifiedChinese:
    case nn::settings::Language_TraditionalChinese:
        return true;
    default:
        return false;
    }
}

}  // namespace

namespace {

/** Where a letter's kind puts it in the mail list. */
inline u32 MailKindOrder(const wld::fld::data::UIMailData* data) {
    if ((data->flags & wld::fld::data::UI_MAIL_KIND_MASK) != 0) {
        return 0;
    }
    if ((data->flags & wld::fld::data::UI_MAIL_SECOND) != 0) {
        return 1;
    }
    if ((data->flags & wld::fld::data::UI_MAIL_THIRD) != 0) {
        return 2;
    }
    return 3;
}

}  // namespace

/** Writes a letter's title in UTF-8, or nothing when it has none. */
// FAKE: not in the anonymous namespace: the compiler would then read the title before the manager.
inline void GetMailTitle(char* out, s32 size, const wld::fld::data::UIMailData* data) {
    msg::Manager* manager = msg::g_Manager;
    u16 text[0x400];
    const char* label = data->title;
    if (label != nullptr) {
        manager->copyLabelText(text, sizeof(text), label, false, true, false);
        nn::util::ConvertStringUtf16NativeToUtf8(out, size, text);
    } else {
        out[0] = '\0';
    }
}

namespace {

/** Writes the text with this label in UTF-8, or nothing when there is no label. */
inline void GetLabelText(char* out, s32 size, const char* label) {
    msg::Manager* manager = msg::g_Manager;
    u16 text[0x400];
    if (label != nullptr) {
        manager->copyLabelText(text, sizeof(text), label, false, true, false);
        nn::util::ConvertStringUtf16NativeToUtf8(out, size, text);
    } else {
        out[0] = 0;
    }
}

/** The place of a letter's title in the message sort table. */
inline u32 MailSortIndex(const wld::fld::data::UIMailData* data) {
    return data->title != nullptr ? msg::g_Manager->getSortIndex(data->title) : 0;
}

}  // namespace

/** Orders two letters by kind, then by title. */
s32 winCompMailName(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    const wld::fld::data::UIMailData* dataA = FindMailData(mailA->name.c_str());
    const wld::fld::data::UIMailData* dataB = FindMailData(mailB->name.c_str());
    u32 kindA = MailKindOrder(dataA);
    u32 kindB = MailKindOrder(dataB);
    if (kindA > kindB) {
        return 1;
    }
    if (kindA < kindB) {
        return -1;
    }
    s32 result;
    if (IsSortTableLanguage()) {
        u32 indexA = MailSortIndex(dataA);
        u32 indexB = MailSortIndex(dataB);
        if (indexA > indexB) {
            return 1;
        }
        result = -(indexA < indexB);
    } else {
        char titleA[0x80];
        char titleB[0x80];
        GetMailTitle(titleA, sizeof(titleA), dataA);
        GetMailTitle(titleB, sizeof(titleB), dataB);
        result = std::strcmp(titleA, titleB);
    }
    if (result != 0) {
        return result;
    }
    if (mailA->order > mailB->order) {
        return 1;
    }
    return -(mailA->order < mailB->order);
}

/** Orders two letters by kind, then by title, last to first. */
s32 winCompMailNameReverse(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    const wld::fld::data::UIMailData* dataA = FindMailData(mailA->name.c_str());
    const wld::fld::data::UIMailData* dataB = FindMailData(mailB->name.c_str());
    u32 kindA = MailKindOrder(dataA);
    u32 kindB = MailKindOrder(dataB);
    if (kindA < kindB) {
        return 1;
    }
    if (kindA > kindB) {
        return -1;
    }
    s32 result;
    if (IsSortTableLanguage()) {
        u32 indexA = MailSortIndex(dataA);
        u32 indexB = MailSortIndex(dataB);
        if (indexA < indexB) {
            return 1;
        }
        result = -(indexA > indexB);
    } else {
        char titleA[0x80];
        char titleB[0x80];
        GetMailTitle(titleA, sizeof(titleA), dataA);
        GetMailTitle(titleB, sizeof(titleB), dataB);
        result = std::strcmp(titleB, titleA);
    }
    if (result != 0) {
        return result;
    }
    if (mailA->order < mailB->order) {
        return 1;
    }
    return -(mailA->order > mailB->order);
}

/** Orders two letters by arrival. */
s32 winCompMailOrder(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    if (mailA->order > mailB->order) {
        return 1;
    }
    return -(mailA->order < mailB->order);
}

/** Orders two letters by arrival, last to first. */
s32 winCompMailOrderReverse(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    if (mailA->order < mailB->order) {
        return 1;
    }
    return -(mailA->order > mailB->order);
}

/** Sorts the mail list by title. */
void winSortMailAiueo(WinWork* wp) {
    QQSortCompare compare = winCompMailName;
    if (wp->sortDescending != 0) {
        compare = winCompMailNameReverse;
    }
    qqsort(wp->mails, wp->mailCount, sizeof(wp->mails[0]), compare);
    wp->mailSelect = 0;
    wp->mailScroll = 0.0f;
    wp->mailCursor = 0;
    wp->mailTop = 0;
}

/** Sorts the mail list by arrival. */
void winSortMailOrder(WinWork* wp) {
    QQSortCompare compare = winCompMailOrder;
    if (wp->sortDescending != 0) {
        compare = winCompMailOrderReverse;
    }
    qqsort(wp->mails, wp->mailCount, sizeof(wp->mails[0]), compare);
    wp->mailSelect = 0;
    wp->mailScroll = 0.0f;
    wp->mailCursor = 0;
    wp->mailTop = 0;
}

namespace {

/** Whether badge `a` comes after badge `b` by BP, first to last: more BP, or as much and a later kind. */
inline bool IsBpAfter(s16 a, s16 b) {
    if (GetItemData(a)->needBp > GetItemData(b)->needBp) {
        return true;
    }
    return GetItemData(a)->needBp == GetItemData(b)->needBp &&
           GetItemData(a)->kindOrder > GetItemData(b)->kindOrder;
}

/** Whether badge `a` comes after badge `b` by BP, last to first. */
inline bool IsBpAfterReverse(s16 a, s16 b) {
    if (GetItemData(a)->needBp < GetItemData(b)->needBp) {
        return true;
    }
    return GetItemData(a)->needBp == GetItemData(b)->needBp &&
           GetItemData(a)->kindOrder < GetItemData(b)->kindOrder;
}

}  // namespace

/** Sorts the badge menu's list by BP. */
void winSortBadgeListBp(WinWork* wp) {
    if (wp->sortDescending == 0) {
        for (s32 i = 0; i < wp->badgeEntryCount - 1; i++) {
            for (s32 j = i + 1; j < wp->badgeEntryCount; j++) {
                if (IsBpAfter(wp->badgeEntries[i].id, wp->badgeEntries[j].id)) {
                    std::swap(wp->badgeEntries[i], wp->badgeEntries[j]);
                }
            }
        }
    } else {
        for (s32 i = 0; i < wp->badgeEntryCount - 1; i++) {
            for (s32 j = i + 1; j < wp->badgeEntryCount; j++) {
                if (IsBpAfterReverse(wp->badgeEntries[i].id, wp->badgeEntries[j].id)) {
                    std::swap(wp->badgeEntries[i], wp->badgeEntries[j]);
                }
            }
        }
    }
    wp->badgeCursor[1] = 0;
    wp->badgeTop[1] = 0;
}

/** Sorts the log's badge list by BP. */
void winSortLogBadgeBp(WinWork* wp) {
    if (wp->sortDescending == 0) {
        for (s32 i = 0; i < wp->logBadgeCount - 1; i++) {
            for (s32 j = i + 1; j < wp->logBadgeCount; j++) {
                if (IsBpAfter(wp->logBadgeIds[i], wp->logBadgeIds[j])) {
                    std::swap(wp->logBadgeIds[i], wp->logBadgeIds[j]);
                }
            }
        }
    } else {
        for (s32 i = 0; i < wp->logBadgeCount - 1; i++) {
            for (s32 j = i + 1; j < wp->logBadgeCount; j++) {
                if (IsBpAfterReverse(wp->logBadgeIds[i], wp->logBadgeIds[j])) {
                    std::swap(wp->logBadgeIds[i], wp->logBadgeIds[j]);
                }
            }
        }
    }
    wp->logBadgeView.cursor = 0;
    wp->logBadgeView.scroll = 0.0f;
    wp->logBadgeView.top = 0;
    wp->logBadgeView.topPrev = 0;
}

/** Orders two items (by index in the item table) by name. */
s32 winCompNameItem(const void* a, const void* b) {
    return CompareName(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

/** Orders two items by name, last to first. */
s32 winCompNameItemReverse(const void* a, const void* b) {
    return CompareNameReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

/** Orders two items by name. */
s32 winCompNameItem2(const void* a, const void* b) {
    return CompareName(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

/** Orders two items by name, last to first, as winCompNameItemReverse does. */
s32 winCompNameItemReverse2(const void* a, const void* b) {
    return CompareNameReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

/** Sorts the log's badge list by name. */
void winSortLogBadgeAiueo(WinWork* wp) {
    bool desc = wp->sortDescending != 0;
    // FAKE: IsSortTableLanguage as a bit test, as in winSortLogFoodAiueo.
    u32 lang = sys::g_Language - 6;
    bool byTable = lang < 11 && ((0x623u >> lang) & 1) != 0;
    s32 n = wp->logBadgeCount;
    QQSortCompare reverse = byTable ? msg::CompareItemSortIndexReverse : winCompNameItemReverse;
    QQSortCompare compare = byTable ? msg::CompareItemSortIndex : winCompNameItem;
    qqsort(wp->logBadgeIds, n, sizeof(wp->logBadgeIds[0]), desc ? reverse : compare);
    wp->logBadgeView.cursor = 0;
    wp->logBadgeView.scroll = 0.0f;
    wp->logBadgeView.top = 0;
    wp->logBadgeView.topPrev = 0;
}

/** Sorts the log's recipe list by name. */
void winSortLogFoodAiueo(WinWork* wp) {
    bool desc = wp->sortDescending != 0;
    // FAKE: IsSortTableLanguage as a test of one bit for each language (6, 7, 11, 15 and 16); its switch would
    // become a table of the compare functions.
    u32 lang = sys::g_Language - 6;
    bool byTable = lang < 11 && ((0x623u >> lang) & 1) != 0;
    // SortItemList written out: the count is read before the compare functions are chosen.
    s32 n = wp->logFoodCount;
    QQSortCompare reverse = byTable ? msg::CompareItemSortIndexReverse : winCompNameItemReverse2;
    QQSortCompare compare = byTable ? msg::CompareItemSortIndex : winCompNameItem2;
    qqsort(wp->logFoodIds, n, sizeof(wp->logFoodIds[0]), desc ? reverse : compare);
    wp->logFoodView.cursor = 0;
    wp->logFoodView.scroll = 0.0f;
    wp->logFoodView.top = 0;
    wp->logFoodView.topPrev = 0;
}

/** Sorts the log's badge list by kind. */
void winSortLogBadgeKind(WinWork* wp) {
    SortItemList(wp->logBadgeIds, wp->logBadgeCount, wp->logBadgeView,
                 wp->sortDescending == 0 ? winCompKindItem : winCompKindItemReverse);
}

/** Sorts the log's recipe list by kind. */
void winSortLogFoodKind(WinWork* wp) {
    SortItemList(wp->logFoodIds, wp->logFoodCount, wp->logFoodView,
                 wp->sortDescending == 0 ? winCompKindItem2 : winCompKindItemReverse2);
}

namespace {

/** The pouch's sort type `type`, last to first when the sort window says so. */
inline s32 PouchSortType(const WinWork* wp, s32 type) {
    return wp->sortDescending == 0 ? type : type + pouch::POUCH_SORT_REVERSE;
}

/** Sorts the pouch's items or important things and rebuilds list `list` of the item menu. */
inline void SortItems(WinWork* wp, s32 type, s32 list) {
    pouch::g_PouchData->sortItems(PouchSortType(wp, type));
    winItemListRefresh(wp);
    wp->itemCursor[list] = 0;
    wp->itemTop[list] = 0;
}

/** Sorts the pouch's badges and rebuilds the badge menu's list. */
inline void SortBadges(WinWork* wp, s32 type) {
    pouch::g_PouchData->sortItems(PouchSortType(wp, type));
    winBadgeListRefresh(wp);
    wp->badgeCursor[0] = 0;
    wp->badgeTop[0] = 0;
}

}  // namespace

/** Sorts the pouch's items by name. */
void winSortItemAiueo(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_ITEM_AIUEO, WIN_ITEM_LIST_ITEM);
}

/** Sorts the pouch's items by kind. */
void winSortItemKind(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_ITEM_KIND, WIN_ITEM_LIST_ITEM);
}

/** Sorts the pouch's important things by name. */
void winSortKeyAiueo(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_KEY_AIUEO, WIN_ITEM_LIST_KEY);
}

/** Sorts the pouch's important things by kind. */
void winSortKeyKind(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_KEY_KIND, WIN_ITEM_LIST_KEY);
}

/** Sorts the pouch's badges by name. */
void winSortBadgeAiueo(WinWork* wp) {
    SortBadges(wp, pouch::POUCH_SORT_BADGE_AIUEO);
}

/** Sorts the pouch's badges by kind. */
void winSortBadgeKind(WinWork* wp) {
    SortBadges(wp, pouch::POUCH_SORT_BADGE_KIND);
}

/** Sorts the pouch's badges by BP. */
void winSortBadgeBp(WinWork* wp) {
    // The badges are sorted twice.
    pouch::g_PouchData->sortItems(PouchSortType(wp, pouch::POUCH_SORT_BADGE_BP));
    SortBadges(wp, pouch::POUCH_SORT_BADGE_BP);
}

/** Sorts the tattle log by number. */
void winSortLogEnemyNumber(WinWork* wp) {
    if (wp->sortDescending == 0) {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const MonosiriData* a, const MonosiriData* b) { return a->picture < b->picture; });
    } else {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const MonosiriData* a, const MonosiriData* b) { return a->picture > b->picture; });
    }
    wp->logEnemyCursor = 0;
    wp->logEnemyTop = 0;
}

namespace {

/** The map codes of the tattle log's places, in the order the log sorts them. */
const char* const s_MonosiriPlaceOrder[] = {
    "nara", "gor", "tik", "shiga", "hei", "nok", "stn", "gon", "win", "hou", "mri", "tou", "usu",
    "gra",  "jin", "muj", "dou",   "hom", "eki", "rsh", "pik", "sin", "bom1", "moo", "aji", "las",
};

/**
 * The message of the place the tattle log shows for the unit kind called `kind`: the one its data gives when
 * that is fixed or is the unknown place, else the place it was met in.
 */
inline const char* GetMonosiriPlaceLabel(const char* kind) {
    const MonosiriData* data = GetMonosiriData(kind);
    if (data != nullptr &&
        (data->placeFixed || (data->place != nullptr && std::strcmp(data->place, "menu_monosiri_nara") == 0))) {
        return data->place;
    }
    s32 index = GetMonosiriPlaceIndex(kind);
    if (index != 0) {
        return g_MonosiriPlaces[index].label;
    }
    // FAKE: an empty asm hides `data`, so that it is tested again after the place's index.
    FAKE_VALUE(data);
    if (data != nullptr && data->place != nullptr) {
        return data->place;
    }
    return "menu_monosiri_nara";
}

/** Where the place whose message is `label` comes in the tattle log's order; first when unknown. */
inline s32 GetMonosiriPlaceOrder(const char* label) {
    for (s32 i = 0; i < static_cast<s32>(sizeof(s_MonosiriPlaceOrder) / sizeof(s_MonosiriPlaceOrder[0])); i++) {
        char name[0x40];
        std::sprintf(name, "menu_monosiri_%s", s_MonosiriPlaceOrder[i]);
        if (std::strcmp(name, label) == 0) {
            return i;
        }
    }
    return 0;
}

}  // namespace

/** Sorts the tattle log by the place the enemies are found in. */
void winSortLogEnemyPlace(WinWork* wp) {
    {
        std::unordered_map<std::string_view, s32> order;
        for (const MonosiriData* const& entry : wp->logEnemies) {
            std::string kind = "UNITKIND_ENEMY_" + std::string(entry->kind);
            const char* place = GetMonosiriPlaceLabel(kind.c_str());
            s32 placeOrder = GetMonosiriPlaceOrder(place);
            order.emplace(std::string_view(entry->kind), placeOrder);
        }
        if (wp->sortDescending == 0) {
            std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                      [&order](const MonosiriData* a, const MonosiriData* b) {
                          s32 orderA = order[a->kind];
                          s32 orderB = order[b->kind];
                          if (orderA == orderB) {
                              if (a->placeEtc == b->placeEtc) {
                                  return a->picture < b->picture;
                              }
                              return !a->placeEtc && b->placeEtc;
                          }
                          return orderA < orderB;
                      });
        } else {
            std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                      [&order](const MonosiriData* a, const MonosiriData* b) {
                          s32 orderA = order[a->kind];
                          s32 orderB = order[b->kind];
                          if (orderA == orderB) {
                              if (a->placeEtc == b->placeEtc) {
                                  return a->picture > b->picture;
                              }
                              return a->placeEtc && !b->placeEtc;
                          }
                          return orderA > orderB;
                      });
        }
    }
    wp->logEnemyCursor = 0;
    wp->logEnemyTop = 0;
}

/** Sorts the tattle log by name. */
void winSortLogEnemyAiueo(WinWork* wp) {
    if (wp->sortDescending == 0) {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const MonosiriData* a, const MonosiriData* b) {
                      const char* nameA = a->name;
                      const char* nameB = b->name;
                      if (pouch::GswEvent().CompareLE("STG4_14")) {
                          if (std::strcmp(a->kind, "RAMPELL") == 0) {
                              nameA = "btl_un_rampell";
                          }
                          if (std::strcmp(b->kind, "RAMPELL") == 0) {
                              nameB = "btl_un_rampell";
                          }
                      }
                      if (IsSortTableLanguage()) {
                          u32 indexA = msg::g_Manager->getSortIndex(nameA);
                          u32 indexB = msg::g_Manager->getSortIndex(nameB);
                          if (indexA != indexB) {
                              return indexA < indexB;
                          }
                          return a->picture < b->picture;
                      }
                      char textA[0x80];
                      char textB[0x80];
                      GetLabelText(textA, sizeof(textA), nameA);
                      GetLabelText(textB, sizeof(textB), nameB);
                      s32 order = std::strcmp(textA, textB);
                      if (order != 0) {
                          return order < 0;
                      }
                      return a->picture < b->picture;
                  });
    } else {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const MonosiriData* a, const MonosiriData* b) {
                      const char* nameA = a->name;
                      const char* nameB = b->name;
                      if (pouch::GswEvent().CompareLE("STG4_14")) {
                          if (std::strcmp(a->kind, "RAMPELL") == 0) {
                              nameA = "btl_un_rampell";
                          }
                          if (std::strcmp(b->kind, "RAMPELL") == 0) {
                              nameB = "btl_un_rampell";
                          }
                      }
                      if (IsSortTableLanguage()) {
                          u32 indexA = msg::g_Manager->getSortIndex(nameA);
                          u32 indexB = msg::g_Manager->getSortIndex(nameB);
                          if (indexA != indexB) {
                              return indexA > indexB;
                          }
                          return a->picture > b->picture;
                      }
                      char textA[0x80];
                      char textB[0x80];
                      GetLabelText(textA, sizeof(textA), nameA);
                      GetLabelText(textB, sizeof(textB), nameB);
                      s32 order = std::strcmp(textA, textB);
                      if (order != 0) {
                          return order > 0;
                      }
                      return a->picture > b->picture;
                  });
    }
    wp->logEnemyCursor = 0;
    wp->logEnemyTop = 0;
}

namespace {

/** The animation on channel `channel` of `model`. */
inline gfx::ModelAnim* GetAnim(BindModel* model, s32 channel) {
    return model->m_Obj->m_AnimSet->m_Anims[channel].get();
}

/** Stops the animation on channel `channel` of `model` at `frame`. */
inline void StopAnimAt(BindModel* model, s32 channel, f32 frame) {
    if (GetAnim(model, channel) != nullptr && GetAnim(model, channel)->m_FrameCtrl != nullptr) {
        GetAnim(model, channel)->setFrame(frame);
    }
    if (GetAnim(model, channel) != nullptr) {
        GetAnim(model, channel)->m_Speed = 0.0f;
    }
}

}  // namespace

/** Sets the scroll bar `name` of `model` for a list showing `visible` of `count` rows from row `top`. */
void winScrollBar(BindModel* model, s32 top, s32 count, s32 visible, std::string name) {
    f32 move = 0.0f;
    f32 ratio = 100.0f;
    if (count != 0 && top < count) {
        s32 moveInt = std::fmin(std::fmax(top * 100.0f / count, 0.0f), 100.0f);
        s32 ratioInt = std::fmin(std::fmax(visible * 100.0f / count, 0.0f), 100.0f);
        if (moveInt + ratioInt > 100 || top + visible >= count) {
            ratioInt = 100 - moveInt;
        }
        move = moveInt;
        ratio = ratioInt;
    }
    model->m_Obj->m_AnimSet->play((name + "_Move").c_str(), 2, 0);
    StopAnimAt(model, 2, move);
    model->m_Obj->m_AnimSet->play((name + "_Ratio").c_str(), 1, 0);
    StopAnimAt(model, 1, ratio);
}

/** Plays the animation `name`_Type_`type` of `model`: the look of a scroll bar or gauge. */
void winPlayTypeAnim(BindModel* model, const std::string& name, const std::string& type) {
    model->m_Obj->m_AnimSet->play((name + "_Type_" + type).c_str(), 0, 0);
}

/** Sets the scroll bar `name` on locator `part` of menu `menu` (null: the menu's own layout); see winScrollBar. */
void winMenuScrollBar(WinWork* wp, s32 menu, const char* part, s32 top, s32 count, s32 visible,
                      std::string name) {
    winScrollBar(winGetMenuModel(wp, menu, part), top, count, visible, name);
}

/** The locator of button `index` of a sort window with `count` buttons. */
static std::string winSortButtonName(s32 count, s32 index) {
    return std::string("Lct_Btn") + std::to_string(count) + "_" + std::to_string(index + 1);
}

namespace {

/** Closes the sort window, with its sound. */
// FAKE: always_inline: winSortCheck has this in place, while winSortClose stays a function.
__attribute__((always_inline)) inline void SortCloseBody() {
    Layer* sort = g_Manager->findBind("Wdw_Sort");
    if (sort != nullptr) {
        sort->playAnim("Wdw_Sort_Out", 1, false, false, false);
    }
    PlayMenuSe("SE_SYS_Menu_Sort_Out");
}

}  // namespace

/** Closes the sort window. */
// FAKE: noinline: the original calls it as a function from the menus.
__attribute__((noinline)) void winSortClose(WinWork* wp) {
    SortCloseBody();
}

/** Closes the sort window once it is done; returns whether it is still open. */
bool winSortCheck(WinWork* wp) {
    s32 busy = wp->sortState;
    if (busy == 0) {
        SortCloseBody();
    }
    return busy != 0;
}

namespace {

/** The buttons of each kind of sort window, each list ended by an empty entry. */
const WinSortData s_SortItem[] = {
    {"Wdw_Sort_Btn01", "msg_menu_sort_aiueo", winSortItemAiueo},
    {"Wdw_Sort_Btn02", "msg_menu_sort_kind", winSortItemKind},
    {nullptr, nullptr, nullptr},
};
const WinSortData s_SortKey[] = {
    {"Wdw_Sort_Btn01", "msg_menu_sort_aiueo", winSortKeyAiueo},
    {"Wdw_Sort_Btn02", "msg_menu_sort_kind", winSortKeyKind},
    {nullptr, nullptr, nullptr},
};
const WinSortData s_SortBadge[] = {
    {"Wdw_Sort_Btn01", "msg_menu_sort_aiueo", winSortBadgeAiueo},
    {"Wdw_Sort_Btn02", "msg_menu_sort_kind", winSortBadgeKind},
    {"Wdw_Sort_Btn03", "msg_menu_sort_bp", winSortBadgeBp},
    {nullptr, nullptr, nullptr},
};
const WinSortData s_SortBadgeList[] = {
    {"Wdw_Sort_Btn01", "msg_menu_sort_aiueo", winSortBadgeListAiueo},
    {"Wdw_Sort_Btn02", "msg_menu_sort_kind", winSortBadgeListKind},
    {"Wdw_Sort_Btn03", "msg_menu_sort_bp", winSortBadgeListBp},
    {nullptr, nullptr, nullptr},
};
const WinSortData s_SortLogBadge[] = {
    {"Wdw_Sort_Btn01", "msg_menu_sort_aiueo", winSortLogBadgeAiueo},
    {"Wdw_Sort_Btn02", "msg_menu_sort_kind", winSortLogBadgeKind},
    {"Wdw_Sort_Btn03", "msg_menu_sort_bp", winSortLogBadgeBp},
    {nullptr, nullptr, nullptr},
};
const WinSortData s_SortLogFood[] = {
    {"Wdw_Sort_Btn01", "msg_menu_sort_aiueo", winSortLogFoodAiueo},
    {"Wdw_Sort_Btn02", "msg_menu_sort_kind", winSortLogFoodKind},
    {nullptr, nullptr, nullptr},
};
const WinSortData s_SortLogEnemy[] = {
    {"Wdw_Sort_Btn04", "msg_menu_sort_number", winSortLogEnemyNumber},
    {"Wdw_Sort_Btn05", "msg_menu_sort_place", winSortLogEnemyPlace},
    {"Wdw_Sort_Btn01", "msg_menu_sort_aiueo", winSortLogEnemyAiueo},
    {nullptr, nullptr, nullptr},
};
const WinSortData s_SortMail[] = {
    {"Wdw_Sort_Btn06", "msg_menu_sort_aiueo", winSortMailAiueo},
    {"Wdw_Sort_Btn04", "msg_menu_sort_number", winSortMailOrder},
    {nullptr, nullptr, nullptr},
};

}  // namespace

const WinSortData* const g_WinSortData[WIN_SORT_KIND_COUNT] = {
    s_SortItem, s_SortKey, s_SortBadge, s_SortBadgeList, s_SortLogBadge, s_SortLogFood, s_SortLogEnemy, s_SortMail,
};

namespace {

/** The check mark of sort button `index`: on, the way the list is sorted, for the button of the last sort. */
inline const char* SortCheckAnim(const WinWork* wp, s32 index) {
    if (index != wp->sortCursor) {
        return "Btn_Common_Sort_Check_Off";
    }
    return wp->sortDescending != 0 ? "Btn_Common_Sort_Check_On_Descending" : "Btn_Common_Sort_Check_On_Ascending";
}

}  // namespace

/** Opens the sort window over list kind `kind`, sliding in to (x, y). */
void winSortEntry(WinWork* wp, s32 kind, f32 x, f32 y) {
    s32 count = 0;
    while (g_WinSortData[kind][count].msg != nullptr) {
        count++;
    }
    wp->sortKind = kind;
    wp->sortCount = count;
    wp->sortCursor = wp->sortTypes[kind] / 2;
    wp->sortDescending = wp->sortTypes[kind] & 1;
    wp->sortToX = x;
    wp->sortY = y;
    wp->sortToY = y;
    g_WinWork.flags |= WIN_CURSOR_HIDDEN;
    wp->sortX = -1000.0f;
    wp->sortState = WIN_SORT_STATE_OPENING;
    Layer* sort = g_Manager->findBind("Wdw_Sort");
    if (sort == nullptr) {
        return;
    }
    sort->show();
    if (sort->m_Model != nullptr) {
        float32x4_t pos = {0.0f, 0.0f, 130.0f, 0.0f};
        sort->m_Model->m_Translate = pos;
    }
    sort->playAnim(wp->sortCount == 2 ? "Wdw_Sort_ViewBtn2" : "Wdw_Sort_ViewBtn3", 0, false, false, false);
    sort->playAnim("Wdw_Sort_In", 1, false, false, false);
    const char* state = "Wdw_Sort_Off";
    if (wp->sortUsed[wp->sortKind]) {
        state = wp->sortDescending != 0 ? "Wdw_Sort_On_Descending" : "Wdw_Sort_On_Ascending";
    }
    sort->playAnim(state, 2, false, false, false);
    for (s32 i = 0; i < wp->sortCount; i++) {
        std::string button = winSortButtonName(wp->sortCount, i);
        const char* name = button.c_str();
        sort->playPartAnim(name, i == wp->sortCursor ? "Btn_Common_Sort_Select" : "Btn_Common_Sort_Default", 0, false,
                           false, false);
        const char* checkAnim = "Btn_Common_Sort_Check_Off";
        if (wp->sortUsed[wp->sortKind] && i == wp->sortCursor) {
            checkAnim = SortCheckAnim(wp, i);
        }
        sort->playPartAnim(name, checkAnim, 1, false, false, false);
    }
    snd::se::Play("", "SE_SYS_Menu_Sort_In", snd::Fade(0.0f), 0.0f, 1.0f);
}

/** Plays the sound of a sort, by the menu and list that is sorted. */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
__attribute__((always_inline)) static inline void winSortSe(WinWork* wp) {
    switch (wp->sheets[0].menu) {
    case WIN_MENU_ITEM:
        switch (wp->itemList) {
        case WIN_ITEM_LIST_ITEM:
            snd::se::Play("", "SE_SYS_Menu_Item_Sort", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case WIN_ITEM_LIST_KEY:
            snd::se::Play("", "SE_SYS_Menu_Item_Sort_KeyItem", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        case WIN_ITEM_LIST_MAIL:
            snd::se::Play("", "SE_SYS_Menu_Item_Sort_Mail", snd::Fade(0.0f), 0.0f, 1.0f);
            break;
        }
        break;
    case WIN_MENU_BADGE:
        snd::se::Play("", "SE_SYS_Menu_Badge_Sort", snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case WIN_MENU_LOG:
        winLogSortSe(wp);
        break;
    }
}

/**
 * One frame of the sort window with the buttons pressed `trigger` and held `repeat`: chooses a sort and runs
 * it.
 */
void winSortMain(WinWork* wp, u32 trigger, u32 repeat) {
    s32 cursor = wp->sortCursor;
    bool sorted = false;
    if (trigger & (WIN_KEY_B | WIN_KEY_X)) {
        if (wp->sheets[0].menu == WIN_MENU_BADGE) {
            s32 badges = 0;
            pouch::PouchData* pouchData = pouch::g_PouchData;
            for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                if (pouchData->haveBadges[i] != "ITEM_NULL") {
                    badges++;
                }
            }
            if (badges == 0) {
                g_WinWork.flags |= WIN_CURSOR_HIDDEN;
            }
        }
        wp->sortState = WIN_SORT_STATE_CLOSED;
        wp->sortToX = -600.0f;
    } else if (repeat & WIN_KEY_STICK_UP) {
        if (cursor != 0) {
            wp->sortCursor = cursor - 1;
        } else if (trigger & WIN_KEY_STICK_UP) {
            wp->sortCursor = wp->sortCount - 1;
        }
    } else if (repeat & WIN_KEY_STICK_DOWN) {
        if (cursor != wp->sortCount - 1) {
            wp->sortCursor = cursor + 1;
        } else if (trigger & WIN_KEY_STICK_DOWN) {
            wp->sortCursor = 0;
        }
    } else if (trigger & WIN_KEY_A) {
        // The first sort of a kind runs first to last; the same button again turns the order.
        s32 kind = wp->sortKind;
        if (!wp->sortUsed[kind]) {
            wp->sortUsed[kind] = true;
            wp->sortDescending = 0;
        } else if (wp->sortTypes[kind] == wp->sortDescending + wp->sortCursor * 2) {
            wp->sortDescending = 1 - wp->sortDescending;
        }
        g_WinSortData[wp->sortKind][wp->sortCursor].func(wp);
        s32& type = wp->sortTypes[wp->sortKind];
        type = wp->sortCursor * 2 + wp->sortDescending;
        winSortSe(wp);
        switch (wp->sheets[0].menu) {
        case WIN_MENU_ITEM:
            winSortItemsDone(wp);
            break;
        case WIN_MENU_BADGE:
            winBadgeButtonsUpdate(wp);
            break;
        case WIN_MENU_LOG:
            winLogListUpdate(wp);
            break;
        }
        sorted = true;
    } else if (trigger & WIN_KEY_CLOSE) {
        wp->sortState = WIN_SORT_STATE_CLOSED;
        wp->sortToX = -600.0f;
    }
    if (wp->sortState != WIN_SORT_STATE_CLOSED) {
        s32 selected = wp->sortCursor;
        std::string chosen = winSortButtonName(wp->sortCount, selected);
        Layer* sort = g_Manager->findBind("Wdw_Sort");
        if (sort != nullptr) {
            if (sorted) {
                for (s32 i = 0; i < wp->sortCount; i++) {
                    std::string button = winSortButtonName(wp->sortCount, i);
                    sort->playPartAnim(button.c_str(),
                                       i == wp->sortCursor ? "Btn_Common_Sort_Push" : "Btn_Common_Sort_Default", 0,
                                       true, false, false);
                    sort->playPartAnim(button.c_str(), SortCheckAnim(wp, i), 1, false, false, false);
                    sort->playAnim(wp->sortDescending != 0 ? "Wdw_Sort_On_Descending" : "Wdw_Sort_On_Ascending", 2,
                                   false, false, false);
                }
            } else if (cursor != selected) {
                snd::se::Play("", "SE_SYS_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
                for (s32 i = 0; i < wp->sortCount; i++) {
                    std::string button = winSortButtonName(wp->sortCount, i);
                    sort->playPartAnim(button.c_str(),
                                       i == wp->sortCursor ? "Btn_Common_Sort_Select" : "Btn_Common_Sort_Default", 0,
                                       false, false, false);
                }
            }
            bool ended = sort->m_Parts.empty();
            if (!ended) {
                gfx::ModelAnim* anim = sort->m_Model->m_Obj->m_AnimSet->m_Anims[1].get();
                ended = anim == nullptr || anim->isEnd();
            }
            if (ended) {
                winCursorPosSet(wp, sort->getLocatorPos(chosen.c_str(), "Lct_C_"));
            }
        }
        winExplainSet(wp, 0, g_WinSortData[wp->sortKind][wp->sortCursor].msg, "", "", -1);
    }
    wp->sortX += (wp->sortToX - wp->sortX) * 0.125f;
    wp->sortY += (wp->sortToY - wp->sortY) * 0.125f;
}
}  // namespace hud
}  // namespace ui
