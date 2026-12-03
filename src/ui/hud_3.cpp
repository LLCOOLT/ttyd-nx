// The pause menu's main loop and its item, badge, log and Mario menus (unit ui/hud_3, from
// 0x710049e4b0). The battle data at the end of the unit is in src/wld/btl/data/data.cpp.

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
#include "msg/manager.h"
#include "msg/pm2.h"
#include "msg/text_writer.h"
#include "nn/util/util_CharacterEncoding.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "script/game.h"
#include "snd/fade.h"
#include "snd/fnd/string_find.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "sys/qqsort.h"
#include "ui/hud/hud_3.h"
#include "ui/hud/items.h"
#include "ui/hud/monosiri.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/btl/data/unit_data.h"
#include "wld/chr/style_mode.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res.h"
#include "wld/res/res_texture.h"
#include "gfx/scene_obj.h"

namespace ui {
namespace hud {

namespace {

// Plays a menu sound effect.
inline void PlayMenuSe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

// The item data of item `id` (an index into the item table), or null when the table is missing.
inline const wld::fld::item::ItemData* GetItemData(s16 id) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return data != nullptr ? &data[id] : nullptr;
}

// The same from an index held as an int: the names' lookups widen the index in two steps.
inline const wld::fld::item::ItemData* GetItemDataAt(s32 index) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return data != nullptr ? &data[index] : nullptr;
}

// Orders two items by their kind, first to last.
inline s32 CompareKind(s16 a, s16 b) {
    if (GetItemData(a)->kindOrder > GetItemData(b)->kindOrder) {
        return 1;
    }
    return -(GetItemData(a)->kindOrder < GetItemData(b)->kindOrder);
}

// Orders two items by their kind, last to first.
inline s32 CompareKindReverse(s16 a, s16 b) {
    if (GetItemData(a)->kindOrder < GetItemData(b)->kindOrder) {
        return 1;
    }
    return -(GetItemData(a)->kindOrder > GetItemData(b)->kindOrder);
}

}  // namespace

namespace {

// Puts menu `menu`'s layout at the place of a sheet, once it is built.
inline void SetMenuPos(s32 menu, const WinSheet& sheet, f32 z) {
    if (static_cast<u32>(menu) < WIN_MENU_COUNT && !g_WinModel.m_Menus[menu].m_Parts.empty() &&
        g_WinModel.m_Menus[menu].m_Model != nullptr) {
        float32x4_t pos = {sheet.x, sheet.y, z, 0.0f};
        g_WinModel.m_Menus[menu].m_Model->m_Translate = pos;
    }
}

// The sound of tab `menu`.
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

// Pushes the sheets back and puts the open tab's on top, `timer` frames from its place; then
// places the two top sheets' menus, flips the sheets with `anim` and plays the tab's sound.
inline void PushSheet(WinWork* wp, s32 timer, const char* anim) {
    for (s32 i = 5; i > 0; i--) {
        wp->sheets[i] = wp->sheets[i - 1];
    }
    WinSheet& top = wp->sheets[0];
    top.timer = timer;
    top.menu = wp->tabs[wp->tab].menu;
    winTabSelect(wp, wp->tabs[wp->tab].menu);
    SetMenuPos(top.menu, top, 0.0f);
    SetMenuPos(wp->sheets[1].menu, wp->sheets[1], -50.0f);
    g_WinModel.m_Common.m_Model->m_Obj->m_AnimSet->play(anim, 0, 0);
    PlayMenuSe(GetTabSe(top.menu));
}

}  // namespace

void winTabPrev(WinWork* wp) {
    if (wp->tab-- <= 0) {
        wp->tab = wp->tabCount - 1;
    }
    PushSheet(wp, 30, "MainMenu_Common_SheetL");
}

void winTabNext(WinWork* wp) {
    wp->tab = wp->tab + 1 >= wp->tabCount ? 0 : wp->tab + 1;
    PushSheet(wp, 20, "MainMenu_Common_SheetR");
}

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

// Prints message `label` on text node `node` of the part on locator `part` of `layer`.
inline void SetPartLabel(Layer* layer, const char* part, const char* node, const char* label) {
    UI* ui = layer->findUI(part, node);
    if (ui != nullptr) {
        msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer;
        writer->StartPrint();
        writer->resetCursor();
        writer->printLabel(label);
        writer->EndPrint();
    }
}

// Draws the menu on sheet `sheet`.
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
    case WIN_MENU_ITEM:
        SetMenuPos(WIN_MENU_ITEM, at, z);
        winItemDisp(wp, WIN_ITEM_LIST_ITEM, at.x, at.y);
        winItemDisp(wp, WIN_ITEM_LIST_KEY, at.x, at.y);
        break;
    case WIN_MENU_BADGE:
        winBadgeDisp(camera, wp, sheet);
        break;
    case WIN_MENU_LOG: {
        SetMenuPos(WIN_MENU_LOG, at, z);
        Layer& enemies = g_WinModel.m_LogListEnemy;
        if ((wp->logState | 8) == 10 && !enemies.m_Parts.empty() && enemies.m_Model != nullptr) {
            float32x4_t pos = {at.x, at.y, 121.0f, 0.0f};
            enemies.m_Model->m_Translate = pos;
        }
        break;
    }
    case WIN_MENU_SETTING:
        SetMenuPos(WIN_MENU_SETTING, at, z);
        break;
    }
}

}  // namespace

// 0x71004a0290
void winRootDisp(s32 camera, WinWork* wp) {
    if (wp->state == 0) {
        return;
    }
    // Back to front. A sheet is drawn unless it is not used (timer -1), the one in front of it is
    // still coming in (100), or it is turning over (10, 11).
    for (s32 sheet = 5; sheet > 0; sheet--) {
        const WinSheet& at = wp->sheets[sheet];
        if (at.timer != -1 && wp->sheets[sheet - 1].timer != 100 && (at.timer & ~1) != 10) {
            DispSheet(camera, wp, sheet);
        }
    }
    DispSheet(camera, wp, 0);
    // The sort window's button texts.
    Layer* sort = g_Manager->findBind("Wdw_Sort");
    if (sort != nullptr) {
        for (s32 i = 0; i < wp->sortCount; i++) {
            std::string button = winSortButtonName(wp->sortCount, i);
            const char* msg = g_WinSortData[wp->sortKind][i].msg;
            SetPartLabel(sort, button.c_str(), "Txt_Btn", msg);
            SetPartLabel(sort, button.c_str(), "Txt_Btn_Sdw", msg);
        }
    }
    // The cursor finger, while the menu takes input and the open sheet is in place.
    Layer& finger = g_WinModel.m_CursorFinger;
    if ((wp->flags & WIN_CLOSING) != 0 || wp->sheets[0].timer != 100) {
        finger.hide();
    } else {
        if (finger.m_Model != nullptr) {
            // TODO: main reads WinWork + 0x1c8, 0x1cc and 0x1d0 here; check against cursorX/Y.
            float32x4_t pos = {wp->cursorX + 2.0f, wp->cursorY - 2.0f, wp->logWindowOffset, 0.0f};
            finger.m_Model->m_Translate = pos;
        }
        finger.show();
    }
}

// The pause menu's states (WinWork::state) besides the menus' (WIN_STATE_MENU + menu): opening,
// and choosing a tab.
const s32 WIN_STATE_OPEN = 0;
const s32 WIN_STATE_TABS = 10;

// 0x710049e8f0
s32 winRootMain(WinWork* wp) {
    s32 result = 0;
    switch (wp->state) {
    case WIN_STATE_OPEN: {
        winMenuIn(wp);
        // TODO: the tabs (wp->tabs, tabCount): Mario, the party once the story has opened it,
        // items, badges once the pouch holds one, the log, the settings; the sheets' places;
        // and the opening sound (0x710049e938-0x710049f600).
        wp->marioCursor = WIN_MARIO_CURSOR_SKILLS;
        winPartyListMake(wp);
        winItemListMake(wp);
        winBadgeListMake(wp);
        winLogListMake(wp);
        // TODO: winSettingListMake (0x7100996650), and the cursor finger's and the sort window's
        // places (-1000 off screen) and the sortUsed / sortTypes reset.
        for (s32 i = 0; i < WIN_SORT_KIND_COUNT; i++) {
            wp->sortTypes[i] = 0;
        }
        wp->state = WIN_STATE_TABS;
        switch (wp->tabs[wp->tab].menu) {
        case WIN_MENU_MARIO:
            winMarioInit(wp);
            break;
        case WIN_MENU_PARTY:
            winPartyInit(wp);
            wp->state = WIN_STATE_MENU + WIN_MENU_PARTY + 1;
            wp->flags |= 0x4000;
            break;
        case WIN_MENU_ITEM:
            winItemInit(wp);
            wp->state = WIN_STATE_MENU + WIN_MENU_ITEM + 1;
            wp->flags |= 0x4000;
            break;
        case WIN_MENU_BADGE:
            winBadgeInit(wp);
            wp->state = WIN_STATE_MENU + WIN_MENU_BADGE + 1;
            wp->flags |= 0x4000;
            break;
        case WIN_MENU_LOG:
            winLogInit(wp);
            wp->state = WIN_STATE_MENU + WIN_MENU_LOG + 1;
            wp->flags |= 0x4000;
            break;
        }
        winTabInit(wp);
        break;
    }
    case WIN_STATE_TABS:
        // TODO: B and the start key close the menu; A opens the tab once its sheet is in place
        // (timer 100, state 20); the stick's left and right turn the tabs.
        if (wp->repeat & WIN_KEY_STICK_LEFT) {
            winTabPrev(wp);
        } else if (wp->repeat & WIN_KEY_STICK_RIGHT) {
            winTabNext(wp);
        }
        break;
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
    default:
        // TODO: the settings menu's states (0x7100994d60, 0x7100995230, 0x71009959b0,
        // 0x7100996110) and the closing states: winMenuOut, then "SE_SYS_Menu_Close", the
        // renderer's event 0xe, Mario's model shown again ("mario"), winModelHide, winMarioExit,
        // winPartyExit, winMailUnitsHide, winItemWindowClose(wp, true), 0x710048a3e0 and
        // winLogExit (0x710049fa00-0x710049ff60).
        break;
    }
    // TODO: the sheets' slide, the mail list's scroll (winMailListScroll), the item and badge
    // lists' scrolls (a quarter of the way to row * 72 each frame), winLogMain2 and the sort
    // window (winSortMain with the keys pressed and repeating) (0x710049ff60-0x71004a0280).
    winLogMain2(wp);
    if (wp->sortBusy != 0) {
        winSortMain(wp, wp->trigger, wp->repeat);
    }
    return result;
}

// 0x71004af180
void winMarioSkillPush(WinWork* wp, s32 cursor) {
    if (cursor >= WIN_MARIO_CURSOR_SKILL) {
        std::string part = "Lct_Sp_Skill" + std::to_string(cursor - WIN_MARIO_CURSOR_SKILL + 1);
        g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Push", 0, true, false, false);
    }
}

// The HUD's 2D scene among the renderer's objects ("fldScene2d"), which the Mario menu's windows
// are set up in; out of line here, unlike the lookups of src/ui/hud.cpp.
// 0x71004af280
static gfx::SceneObj* FindScene2d(gfx::Renderer* renderer) {
    std::vector<gfx::Renderer::Entry>& scenes = renderer->m_Entries;
    const char* name = "fldScene2d";
    std::vector<gfx::Renderer::Entry>::iterator it = std::find_if(
        scenes.begin(), scenes.end(),
        [name](const gfx::Renderer::Entry& s) { return strcmp(s.m_Name, name) == 0; });
    if (it != scenes.end() && it->m_Obj != nullptr) {
        return dynamic_cast<gfx::SceneObj*>(it->m_Obj.get());
    }
    return nullptr;
}

namespace {

// The part of the Mario menu's button at cursor place `cursor`: the special moves' button, or a
// special move's ("Lct_Sp_Skill1" to 8); "" for the other places.
inline std::string MarioCursorPart(s32 cursor) {
    if (cursor == WIN_MARIO_CURSOR_SKILLS) {
        return "Lct_Btn";
    }
    return "Lct_Sp_Skill" + std::to_string(cursor - WIN_MARIO_CURSOR_SKILLS);
}

}  // namespace

// 0x71004ac520
void winMarioCursorMove(WinWork* wp, s32 from, s32 to) {
    if (from != to) {
        Layer& menu = g_WinModel.m_Menus[WIN_MENU_MARIO];
        if (from == WIN_MARIO_CURSOR_SKILLS) {
            menu.playPartAnim("Lct_Btn", "Btn_Common_MAR_Default", 0, false, false, false);
        } else if (static_cast<u32>(from - WIN_MARIO_CURSOR_SKILL) < WIN_MARIO_SKILL_COUNT) {
            std::string part = MarioCursorPart(from);
            menu.playPartAnim(part.c_str(), "Btn_Select_Skill_Default", 0, false, false, false);
        }
        if (to == WIN_MARIO_CURSOR_SKILLS) {
            menu.playPartAnim("Lct_Btn", "Btn_Common_MAR_Select", 0, false, false, false);
        } else if (static_cast<u32>(to - WIN_MARIO_CURSOR_SKILL) < WIN_MARIO_SKILL_COUNT) {
            std::string part = MarioCursorPart(to);
            menu.playPartAnim(part.c_str(), "Btn_Select_Skill_Select", 0, false, false, false);
            PlayMenuSe("SE_SYS_Menu_Cursor_S");
        }
        if (from >= 0) {
            PlayMenuSe("SE_SYS_Menu_Cursor");
        }
    }
    wp->marioCursor = to;
}

namespace {

// Gives back a resource the Mario menu holds, once.
inline void ReleaseWinRes(wld::res::ResHandle& handle) {
    if (handle.isValid()) {
        wld::res::g_ResManager->release(wld::res::ResHandle(handle.get()));
        handle = wld::res::ResHandle();
    }
}

}  // namespace

// 0x71004acb10
void winMarioExit() {
    WinModel& model = g_WinModel;
    Layer& chr = model.m_MarioChr;
    chr.hide();
    gfx::models::DefaultObj* obj = chr.m_Model->m_Obj;
    obj->setTextureFile(0, nullptr);
    // TODO: then puts back each material's textures from its resource (the loop over the
    // model's materials, DefaultObj + 0x632 and + 0x648, calling each one's texture callback
    // when a texture changes); the inline helper is not mapped yet.
    if (!chr.m_Parts.empty()) {
        if (chr.m_Model->m_SoundSignal.GetPtr() != nullptr) {
            snd::SoundSignal::StartAnime(chr.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                                         chr.m_Model->m_SignalTarget, "N_WaitA1", 0);
        }
        chr.m_Model->m_Obj->m_AnimSet->play("N_WaitA1", 0, 0);
    }
    ReleaseWinRes(model.m_Res0);
    ReleaseWinRes(model.m_Res1);
    g_Manager->removeBind("MainMenu_MAR_Controller");
    g_Manager->removeBind("MainMenu_MAR_Controller_Parent");
    g_Manager->removeBind("Wdw_AcImg");
}

// A rank of Mario's: from level `level` on, its title (0x7100edcb70, ends with a negative level).
struct WinMarioRank {
    s32 level;
    const char* msg;  // 0x8
    u8 pad_10[0x18 - 0x10];
};
extern const WinMarioRank g_WinMarioRanks[];

// 0x71004af310
void winMarioDisp(s32 camera, WinWork* wp, s32 sheet) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_MARIO];
    SetMenuPos(WIN_MENU_MARIO, wp->sheets[sheet], sheet != 0 ? -50.0f : 0.0f);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_Lv", "MainMenuMario_Status_00", pouch->level, 0);
    // The title of the highest rank reached.
    const WinMarioRank* rank = nullptr;
    for (const WinMarioRank* r = g_WinMarioRanks; r->level >= 0 && pouch->level >= r->level; r++) {
        rank = r;
    }
    const char* title = rank != nullptr ? rank->msg : nullptr;
    if (!menu.m_Parts.empty()) {
        s32 width = winCalcTextWidth(wp, &menu, nullptr, "Txt_Rank", "MainMenuMario_Status_06", title);
        gfx::lct::Locator* lct = menu.m_Parts.empty() ? nullptr : menu.findLocator("Lct_Rank");
        if (lct != nullptr) {
            // The title is centred on the locator: it moves left by half its width.
            lct->m_IsEnabled = true;
            lct->m_Translate->set(math::Vec3(static_cast<f32>(-30 - width / 2), 0.0f, 0.0f));
        }
    }
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_HpNum1", "MainMenuMario_Status_04", pouch->hp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_HpNum1_Sdw", "MainMenuMario_Status_04", pouch->hp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_HpNum2", "MainMenuMario_Status_04", pouch->maxHp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_HpNum2_Sdw", "MainMenuMario_Status_04", pouch->maxHp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_FpNum1", "MainMenuMario_Status_04", pouch->fp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_FpNum1_Sdw", "MainMenuMario_Status_04", pouch->fp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_FpNum2", "MainMenuMario_Status_04", pouch->maxFp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_FpNum2_Sdw", "MainMenuMario_Status_04", pouch->maxFp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_BpNum", "MainMenuMario_Status_04", pouch->maxBp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_BpNum_Sdw", "MainMenuMario_Status_04", pouch->maxBp, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_CoinNum", "MainMenuMario_Info3_07", pouch->coin, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_StarPieceNum", "MainMenuMario_Info3_07", pouch->starPiece, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_StarPointNum", "MainMenuMario_Info3_07", pouch->starPoint, 0);
    winMenuSetText(wp, WIN_MENU_MARIO, "Txt_ShineNum", "MainMenuMario_Info3_07", pouch->superCoin, 0);
    winMarioSpAnim(wp, pouch->ap, pouch->maxAp);
    // The selection frame follows the cursor: channel 2's animation is held at the cursor
    // place's frame (g_WinMarioCursors).
    menu.playAnim("MainMenu_MAR_Select", 2, false, false, false);
    menu.setAnimFrame(2, static_cast<f32>(g_WinMarioCursors[wp->marioCursor].selectFrame));
    // TODO: the rest (0x71004af5f0 on): the special moves' buttons ("Lct_Sp_Skill" + n, their
    // "Txt_" names and costs "MainMenuMario_SpSkill_01"/"_02" by the crystal stars held) and the
    // key assignment parts ("MainMenu_MAR_KeyAssign_Enable"/"_Disable").
}

namespace {

// Sets layout `layer` up to load `name` under the HUD's root in its 2D scene (as Layer::setup,
// inlined here with the scene of FindScene2d).
inline void SetupWinLayer(Layer* layer, const char* name, bool visible) {
    SceneNode* root = g_SceneNodes->findRoot();
    gfx::SceneObj* scene = FindScene2d(gfx::g_Manager->m_Renderer);
    layer->finalize();
    layer->m_Visible = visible;
    layer->m_Root = root;
    layer->m_Scene = scene;
    layer->m_Name = name;
    layer->m_Model = nullptr;
    layer->m_State = 0;
    layer->load();
}

// Shows the thin black fade just behind a window at depth `z` and fades it in.
inline void FadeInBehind(f32 z) {
    Layer& fade = g_WinModel.m_Fade;
    if (fade.m_Parts.empty()) {
        return;
    }
    if (!fade.isShown()) {
        fade.show();
    }
    if (fade.m_Model != nullptr) {
        fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, z - 1.0f, 0.0f};
    }
    fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
}

// Holds the animation on channel 1 of `layer` at `frame`.
inline void HoldAnimFrame(Layer* layer, f32 frame) {
    if (!layer->m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[1]) {
            anim->m_Speed = 0.0f;
        }
        layer->setAnimFrame(1, frame);
    }
}

// Shows the part on locator `name` of `layer` and hides its locator node.
inline void EnableLocator(Layer* layer, const char* name) {
    gfx::lct::Locator* locator = layer->findLocator(name);
    if (!locator->m_IsEnabled) {
        locator->m_IsEnabled = true;
    }
    locator->m_IsVisible = false;
}

// Prints `length` units of `text` from the writer's origin in the style of `style`.
inline void PrintStyled(msg::TextWriter* writer, const char16_t* text, s32 length, const char* style) {
    writer->StartPrint();
    writer->resetCursor();
    msg::SetTextStyle(writer, style);
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    writer->EndPrint();
}

// The text writer of node `node` of the layer's own model; the node must exist.
inline msg::TextWriter* NodeWriter(Layer* layer, const char* node) {
    return layer->findUI(layer->m_Model, node)->m_TextPane.get()->m_Writer;
}

// The partners that have joined and are not away.
inline s32 CountPresentPartners() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
        if (pouch->party[i].joined) {
            count += !pouch->party[i].away;
        }
    }
    return count;
}

}  // namespace

// The weapons of Mario's special moves, by WIN_MARIO_CURSOR_SKILL order (0x7100ecc288).
const char* const g_MarioSkillWeapons[WIN_MARIO_SKILL_COUNT] = {
    "MARIO_WEAPON_GENKI0", "MARIO_WEAPON_DEKA",    "MARIO_WEAPON_BAKUGAME", "MARIO_WEAPON_MUKI",
    "MARIO_WEAPON_SCISSOR", "MARIO_WEAPON_GENKI1", "MARIO_WEAPON_SUKI",     "MARIO_WEAPON_ZUBASTAR",
};

// 0x71004abb80
void winMarioInit(WinWork* wp) {
    // The cursor finger points at the part of the cursor's place.
    math::Vec3 pos = winGetLocatorPos(wp, WIN_MENU_MARIO, g_WinMarioCursors[wp->marioCursor].part, nullptr);
    f32 x = pos.get_x();
    f32 y = pos.get_y();
    if (__builtin_isnan(x) || __builtin_isnan(y) || __builtin_isnan(pos.get_z())) {
        if (wp->cursorX != -960.0f || wp->cursorY != -1080.0f) {
            wp->cursorX = -960.0f;
            wp->cursorY = -1080.0f;
        }
    } else if (wp->cursorX != x || wp->cursorY != y) {
        if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
            if (x > 1920.0f) {
                x = 1920.0f;
            }
            if (x <= -1920.0f) {
                x = -1920.0f;
            }
            if (y <= -1080.0f) {
                y = -1080.0f;
            }
        }
        wp->cursorX = x;
        wp->cursorY = y;
    }

    Explain* explain = g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_Ending = true;
    explain->m_Shown = true;

    const char* explainLabel = g_WinMarioCursors[wp->marioCursor].explain;
    if (wp->marioCursor == 3) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        u32 lv = 0;
        if (pouch->checkItem("ITEM_KEY_BELLOWS") != 0) {
            lv = 3;
        } else if (pouch->checkItem("ITEM_KEY_BOOTS_LV2") != 0) {
            lv = 2;
        } else if (pouch->checkItem("ITEM_KEY_BOOTS_LV1") != 0) {
            lv = 1;
        }
        pouch->bootsLv = static_cast<char>(lv);
        static const char* const s_BootsExplain[] = {"", "msg_boots_1", "msg_boots_2", "msg_boots_3"};
        explainLabel = s_BootsExplain[lv];
    } else if (wp->marioCursor == 2) {
        pouch::PouchData* pouch = pouch::g_PouchData;
        u32 lv = 0;
        if (pouch->checkItem("ITEM_KEY_HAMMER_LV3") != 0) {
            lv = 3;
        } else if (pouch->checkItem("ITEM_KEY_KAITEN_HAMMER") != 0) {
            lv = 2;
        } else if (pouch->checkItem("ITEM_KEY_HAMMER_LV1") != 0) {
            lv = 1;
        }
        pouch->hammerLv = static_cast<char>(lv);
        static const char* const s_HammerExplain[] = {"", "msg_hammer_1", "msg_hammer_2", "msg_hammer_3"};
        explainLabel = s_HammerExplain[lv];
    }
    winExplainSet(wp, WIN_MENU_MARIO, explainLabel, "", "", -1);
    memset(&wp->pad_22c[4], 0, 12);

    for (s32 i = 0; i < WIN_MARIO_SKILL_COUNT; i++) {
        std::string part = MarioCursorPart(WIN_MARIO_CURSOR_SKILL + i);
        g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Default", 0, false, false,
                                                         false);
    }
    winMarioCursorMove(wp, -1, wp->marioCursor);

    // Mario's picture wears the texture of the emblem badges he has on.
    Layer& chr = g_WinModel.m_MarioChr;
    chr.show();
    gfx::models::DefaultObj* obj = chr.m_Model->m_Obj;
    obj->setTextureFile(0, nullptr);

    const char* texPath = nullptr;
    bool hasTexture = true;
    bool needLoad = false;
    if (pouch::g_PouchData->isLWEmblemEquipped()) {
        texPath = "contents:/character/pera/MAR.WL.bntx";
    } else {
        s32 lCount = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (pouch::g_PouchData->equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_L") {
                lCount++;
            }
        }
        if (lCount > 0) {
            texPath = "contents:/character/pera/MAR.L.bntx";
        } else {
            s32 wCount = 0;
            for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                if (pouch::g_PouchData->equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_W") {
                    wCount++;
                }
            }
            if (wCount > 0) {
                texPath = "contents:/character/pera/MAR.W.bntx";
            } else {
                hasTexture = false;
                needLoad = true;
            }
        }
    }

    if (wld::res::ResTexture* curTex = g_WinModel.m_Res0.getAs<wld::res::ResTexture>()) {
        if (needLoad || strcmp(curTex->m_Name, texPath) != 0) {
            if (g_WinModel.m_Res1.isValid()) {
                wld::res::g_Manager->release(g_WinModel.m_Res1);
            }
            g_WinModel.m_Res1 = g_WinModel.m_Res0;
            g_WinModel.m_Res0 = wld::res::ResHandle();
            needLoad = true;
        }
    } else {
        needLoad = true;
    }

    if (hasTexture && needLoad) {
        g_WinModel.m_Res0 = wld::res::g_Manager->loadNow<wld::res::ResTexture>(texPath);
    }

    if (wld::res::ResTexture* tex = g_WinModel.m_Res0.getAs<wld::res::ResTexture>()) {
        obj->setTextureFile(0, nn::gfx::ResTextureFile::ResCast(tex->m_File->getData()));
    }

    s32 goldCount = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch::g_PouchData->equipBadges[i] == "ITEM_BADGE_SUPER_EMBLEM_GOLD") {
            goldCount++;
        }
    }
    gfx::models::PeraChara* pera = static_cast<gfx::models::PeraChara*>(obj);
    if (!pera->m_KeepsYFlipBits) {
        pera->m_YFlipBits[6] = goldCount > 0;
    }

    if (!chr.m_Parts.empty()) {
        if (chr.m_Model->m_SoundSignal.GetPtr() != nullptr) {
            snd::SoundSignal::StartAnime(chr.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                                         chr.m_Model->m_SignalTarget, "N_WaitA1", 0);
        }
        chr.m_Model->m_Obj->m_AnimSet->play("N_WaitA1", 0, 0);
    }
}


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

s32 winCompKindItem(const void* a, const void* b) {
    return CompareKind(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompKindItem2(const void* a, const void* b) {
    return CompareKind(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompKindBadge(const void* a, const void* b) {
    return CompareKind(static_cast<const WinBadgeEntry*>(a)->id, static_cast<const WinBadgeEntry*>(b)->id);
}

s32 winCompKindBadgeReverse(const void* a, const void* b) {
    return CompareKindReverse(static_cast<const WinBadgeEntry*>(a)->id,
                              static_cast<const WinBadgeEntry*>(b)->id);
}

s32 winCompKindItemReverse(const void* a, const void* b) {
    return CompareKindReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompKindItemReverse2(const void* a, const void* b) {
    return CompareKindReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

namespace {

// Writes the name of item `id` in UTF-8, or nothing when the item has no name.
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

// Orders two items by their names.
inline s32 CompareName(s32 a, s32 b) {
    char nameA[0x80];
    char nameB[0x80];
    GetItemName(nameA, sizeof(nameA), a);
    GetItemName(nameB, sizeof(nameB), b);
    return std::strcmp(nameA, nameB);
}

// Orders two items by their names, last to first.
inline s32 CompareNameReverse(s32 a, s32 b) {
    char nameA[0x80];
    char nameB[0x80];
    GetItemName(nameA, sizeof(nameA), a);
    GetItemName(nameB, sizeof(nameB), b);
    return std::strcmp(nameB, nameA);
}

}  // namespace

s32 winCompNameBadge(const void* a, const void* b) {
    return CompareName(static_cast<const WinBadgeEntry*>(a)->id, static_cast<const WinBadgeEntry*>(b)->id);
}

s32 winCompNameBadgeReverse(const void* a, const void* b) {
    return CompareNameReverse(static_cast<const WinBadgeEntry*>(a)->id,
                              static_cast<const WinBadgeEntry*>(b)->id);
}

void winSortBadgeListAiueo(WinWork* wp) {
    QQSortCompare compare = winCompNameBadge;
    if (wp->sortDescending != 0) {
        compare = winCompNameBadgeReverse;
    }
    qqsort(wp->badgeEntries, wp->badgeEntryCount, sizeof(wp->badgeEntries[0]), compare);
    wp->badgeCursor[1] = 0;
    wp->badgeTop[1] = 0;
}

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

// Sorts a list of items and puts its cursor back at the top.
inline void SortItemList(WinItemList& list, QQSortCompare compare) {
    qqsort(list.ids, list.count, sizeof(list.ids[0]), compare);
    list.cursor = 0;
    list.scroll = 0.0f;
    list.top = 0;
    list.topPrev = 0;
}

}  // namespace

namespace {

// Whether the game's language sorts names by their places in the message sort table instead of
// by their text: Chinese and Korean.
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

// The data of the letter called `name`, or null.
inline const wld::fld::data::UIMailData* FindMailData(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    fs::ElfFile* file = g_Wld->m_UiData.getAs<wld::res::ResElf>()->m_File;
    if (file == nullptr) {
        return nullptr;
    }
    const wld::fld::data::UIMailData* data =
        static_cast<const wld::fld::data::UIMailData*>(file->getSymbol("wld::fld::data::s_UIMailData"));
    if (data == nullptr) {
        return nullptr;
    }
    for (; data->name != nullptr; data++) {
        if (std::strcmp(data->name, name) == 0) {
            return data;
        }
    }
    return nullptr;
}

// Where a letter's kind puts it in the mail list.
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

// Writes a letter's title in UTF-8, or nothing when it has none.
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

// Writes the text with this label in UTF-8, or nothing when there is no label.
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

// The place of a letter's title in the message sort table.
inline u32 MailSortIndex(const wld::fld::data::UIMailData* data) {
    return data->title != nullptr ? msg::g_Manager->getSortIndex(data->title) : 0;
}

}  // namespace

// 0x71004a5860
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

// 0x71004a5b10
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

s32 winCompMailOrder(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    if (mailA->order > mailB->order) {
        return 1;
    }
    return -(mailA->order < mailB->order);
}

s32 winCompMailOrderReverse(const void* a, const void* b) {
    const WinMailEntry* mailA = static_cast<const WinMailEntry*>(a);
    const WinMailEntry* mailB = static_cast<const WinMailEntry*>(b);
    if (mailA->order < mailB->order) {
        return 1;
    }
    return -(mailA->order > mailB->order);
}

void winSortMailAiueo(WinWork* wp) {
    QQSortCompare compare = winCompMailName;
    if (wp->sortDescending != 0) {
        compare = winCompMailNameReverse;
    }
    qqsort(wp->mails, wp->mailCount, sizeof(wp->mails[0]), compare);
    wp->mailSelect = 0;
    wp->mailScroll = 0;
    wp->mailCursor = 0;
    wp->mailTop = 0;
}

void winSortMailOrder(WinWork* wp) {
    QQSortCompare compare = winCompMailOrder;
    if (wp->sortDescending != 0) {
        compare = winCompMailOrderReverse;
    }
    qqsort(wp->mails, wp->mailCount, sizeof(wp->mails[0]), compare);
    wp->mailSelect = 0;
    wp->mailScroll = 0;
    wp->mailCursor = 0;
    wp->mailTop = 0;
}

namespace {

// Whether badge `a` comes after badge `b` by BP, first to last: more BP, or as much and a later
// kind.
inline bool IsBpAfter(s16 a, s16 b) {
    if (GetItemData(a)->needBp > GetItemData(b)->needBp) {
        return true;
    }
    return GetItemData(a)->needBp == GetItemData(b)->needBp &&
           GetItemData(a)->kindOrder > GetItemData(b)->kindOrder;
}

// Whether badge `a` comes after badge `b` by BP, last to first.
inline bool IsBpAfterReverse(s16 a, s16 b) {
    if (GetItemData(a)->needBp < GetItemData(b)->needBp) {
        return true;
    }
    return GetItemData(a)->needBp == GetItemData(b)->needBp &&
           GetItemData(a)->kindOrder < GetItemData(b)->kindOrder;
}

}  // namespace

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

void winSortLogBadgeBp(WinWork* wp) {
    WinItemList& list = wp->logBadgeList;
    if (wp->sortDescending == 0) {
        for (s32 i = 0; i < list.count - 1; i++) {
            for (s32 j = i + 1; j < list.count; j++) {
                if (IsBpAfter(list.ids[i], list.ids[j])) {
                    std::swap(list.ids[i], list.ids[j]);
                }
            }
        }
    } else {
        for (s32 i = 0; i < list.count - 1; i++) {
            for (s32 j = i + 1; j < list.count; j++) {
                if (IsBpAfterReverse(list.ids[i], list.ids[j])) {
                    std::swap(list.ids[i], list.ids[j]);
                }
            }
        }
    }
    list.cursor = 0;
    list.scroll = 0.0f;
    list.top = 0;
    list.topPrev = 0;
}

s32 winCompNameItem(const void* a, const void* b) {
    return CompareName(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompNameItemReverse(const void* a, const void* b) {
    return CompareNameReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompNameItem2(const void* a, const void* b) {
    return CompareName(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

s32 winCompNameItemReverse2(const void* a, const void* b) {
    return CompareNameReverse(*static_cast<const s16*>(a), *static_cast<const s16*>(b));
}

// 0x71004a3800
void winSortLogBadgeAiueo(WinWork* wp) {
    bool byTable = IsSortTableLanguage();
    QQSortCompare compare = byTable ? msg::CompareItemSortIndex : winCompNameItem;
    QQSortCompare reverse = byTable ? msg::CompareItemSortIndexReverse : winCompNameItemReverse;
    SortItemList(wp->logBadgeList, wp->sortDescending == 0 ? compare : reverse);
}

// 0x71004a42e0
void winSortLogFoodAiueo(WinWork* wp) {
    bool byTable = IsSortTableLanguage();
    QQSortCompare compare = byTable ? msg::CompareItemSortIndex : winCompNameItem2;
    QQSortCompare reverse = byTable ? msg::CompareItemSortIndexReverse : winCompNameItemReverse2;
    SortItemList(wp->logFoodList, wp->sortDescending == 0 ? compare : reverse);
}

void winSortLogBadgeKind(WinWork* wp) {
    SortItemList(wp->logBadgeList, wp->sortDescending == 0 ? winCompKindItem : winCompKindItemReverse);
}

void winSortLogFoodKind(WinWork* wp) {
    SortItemList(wp->logFoodList, wp->sortDescending == 0 ? winCompKindItem2 : winCompKindItemReverse2);
}

namespace {

// The pouch's sort type `type`, last to first when the sort window says so.
inline s32 PouchSortType(const WinWork* wp, s32 type) {
    return wp->sortDescending == 0 ? type : type + pouch::POUCH_SORT_REVERSE;
}

// Sorts the pouch's items or important things and rebuilds list `list` of the item menu.
inline void SortItems(WinWork* wp, s32 type, s32 list) {
    pouch::g_PouchData->sortItems(PouchSortType(wp, type));
    winItemListRefresh(wp);
    wp->itemCursor[list] = 0;
    wp->itemTop[list] = 0;
}

// Sorts the pouch's badges and rebuilds the badge menu's list.
inline void SortBadges(WinWork* wp, s32 type) {
    pouch::g_PouchData->sortItems(PouchSortType(wp, type));
    winBadgeListRefresh(wp);
    wp->badgeCursor[0] = 0;
    wp->badgeTop[0] = 0;
}

}  // namespace

void winSortItemAiueo(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_ITEM_AIUEO, WIN_ITEM_LIST_ITEM);
}

void winSortItemKind(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_ITEM_KIND, WIN_ITEM_LIST_ITEM);
}

void winSortKeyAiueo(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_KEY_AIUEO, WIN_ITEM_LIST_KEY);
}

void winSortKeyKind(WinWork* wp) {
    SortItems(wp, pouch::POUCH_SORT_KEY_KIND, WIN_ITEM_LIST_KEY);
}

void winSortBadgeAiueo(WinWork* wp) {
    SortBadges(wp, pouch::POUCH_SORT_BADGE_AIUEO);
}

void winSortBadgeKind(WinWork* wp) {
    SortBadges(wp, pouch::POUCH_SORT_BADGE_KIND);
}

void winSortBadgeBp(WinWork* wp) {
    // The badges are sorted twice.
    pouch::g_PouchData->sortItems(PouchSortType(wp, pouch::POUCH_SORT_BADGE_BP));
    SortBadges(wp, pouch::POUCH_SORT_BADGE_BP);
}

void winSortLogEnemyNumber(WinWork* wp) {
    if (wp->sortDescending == 0) {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const WinMonosiriEntry* a, const WinMonosiriEntry* b) { return a->no < b->no; });
    } else {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const WinMonosiriEntry* a, const WinMonosiriEntry* b) { return a->no > b->no; });
    }
    wp->logEnemyCursor = 0;
    wp->logEnemyTop = 0;
}

namespace {

// The map codes of the tattle log's places, in the order the log sorts them.
const char* const s_MonosiriPlaceOrder[] = {
    "nara", "gor", "tik", "shiga", "hei", "nok", "stn", "gon", "win", "hou", "mri", "tou", "usu",
    "gra",  "jin", "muj", "dou",   "hom", "eki", "rsh", "pik", "sin", "bom1", "moo", "aji", "las",
};

// The message of the place the tattle log shows for the unit kind called `kind`: the one its
// data gives when that is fixed or is the unknown place, else the place it was met in.
inline const char* GetMonosiriPlaceLabel(const char* kind) {
    const MonosiriData* data = GetMonosiriData(kind);
    const char* place;
    if (data == nullptr || (place = data->place, !data->placeFixed && (place == nullptr ||
                                                 std::strcmp(place, "menu_monosiri_nara") != 0))) {
        s32 index = GetMonosiriPlaceIndex(kind);
        if (index == 0) {
            if (data == nullptr || (place = data->place) == nullptr) {
                place = "menu_monosiri_nara";
            }
        } else {
            place = g_MonosiriPlaces[index].label;
        }
    }
    return place;
}

// Where the place whose message is `label` comes in the tattle log's order; first when unknown.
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

// 0x71004a4a00
void winSortLogEnemyPlace(WinWork* wp) {
    std::unordered_map<std::string_view, s32> order;
    for (const WinMonosiriEntry* const& entry : wp->logEnemies) {
        std::string kind = "UNITKIND_ENEMY_" + std::string(entry->kind);
        const char* place = GetMonosiriPlaceLabel(kind.c_str());
        s32 placeOrder = GetMonosiriPlaceOrder(place);
        order.emplace(std::string_view(entry->kind), placeOrder);
    }
    if (wp->sortDescending == 0) {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [&order](const WinMonosiriEntry* a, const WinMonosiriEntry* b) {
                      s32 orderA = order[a->kind];
                      s32 orderB = order[b->kind];
                      if (orderA == orderB) {
                          if (a->sortLast == b->sortLast) {
                              return a->no < b->no;
                          }
                          return !a->sortLast && b->sortLast;
                      }
                      return orderA < orderB;
                  });
    } else {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [&order](const WinMonosiriEntry* a, const WinMonosiriEntry* b) {
                      s32 orderA = order[a->kind];
                      s32 orderB = order[b->kind];
                      if (orderA == orderB) {
                          if (a->sortLast == b->sortLast) {
                              return a->no > b->no;
                          }
                          return a->sortLast && !b->sortLast;
                      }
                      return orderA > orderB;
                  });
    }
    wp->logEnemyCursor = 0;
    wp->logEnemyTop = 0;
}

void winSortLogEnemyAiueo(WinWork* wp) {
    if (wp->sortDescending == 0) {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const WinMonosiriEntry* a, const WinMonosiriEntry* b) {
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
                          return a->no < b->no;
                      }
                      char textA[0x80];
                      char textB[0x80];
                      GetLabelText(textA, sizeof(textA), nameA);
                      GetLabelText(textB, sizeof(textB), nameB);
                      s32 order = std::strcmp(textA, textB);
                      if (order != 0) {
                          return order < 0;
                      }
                      return a->no < b->no;
                  });
    } else {
        std::sort(wp->logEnemies.begin(), wp->logEnemies.end(),
                  [](const WinMonosiriEntry* a, const WinMonosiriEntry* b) {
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
                          return a->no > b->no;
                      }
                      char textA[0x80];
                      char textB[0x80];
                      GetLabelText(textA, sizeof(textA), nameA);
                      GetLabelText(textB, sizeof(textB), nameB);
                      s32 order = std::strcmp(textA, textB);
                      if (order != 0) {
                          return order > 0;
                      }
                      return a->no > b->no;
                  });
    }
    wp->logEnemyCursor = 0;
    wp->logEnemyTop = 0;
}

namespace {

// The animation on channel `channel` of `model`.
inline gfx::ModelAnim* GetAnim(BindModel* model, s32 channel) {
    return model->m_Obj->m_AnimSet->m_Anims[channel];
}

// Stops the animation on channel `channel` of `model` at `frame`.
inline void StopAnimAt(BindModel* model, s32 channel, f32 frame) {
    if (GetAnim(model, channel) != nullptr && GetAnim(model, channel)->m_FrameCtrl != nullptr) {
        GetAnim(model, channel)->setFrame(frame);
    }
    if (GetAnim(model, channel) != nullptr) {
        GetAnim(model, channel)->m_Speed = 0.0f;
    }
}

}  // namespace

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

void winPlayTypeAnim(BindModel* model, const std::string& name, const std::string& type) {
    model->m_Obj->m_AnimSet->play((name + "_Type_" + type).c_str(), 0, 0);
}

namespace {

// The model of menu `menu`'s part on locator `part` (its own model when null), or null.
inline BindModel* FindMenuModel(s32 menu, const char* part) {
    Layer& layer = g_WinModel.m_Menus[menu];
    if (!layer.m_Parts.empty()) {
        if (part == nullptr) {
            return layer.m_Model;
        }
        for (const std::pair<gfx::lct::Locator* const, BindModel*>& entry : layer.m_PartModels) {
            if (std::strcmp(part, entry.first->m_Name) == 0) {
                return entry.second;
            }
        }
    }
    return nullptr;
}

}  // namespace

void winMenuScrollBar(WinWork* wp, s32 menu, const char* part, s32 top, s32 count, s32 visible,
                      std::string name) {
    winScrollBar(FindMenuModel(menu, part), top, count, visible, name);
}

// 0x71004a17e0
std::string winSortButtonName(s32 count, s32 index) {
    return std::string("Lct_Btn") + std::to_string(count) + "_" + std::to_string(index + 1);
}

void winSortClose() {
    Layer* sort = g_Manager->findBind("Wdw_Sort");
    if (sort != nullptr) {
        sort->playAnim("Wdw_Sort_Out", 1, false, false, false);
    }
    PlayMenuSe("SE_SYS_Menu_Sort_Out");
}

bool winSortCheck(WinWork* wp) {
    s32 busy = wp->sortBusy;
    if (busy == 0) {
        winSortClose();
    }
    return busy != 0;
}

namespace {

// The check mark of sort button `index`: on, the way the list is sorted, for the button of the
// last sort.
inline const char* SortCheckAnim(const WinWork* wp, s32 index) {
    if (index != wp->sortCursor) {
        return "Btn_Common_Sort_Check_Off";
    }
    return wp->sortDescending != 0 ? "Btn_Common_Sort_Check_On_Descending" : "Btn_Common_Sort_Check_On_Ascending";
}

}  // namespace

// 0x71004a1490
void winSortEntry(WinWork* wp, s32 kind, f32 x, f32 y) {
    s32 count = 0;
    for (const WinSortData* data = g_WinSortData[kind]; data->msg != nullptr; data++) {
        count++;
    }
    wp->sortKind = kind;
    wp->sortCount = count;
    wp->sortCursor = wp->sortTypes[kind] / 2;
    wp->sortToX = x;
    wp->sortY = y;
    wp->sortToY = y;
    g_WinWork.flags |= WIN_CLOSING;
    wp->sortX = -1000.0f;
    wp->sortBusy = 1;
    wp->sortDescending = wp->sortTypes[kind] & 1;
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
        sort->playPartAnim(button.c_str(), i == wp->sortCursor ? "Btn_Common_Sort_Select" : "Btn_Common_Sort_Default",
                           0, false, false, false);
        sort->playPartAnim(button.c_str(),
                           wp->sortUsed[wp->sortKind] ? SortCheckAnim(wp, i) : "Btn_Common_Sort_Check_Off", 1,
                           false, false, false);
    }
    PlayMenuSe("SE_SYS_Menu_Sort_In");
}

// 0x71004a21f0
void winSortMain(WinWork* wp, u32 trigger, u32 repeat) {
    s32 cursor = wp->sortCursor;
    bool sorted = false;
    if (trigger & (WIN_KEY_B | WIN_KEY_X)) {
        if (wp->sheets[0].menu == WIN_MENU_BADGE) {
            s32 badges = 0;
            for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                if (pouch::g_PouchData->haveBadges[i] != "ITEM_NULL") {
                    badges++;
                }
            }
            if (badges == 0) {
                g_WinWork.flags |= WIN_CLOSING;
            }
        }
        wp->sortBusy = 0;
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
        wp->sortTypes[wp->sortKind] = wp->sortDescending + wp->sortCursor * 2;
        switch (wp->sheets[0].menu) {
        case WIN_MENU_LOG:
            winLogSortSe(wp);
            winLogListUpdate(wp);
            break;
        case WIN_MENU_BADGE:
            PlayMenuSe("SE_SYS_Menu_Badge_Sort");
            winBadgeButtonsUpdate(wp);
            break;
        case WIN_MENU_ITEM:
            if (wp->itemList == WIN_ITEM_LIST_ITEM) {
                PlayMenuSe("SE_SYS_Menu_Item_Sort");
            }
            if (wp->itemList == WIN_ITEM_LIST_KEY) {
                PlayMenuSe("SE_SYS_Menu_Item_Sort_KeyItem");
            }
            if (wp->itemList == WIN_ITEM_LIST_MAIL) {
                PlayMenuSe("SE_SYS_Menu_Item_Sort_Mail");
            }
            winSortItemsDone(wp);
            break;
        }
        sorted = true;
    } else if (trigger & WIN_KEY_PAD_LEFT) {
        wp->sortBusy = 0;
        wp->sortToX = -600.0f;
    }
    if (wp->sortBusy == 0) {
        // TODO: the slide of the window (sortX/sortY easing to sortToX/sortToY) after
        // 0x71004a26cc.
        return;
    }
    std::string chosen = winSortButtonName(wp->sortCount, wp->sortCursor);
    Layer* sort = g_Manager->findBind("Wdw_Sort");
    if (sort != nullptr) {
        if (sorted) {
            for (s32 i = 0; i < wp->sortCount; i++) {
                std::string button = winSortButtonName(wp->sortCount, i);
                sort->playPartAnim(button.c_str(), i == wp->sortCursor ? "Btn_Common_Sort_Push" : "Btn_Common_Sort_Default",
                                   0, true, false, false);
                sort->playPartAnim(button.c_str(), SortCheckAnim(wp, i), 1, false, false, false);
                sort->playAnim(wp->sortDescending != 0 ? "Wdw_Sort_On_Descending" : "Wdw_Sort_On_Ascending", 2, false,
                               false, false);
            }
        } else if (cursor != wp->sortCursor) {
            PlayMenuSe("SE_SYS_Menu_Cursor");
            for (s32 i = 0; i < wp->sortCount; i++) {
                std::string button = winSortButtonName(wp->sortCount, i);
                sort->playPartAnim(button.c_str(), i == wp->sortCursor ? "Btn_Common_Sort_Select" : "Btn_Common_Sort_Default",
                                   0, false, false, false);
            }
        }
        // TODO: once the window's animation has ended, points the cursor finger at the chosen
        // button's "Lct_C_" locator (cursorX, cursorY; NaN skipped, clamped to +-1920 as in
        // winLogStoneCenterSet).
    }
    // TODO: the window's slide (0x71004a26cc on).
}

void winItemCursorSe(s32 list) {
    PlayMenuSe(list == WIN_ITEM_LIST_KEY ? "SE_SYS_Menu_Item_Cursor_KeyItem"
               : list == WIN_ITEM_LIST_MAIL ? "SE_SYS_Menu_Item_Cursor_Mail"
                                             : "SE_SYS_Menu_Item_Cursor_Item");
}

void winItemCursorOutSe() {
    PlayMenuSe("SE_SYS_Menu_Item_Cursor_Out");
}

void winItemSlideSe(s32 to, s32 from, const char* se) {
    if (to != from) {
        PlayMenuSe(se);
    }
}

void winItemSlideStopSe(s32 to, s32 from, const char* se) {
    if (to != from) {
        PlayMenuSe(se);
    }
}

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

void winLogSortSe(WinWork* wp) {
    switch (wp->logMenu) {
    case WIN_LOG_BADGE:
        snd::se::Play("", "SE_SYS_Menu_BadgeList_Sort", snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case WIN_LOG_FOOD:
        snd::se::Play("", "SE_SYS_Menu_FoodList_Sort", snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    case WIN_LOG_ENEMY:
        snd::se::Play("", "SE_SYS_Menu_EnemyList_Sort", snd::Fade(0.0f), 0.0f, 1.0f);
        break;
    }
}

void winLogListUpdate(WinWork* wp) {
    switch (wp->logMenu) {
    case WIN_LOG_BADGE:
        winLogBadgeListUpdate(wp);
        break;
    case WIN_LOG_ENEMY:
        winLogEnemyListUpdate(wp);
        break;
    case WIN_LOG_FOOD:
        winLogFoodListUpdate(wp);
        break;
    }
}

namespace {

// Where the story stands against the event called `name` (as src/ui/hud.cpp's CompareEvent).
inline s32 CompareLogEvent(const char* name) {
    // FAKE: CompareNo works on the global pouch and never reads its object.
    const pouch::GswEvent* event;
    return event->CompareNo(as::string(name).c_str());
}

// Makes the log's button for page `page` (GC winLogAddMenu).
inline void AddLogText(WinWork* wp, s32 page, bool enabled) {
    WinLogText& text = wp->logTexts[page];
    text.page = page;
    text.text = std::string();
    text.enabled = enabled;
    wp->logTextCount++;
}

}  // namespace

// 0x71004b5d30
void winLogListMake(WinWork* wp) {
    wp->logState = 0;
    wp->logCursor = 0;
    wp->logTextCount = 0;
    bool food = winLogFoodEnabled(wp);
    AddLogText(wp, 0, true);
    // The pages open as the prologue's events pass.
    AddLogText(wp, WIN_LOG_PAGE_STONE, CompareLogEvent("STG0_16") < 2);
    AddLogText(wp, 1, CompareLogEvent("STG0_07") < 2);
    AddLogText(wp, WIN_LOG_PAGE_BADGE, CompareLogEvent("STG0_17") < 2);
    AddLogText(wp, WIN_LOG_PAGE_FOOD, food);
    AddLogText(wp, WIN_LOG_PAGE_MEMO,
               pouch::g_Switch->getGswf("GSWF_IRI_1ST") || pouch::g_Switch->getGswf("GSWF_EVT_URANAISI_FIRST"));
    AddLogText(wp, WIN_LOG_PAGE_ART, true);
    // TODO: the rest (0x71004b6070 on): the sound gallery's button, the pages' states (WinWork
    // 0xf70-0xf90), the enemy, badge and recipe lists (0x7100997d40, 0x710099bb20,
    // 0x7100aaafc0), and the clearing of the art and sound galleries' state (0x15a4-0x17c8, with
    // winArtViewExit).
}

// 0x71004b7060
void winLogExit(WinWork* wp) {
    WinModel& model = g_WinModel;
    for (s32 i = 0; i < WIN_LOG_BUTTON_COUNT; i++) {
        model.m_LogButtons[i].hide();
    }
    winLogMonosiriExit(wp);
    winArtViewExit();
    winLogPagesHide();
}

// 0x71004b64c0
void winLogInit(WinWork* wp) {
    WinModel& model = g_WinModel;
    // Each page's button: its title, and locked until the page opens.
    for (s32 i = 0; i < WIN_LOG_BUTTON_COUNT; i++) {
        Layer& button = model.m_LogButtons[i];
        const WinLogText& text = wp->logTexts[i];
        button.show();
        std::string anim = i == wp->logCursor ? "Btn_Common_Log_Select" : "Btn_Common_Log_Default";
        button.playAnim(anim.c_str(), 0, false, false, false);
        std::string lockAnim = text.enabled ? "Btn_Common_Log_Unlock" : "Btn_Common_Log_Lock";
        button.playAnim(lockAnim.c_str(), 1, false, false, false);
        std::string label = std::to_string(i + 1).insert(0, "MainMenuLog_Btn0");
        button.setText("Txt_Btn", label.c_str());
        button.setText("Txt_Btn_Sdw", label.c_str());
        const char* newAnim = "Info_New_Off";
        if (i == 6) {
            for (s32 ch = 0; ch < 10; ch++) {
                s32 chapter = winGetChapter();
                s32 galleryChapter = winGetGalleryChapter();
                if (galleryChapter > ch + 1 ||
                    (chapter == 10 && (ch > 8 || wld::fld::data::IsStarpieceAllGot(ch)))) {
                    s32 count = wld::fld::data::GetGalleryArtCount(ch);
                    const bool* open = &pouch::g_PouchData->galleryArtOpen[ch * pouch::GALLERY_GROUP_SIZE];
                    s32 j = 0;
                    for (; j < count; j++) {
                        if (!open[j]) {
                            break;
                        }
                    }
                    if (j < count) {
                        newAnim = "Info_New_On";
                        break;
                    }
                }
            }
        } else if (i == 7) {
            for (s32 ch = 0; ch < 10; ch++) {
                s32 chapter = winGetChapter();
                s32 galleryChapter = winGetGalleryChapter();
                if ((galleryChapter > ch + 1 ||
                     (chapter == 10 && (ch > 8 || wld::fld::data::IsShineAllGot(ch)))) &&
                    winSoundGalleryHasNew(wp, ch)) {
                    newAnim = "Info_New_On";
                    break;
                }
            }
        }
        button.playPartAnim("Lct_New", newAnim, 0, false, false, false);
    }
    Explain* explain = g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_Ending = true;
    explain->m_Shown = true;
    winExplainSet(wp, 0, wp->logTexts[wp->logCursor].text.c_str(), "", "", -1);
}

// 0x71004b7570
s32 winLogMain(WinWork* wp) {
    switch (wp->logState) {
    case 0: {
        // Choosing a page.
        s32 cursor = wp->logCursor;
        g_WinWork.flags &= 0x7fff;
        if (g_WinWork.sheets[0].timer == 100) {
            u32 trigger = wp->trigger;
            if ((trigger & 0x200) != 0) {
                return -2;
            }
            if ((trigger & 0x5000) != 0) {
                return -1;
            }
            if ((trigger & 0xa000) != 0) {
                return 1;
            }
            if ((trigger & 1) != 0) {
                return -2;
            }
            u32 stick = wp->stickRepeat;
            if ((stick & (1u << 19)) != 0) {
                winLogCursorMove(wp, 1, 0, (wp->repeat >> 19) & 1);
            } else if ((stick & (1u << 18)) != 0) {
                winLogCursorMove(wp, -1, 0, (wp->repeat >> 18) & 1);
            } else if ((stick & (1u << 17)) != 0) {
                winLogCursorMove(wp, 0, 1, (wp->repeat >> 17) & 1);
            } else if ((stick & (1u << 16)) != 0) {
                winLogCursorMove(wp, 0, -1, (wp->repeat >> 16) & 1);
            } else if ((trigger & 0x100) != 0) {
                snd::se::Play("", "SE_SYS_Menu_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                g_WinModel.m_LogButtons[wp->logCursor].playAnim("Btn_Common_Log_Push", 0, true, false, false);
                wp->logState = 11;
            }
        }
        gfx::lct::Locator* lct = g_WinModel.m_LogButtons[wp->logCursor].findLocator("Lct_C_");
        math::Vec3 pos = lct != nullptr ? math::Vec3(lct->m_WorldPos.x, lct->m_WorldPos.y, lct->m_WorldPos.z)
                                        : math::Vec3::Zero();
        if (wp->cursorX != pos.get_x() || wp->cursorY != pos.get_y()) {
            if (!std::isnan(pos.get_x()) && !std::isnan(pos.get_y())) {
                if (pos.get_x() > 3840.0f || pos.get_x() < -3840.0f ||
                    pos.get_y() > 2160.0f || pos.get_y() < -2160.0f) {
                    pos.set_x(std::clamp(pos.get_x(), -1920.0f, 1920.0f));
                    pos.set_y(std::clamp(pos.get_y(), -1080.0f, 1080.0f));
                }
                wp->cursorX = pos.get_x();
                wp->cursorY = pos.get_y();
            }
        }
        if (cursor != wp->logCursor) {
            g_WinModel.m_LogButtons[wp->logCursor].playAnim("Btn_Common_Log_Select", 0, false, false, false);
            g_WinModel.m_LogButtons[cursor].playAnim("Btn_Common_Log_Default", 0, false, false, false);
            winExplainSet(wp, WIN_MENU_LOG, wp->logTexts[wp->logCursor].text.c_str(), "", "", -1);
        }
        break;
    }
    case 1: {
        s32 mapState = reinterpret_cast<const s32*>(&wp->logSubState)[1];
        if (mapState == 1) {
            winLogMapZoomMain(wp);
        } else if (mapState == 0) {
            return winLogMapMain(wp);
        }
        break;
    }
    case 2:
        return winLogEnemyListMain(wp);
    case 3:
        return winLogStarStoneMain(wp);
    case 4:
        return winLogBadgeListMain(wp);
    case 5:
        if (wp->memoState == 2) {
            return winMemoDetailMain(wp);
        } else if (wp->memoState == 1) {
            return winMemoListMain(wp);
        } else if (wp->memoState == 0) {
            return winMemoMain(wp);
        }
        break;
    case 6:
        return winLogFoodListMain(wp);
    case 7:
        switch (wp->galleryState) {
        case 0:
            return winArtChapterMain(wp);
        case 1:
            winArtGalleryOpen(wp);
            break;
        case 2:
            return winArtListMain(wp);
        case 3:
            winArtViewMain(wp);
            break;
        case 4:
            winArtViewZoomMain(wp);
            break;
        }
        break;
    case 8:
        if (wp->galleryState == 1) {
            return winSoundListMain(wp);
        } else if (wp->galleryState == 0) {
            return winSoundChapterMain(wp);
        }
        break;
    case 9:
    case 10:
        if (!winSortCheck(wp)) {
            wp->logState = wp->logMenu;
            if (wp->logState == 2) {
                g_Manager->m_Explain->out(1);
                winLogEnemyInfoUpdate(wp);
                winLogEnemyCursorAnim(wp, -1, wp->logEnemyCursor % 16);
            } else if (wp->logState == 6) {
                WinItemList& list = wp->logFoodList;
                winLogListPreviewShow(wp, list.ids[list.cursor]);
                if (list.top == list.topPrev) {
                    winLogListCursorAnim(wp, 1, list.cursor - list.top * 7 + 7);
                }
            } else if (wp->logState == 4) {
                WinItemList& list = wp->logBadgeList;
                winLogListPreviewShow(wp, list.ids[list.cursor]);
                if (list.top == list.topPrev) {
                    winLogListCursorAnim(wp, 0, list.cursor - list.top * 7 + 7);
                }
            }
        }
        if ((wp->trigger & 1) != 0) {
            winSortClose();
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            snd::se::Play("", "SE_SYS_Menu_Record_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
            if (!g_WinModel.m_Fade.m_Parts.empty()) {
                g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
            }
            return -2;
        }
        break;
    case 11: {
        Layer& btn = g_WinModel.m_LogButtons[wp->logCursor];
        bool done = btn.m_Parts.empty();
        if (!done) {
            gfx::models::DefaultObj* obj = btn.m_Model->m_Obj;
            gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[0];
            done = anim == nullptr || anim->isEnd();
        }
        if (done) {
            FadeInBehind(121.0f);
            switch (wp->logCursor) {
            case 0:
                winLogMapOpen(wp);
                break;
            case 1:
                winLogEnemyPageStart(wp);
                break;
            case 2:
                winLogStarStoneStart(wp);
                break;
            case 3:
                winLogBadgeListOpen(wp);
                break;
            case 4:
                winMemoOpen(wp);
                break;
            case 5:
                winLogFoodListOpen(wp);
                break;
            case 6:
                winLogArtOpen(wp);
                break;
            case 7:
                winLogSoundOpen(wp);
                break;
            }
        }
        break;
    }
    case 12: {
        Layer& win = g_WinModel.m_LogWindow;
        if (!win.m_Parts.empty()) {
            gfx::ModelAnim* anim = win.m_Model->m_Obj->m_AnimSet->m_Anims[0];
            if (anim == nullptr || anim->isEnd()) {
                winExplainSet(wp, WIN_MENU_LOG, wp->logTexts[wp->logCursor].text.c_str(), "", "", -1);
                winLogPagesHide();
                wp->logState = 0;
                if (wp->logCursor == 0) {
                    winLogMapExit(wp);
                }
            }
        }
        break;
    }
    }
    return 0;
}

// 0x71004b7e70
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
        winLogStarStonePlace(angle);
        break;
    }
    case WIN_LOG_PAGE_BADGE: {
        WinItemList& list = wp->logBadgeList;
        winLogListScroll(wp, 0, &list.scroll, &list.top, list.topPrev, list.cursor, list.count, 7, 3);
        break;
    }
    case WIN_LOG_PAGE_MEMO:
        if (!wp->memoStarPieces.empty()) {
            winMemoStarPieceScroll(wp, &wp->memoStarPieceScroll, &wp->memoStarPieceTop, wp->memoStarPieceRow,
                                   wp->memoStarPieceIndex);
        }
        if (!wp->memoShines.empty()) {
            winMemoShineScroll(wp, &wp->memoShineScroll, &wp->memoShineTop, wp->memoShineRow, wp->memoShineIndex);
        }
        break;
    case WIN_LOG_PAGE_FOOD: {
        WinItemList& list = wp->logFoodList;
        winLogListScroll(wp, 1, &list.scroll, &list.top, list.topPrev, list.cursor, list.count, 7, 3);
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

// How many items the pouch holds.
inline s32 CountHaveItems() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::HAVE_ITEM_COUNT; i++) {
        if (pouch->haveItems[i] != pouch::ITEM_NULL) {
            count++;
        }
    }
    return count;
}

// The model of the item menu's part on locator `part`, or null before the menu is built.
inline BindModel* GetItemMenuPart(const char* part) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    return menu.m_Parts.empty() ? nullptr : menu.findPartModel(part);
}

}  // namespace

void winItemNumUpdate(WinWork* wp) {
    s32 items = CountHaveItems();
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 slots = pouch->checkItem("ITEM_KEY_POUCH") != 0 ? pouch::HAVE_ITEM_COUNT : pouch::HAVE_ITEM_COUNT_SMALL;
    s32 free = 0;
    for (s32 i = 0; i < slots; i++) {
        if (pouch->haveItems[i] == pouch::ITEM_NULL) {
            free++;
        }
    }
    s32 capacity = free + items;
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_00", "MainMenuItem_ItemNum01", items, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_00_Sdw", "MainMenuItem_ItemNum01", items, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_01", "MainMenuItem_ItemNum02", capacity, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_01_Sdw", "MainMenuItem_ItemNum02", capacity, 0);
}

// 0x71004b0f00
void winItemScrollUpdate(WinWork* wp, bool item, bool key, bool mail) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    menu.playAnim(item ? "MainMenu_Item_Sub_Item_In" : "MainMenu_Item_Sub_Item_Out", 6, false, false, false);
    menu.playAnim(key ? "MainMenu_Item_Sub_KeyItem_In" : "MainMenu_Item_Sub_KeyItem_Out", 7, false, false,
                  false);
    menu.playAnim(mail ? "MainMenu_Item_Sub_Mail_In" : "MainMenu_Item_Sub_Mail_Out", 8, false, false, false);
    s32 items = std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
    s32 mails = wp->mailCount;
    s16 keyRows = std::min<s16>(wp->keyCount, WIN_ITEM_UNIT_COUNT) + 1;
    {
        std::string name = "Scroll_L";
        winScrollBar(GetItemMenuPart("Lct_Scroll_Item"), wp->itemTop[WIN_ITEM_LIST_ITEM], (items + 1) / 2, 8,
                     name);
    }
    {
        std::string name = "Scroll_L";
        winScrollBar(GetItemMenuPart("Lct_Scroll_KeyItem"), wp->itemTop[WIN_ITEM_LIST_KEY], keyRows / 2, 8,
                     name);
    }
    {
        std::string name = "Scroll_L";
        winScrollBar(GetItemMenuPart("Lct_Scroll_Mail"), wp->mailTop, mails, 6, name);
    }
    menu.playAnim(item && items > 16 ? "MainMenu_Item_Scroll_Item_In" : "MainMenu_Item_Scroll_Item_Out", 9,
                  false, false, false);
    menu.playAnim(key && keyRows - 1 > 16 ? "MainMenu_Item_Scroll_KeyItem_In" : "MainMenu_Item_Scroll_KeyItem_Out",
                  10, false, false, false);
    menu.playAnim(mail && mails > 6 ? "MainMenu_Item_Scroll_Mail_In" : "MainMenu_Item_Scroll_Mail_Out", 11, false,
                  false, false);
}

void winSortItemsDone(WinWork* wp) {
    switch (wp->sortReturnState) {
    case WIN_ITEM_STATE_MAIL:
        winMailListUpdate(wp, wp->mailCursor);
        break;
    case WIN_ITEM_STATE_LIST:
        winItemButtonsUpdate(wp, wp->itemList);
        break;
    case WIN_ITEM_STATE_TABS:
        if (wp->itemList == WIN_ITEM_LIST_ITEM) {
            winItemButtonsUpdate(wp, WIN_ITEM_LIST_ITEM);
        } else if (wp->itemList == WIN_ITEM_LIST_MAIL) {
            winMailListUpdate(wp, wp->mailCursor);
        }
        break;
    }
}

s32 winItemListCount(WinWork* wp, s32 list) {
    switch (list) {
    case WIN_ITEM_LIST_ITEM:
        return std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
    case WIN_ITEM_LIST_MAIL:
        return wp->mailCount;
    case WIN_ITEM_LIST_KEY:
        return std::min<s32>(wp->keyCount, WIN_ITEM_UNIT_COUNT);
    default:
        return 0;
    }
}

namespace {

// What GetItemIndex returns for a name the item table does not have: -1 once it is an int.
const u32 ITEM_INDEX_NONE = 0xffffffff;

// The index of the item called `name` in the item table, or ITEM_INDEX_NONE.
inline size_t GetItemIndex(const char* name) {
    typedef snd::fnd::StringFind<wld::fld::data::ItemData> Table;
    const Table& table = wld::btl::data::g_ItemDataTable;
    if (table.m_Sorted == nullptr) {
        return ITEM_INDEX_NONE;
    }
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    Table::SearchData** found = Table::Search(table.m_Sorted, table.m_Count, hash, name, 0);
    if (found == nullptr) {
        return ITEM_INDEX_NONE;
    }
    // The distance in bytes is divided as an unsigned number.
    const u8* first = reinterpret_cast<const u8*>(table.m_SearchData);
    return static_cast<size_t>(reinterpret_cast<const u8*>(*found) - first) / sizeof(Table::SearchData);
}

// The important things the item menu does not list.
const char* const s_HiddenKeyItems[] = {
    "ITEM_KEY_HAMMER_LV1",   "ITEM_KEY_KAITEN_HAMMER", "ITEM_KEY_HAMMER_LV3",   "ITEM_KEY_BOOTS_LV1",
    "ITEM_KEY_BOOTS_LV2",    "ITEM_KEY_BELLOWS",       "ITEM_KEY_SHIP",         "ITEM_KEY_ROLL",
    "ITEM_KEY_SLIT",         "ITEM_KEY_PLANE",         "ITEM_KEY_TREASURE_MAP", "ITEM_KEY_DIAMOND_STAR",
    "ITEM_KEY_EMERALDSTAR",  "ITEM_KEY_GOLD_STAR",     "ITEM_KEY_RUBYSTAR",     "ITEM_KEY_SAPPHIRESTAR",
    "ITEM_KEY_GARNETSTAR",   "ITEM_KEY_CRYSTAL_STAR",  "ITEM_KEY_MAIL_RECIEVER",
};

// Whether the item menu leaves the important thing called `name` out.
inline bool IsHiddenKeyItem(const std::string& name) {
    for (const char* hidden : s_HiddenKeyItems) {
        if (name == hidden) {
            return true;
        }
    }
    return false;
}

}  // namespace

void winItemListRefresh(WinWork* wp) {
    wp->keyCount = 0;
    for (s32 i = 0; i < pouch::KEY_ITEM_COUNT; i++) {
        std::string name = pouch::g_PouchData->keyItems[i];
        if (name != "ITEM_NULL" && !IsHiddenKeyItem(name)) {
            wp->keyIds[wp->keyCount] = GetItemIndex(name.c_str());
            wp->keyCount++;
        }
    }
}

namespace {

// The index in the item table of the pouch's item in slot `slot`.
inline s32 GetHaveItemId(s32 slot) {
    std::string name = pouch::g_PouchData->haveItems[slot];
    return GetItemIndex(name.c_str());
}

}  // namespace

s32 winItemGetId(s32 slot) {
    return GetHaveItemId(slot);
}

// FAKE: `weak` keeps ThinLTO from inlining this into winItemInit and from dropping the unused `wp`,
// which main's callers still pass (`noinline` alone lets the argument go).
__attribute__((weak)) void winItemButtonsUpdate(WinWork* wp, s32 list) {
    if (list == WIN_ITEM_LIST_ITEM) {
        for (s32 i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
            g_WinModel.m_ItemUnits[WIN_ITEM_LIST_ITEM][i].playAnim(
                GetItemDataAt(GetHaveItemId(i))->statField ? "Btn_Select_Item_Default" : "Btn_Select_Item_Disable",
                0, false, false, false);
        }
    } else {
        Layer* unit = g_WinModel.m_ItemUnits[WIN_ITEM_LIST_KEY];
        for (size_t i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
            unit->playAnim("Btn_Select_Item_Default", 0, false, false, false);
            unit++;
        }
    }
}

void winItemInit(WinWork* wp) {
    Explain* explain = g_Manager->m_Explain;
    explain->m_InRequested = true;
    explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    explain->m_Ending = true;
    explain->m_Shown = true;
    Layer* unit = g_WinModel.m_ItemUnits[WIN_ITEM_LIST_KEY];
    size_t i = 0;
    do {
        unit->playAnim("Btn_Select_Item_Default", 0, false, false, false);
        unit++;
        i++;
    } while (i < WIN_ITEM_UNIT_COUNT);
    winItemButtonsUpdate(wp, WIN_ITEM_LIST_ITEM);
    std::string label = "";
    f32 scroll = wp->itemRowHeight * static_cast<f32>(wp->itemTop[WIN_ITEM_LIST_ITEM]);
    f32 keyScroll = wp->itemRowHeight * static_cast<f32>(wp->itemTop[WIN_ITEM_LIST_KEY]);
    wp->itemScroll[WIN_ITEM_LIST_ITEM] = wp->itemScrollTo[WIN_ITEM_LIST_ITEM] = scroll;
    wp->itemScroll[WIN_ITEM_LIST_KEY] = wp->itemScrollTo[WIN_ITEM_LIST_KEY] = keyScroll;
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    switch (wp->itemList) {
    case WIN_ITEM_LIST_ITEM:
        label = "msg_menu_mochi_item";
        menu.playAnim("MainMenu_Item_Select_Item", 1, false, false, false);
        menu.playAnim("MainMenu_Item_Bg_KeyItem_Hide", 2, false, false, false);
        menu.playAnim("MainMenu_Item_Bg_Mail_Hide", 3, false, false, false);
        if (wp->itemState == WIN_ITEM_STATE_LIST) {
            winItemCursorMove(wp, -1, wp->itemCursor[wp->itemList]);
        }
        break;
    case WIN_ITEM_LIST_KEY:
        label = "msg_menu_mochi_daiji";
        menu.playAnim("MainMenu_Item_Select_KeyItem", 1, false, false, false);
        menu.playAnim("MainMenu_Item_Bg_Mail_Hide", 3, false, false, false);
        if (wp->itemState == WIN_ITEM_STATE_LIST) {
            winItemCursorMove(wp, -1, wp->itemCursor[wp->itemList]);
        }
        break;
    case WIN_ITEM_LIST_MAIL:
        label = "msg_mail_receiver";
        menu.playAnim("MainMenu_Item_Select_Mail", 1, false, false, false);
        winMailUnitsUpdate(wp, wp->mailTop);
        break;
    }
    winItemScrollUpdate(wp, wp->itemList == WIN_ITEM_LIST_ITEM, wp->itemList == WIN_ITEM_LIST_KEY,
                        wp->itemList == WIN_ITEM_LIST_MAIL);
    menu.playAnim(wp->mailCount != 0 ? "MainMenu_Item_Mail_UnLock" : "MainMenu_Item_Mail_Lock", 4, false, false,
                  false);
    s32 unread = 0;
    for (s32 i = 0; i < wp->mailCount; i++) {
        if (pouch::g_PouchData->getMailState(wp->mails[i].name) == pouch::MAIL_RECEIVED) {
            unread++;
        }
    }
    menu.playAnim(unread != 0 ? "MainMenu_Item_Mail_New_On" : "MainMenu_Item_Mail_New_Off", 5, false, false,
                  false);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_Num_New", "MainMenuItem_Btn03_Unread", unread, 0);
    winExplainSet(wp, 0, label.c_str(), "", "", -1);
    wp->useItem = 0;
}

// 0x71004b2a60
void winItemCursorMove(WinWork* wp, s32 from, s32 to) {
    if (from == to) {
        return;
    }
    s32 list = wp->itemList;
    const char* chosen = "Btn_Select_Item_Select";
    const char* plain = "Btn_Select_Item_Default";
    if (list == WIN_ITEM_LIST_ITEM) {
        bool fromUsable = GetItemDataAt(GetHaveItemId(from))->statField;
        if (!GetItemDataAt(GetHaveItemId(to))->statField) {
            chosen = "Btn_Select_Item_DisableSelect";
        }
        if (!fromUsable) {
            plain = "Btn_Select_Item_Disable";
        }
    }
    if (from >= 0) {
        g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM][from].playAnim(plain, 0, false, false, false);
    }
    if (to >= 0) {
        g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM][to].playAnim(chosen, 0, false, false, false);
    }
}

void winItemPush(WinWork* wp, s32 index, bool usable) {
    s32 list = wp->itemList;
    std::string anim = "Btn_Select_Item_Push";
    if (!usable) {
        anim = "Btn_Select_Item_DisablePush";
    }
    const char* name = anim.c_str();
    // The important things' buttons follow the items' in the layouts.
    Layer* units = g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM];
    units[index].playAnim(name, 0, true, false, false);
}

// ---- The item-use windows (GC win_item.c window_desc, itemUseDisp) ----

struct WinMgrEntry;

namespace {

// Opens or closes one of the HUD's counter windows, if it is in use.
inline void OpenCounterEntry(s32 index) {
    CounterEntry& entry = g_CounterEntries[index];
    if (entry.flags & COUNTER_ENTRY_ACTIVE) {
        entry.state = COUNTER_STATE_OPEN;
        entry.timer = 0;
        entry.param = 0;
        entry.text.clear();
    }
}

inline void CloseCounterEntry(s32 index) {
    CounterEntry& entry = g_CounterEntries[index];
    if (entry.flags & COUNTER_ENTRY_ACTIVE) {
        entry.state = COUNTER_STATE_CLOSE;
        entry.timer = 0;
    }
}

}  // namespace

// 0x71004b2da0
void winItemUseOpen(WinWork* wp) {
    OpenCounterEntry(wp->useWindows[0]);
    OpenCounterEntry(wp->useWindows[1]);
    UseItem* use = g_Manager->m_UseItem;
    use->m_Item = wp->useItem;
    use->m_WindowOffset = math::Vec3Static::Zero();
    if (use->m_Window.m_Model != nullptr) {
        use->m_Window.m_Model->m_Translate = vaddq_f32(use->m_Pos, use->m_WindowOffset._v);
    }
    use->open(true);
}

// 0x71004b2f10
void winItemUseClose(WinWork* wp) {
    CloseCounterEntry(wp->useWindows[0]);
    CloseCounterEntry(wp->useWindows[1]);
    g_Manager->m_UseItem->close();
}

// 0x71004b14e0
void winItemListMake(WinWork* wp) {
    wp->itemList = WIN_ITEM_LIST_ITEM;
    // TODO: the first state: the list of items when the pouch holds any (0x71004b14e0-0x71004b1570).
    wp->itemState = CountHaveItems() > 0 ? WIN_ITEM_STATE_LIST : WIN_ITEM_STATE_TABS;
    wp->itemCursor[0] = wp->itemCursor[1] = 0;
    wp->itemTop[0] = wp->itemTop[1] = 0;
    // TODO: the mail list: wp->mailCount letters once ITEM_KEY_MAIL_RECIEVER is held (else it
    // is taken), each a WinMailEntry {order, name} pushed onto wp->mails for every pouch letter
    // with a name (0x71004b15a0-0x71004b2390).
    wp->mailScroll = 0;
    wp->mailSelect = 0;
    wp->mailSelected = 0;
    wp->mailCursor = 0;
    wp->mailTop = 0;
    winItemListRefresh(wp);
    // Prints the tab button's title on its "Txt_Btn" node and shows it unread.
    // 0x71004b23a0
    auto setTab = [](const std::string& part, const std::string& label) {
        Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
        if (!menu.m_Parts.empty()) {
            SetPartLabel(&menu, part.c_str(), "Txt_Btn", label.c_str());
        }
        menu.playPartAnim(part.c_str(), "Btn_Item_Default", 0, false, false, false);
        menu.playPartAnim(part.c_str(), "Btn_Item_Unread_Off", 1, false, false, false);
    };
    // TODO: check the three parts' names (built on the stack: "Lct_Btn_" + ...).
    setTab("Lct_Btn_Item", "MainMenuItem_Btn01");
    setTab("Lct_Btn_KeyItem", "MainMenuItem_Btn02");
    setTab("Lct_Btn_Mail", "MainMenuItem_Btn03");
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    menu.playPartAnim("Lct_Scroll_Item", "Scroll_L_Type_Item", 0, false, false, false);
    menu.playPartAnim("Lct_Scroll_KeyItem", "Scroll_L_Type_Item", 0, false, false, false);
    menu.playPartAnim("Lct_Scroll_Mail", "Scroll_L_Type_Mail", 0, false, false, false);
    winMailUnitsSet();
    // TODO: the item counts ("Txt_ItemNum_00"/"_01" from "MainMenuItem_ItemNum01"/"02", the
    // limit raised by ITEM_KEY_POUCH), the backgrounds' "MainMenu_Item_Bg_KeyItem_In" and
    // "_Mail_In", the mail units' "Btn_Select_Mail_Default"/"_Select" and the mail list's
    // places from "Lct_Mail00"/"01" (0x71004b1c00 on).
}

// 0x71004b5810
void winItemDisp(WinWork* wp, s32 list, f32 x, f32 y) {
    s32 count;
    if (list == WIN_ITEM_LIST_MAIL) {
        count = wp->mailCount;
    } else if (list == WIN_ITEM_LIST_KEY) {
        count = std::min<s32>(wp->keyCount, WIN_ITEM_UNIT_COUNT);
    } else if (list == WIN_ITEM_LIST_ITEM) {
        count = std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
    } else {
        count = 0;
    }
    Layer* units = g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM];
    s32 i = 0;
    for (; i < count; i++) {
        s32 id;
        if (list == WIN_ITEM_LIST_ITEM) {
            id = GetHaveItemId(i);
        } else {
            id = wp->keyIds[i];
        }
        f32 scroll = wp->itemScroll[list];
        s32 row = i / 2;
        // The rows below the bottom of the screen are not placed.
        if (y + 100.0f - static_cast<f32>(row * 38) - 10.0f + 20.0f + scroll < -240.0f) {
            break;
        }
        // The row height and the column width come from the first three locators of the list.
        bool items = list == WIN_ITEM_LIST_ITEM;
        math::Vec3 first = winGetLocatorPos(wp, WIN_MENU_ITEM, items ? "Lct_Item00" : "Lct_KeyItem00", nullptr);
        math::Vec3 second = winGetLocatorPos(wp, WIN_MENU_ITEM, items ? "Lct_Item01" : "Lct_KeyItem01", nullptr);
        math::Vec3 third = winGetLocatorPos(wp, WIN_MENU_ITEM, items ? "Lct_Item02" : "Lct_KeyItem02", nullptr);
        f32 rowHeight = first.get_y() - third.get_y();
        if (rowHeight > 0.0f) {
            wp->itemRowHeight = rowHeight;
            math::Vec3 pos(x + static_cast<f32>(i & 1) * (second.get_x() - first.get_x()),
                           scroll + rowHeight * static_cast<f32>(-row), 0.0f);
            winItemUnitSet(wp, list, pos, id, &units[i], "Txt_", "MainMenuItem_Name", true);
        }
    }
    // The units past the last item are emptied.
    for (; i < WIN_ITEM_UNIT_COUNT; i++) {
        winItemUnitSet(wp, list, math::Vec3Static::Zero(), 0, &units[i], "Txt_", "MainMenuItem_Name", true);
    }
}

// 0x71004b3070
s32 winItemMain(WinWork* wp) {
    switch (wp->itemState) {
    case WIN_ITEM_STATE_TABS:
        // TODO: choosing a list: the stick moves between the items, the important things and
        // the mail ("MainMenu_Item_Select_ItoK", "_KtoI", "_ItoM", "_MtoI", "_KtoM", "_MtoK", the
        // backgrounds' "MainMenu_Item_Bg_KeyItem_In"/"_Out", "_Bg_Mail_In"/"_Out"/"_Hide",
        // "MainMenu_Item_Sub_KeyItem_In"), A enters it (WIN_ITEM_STATE_LIST), B closes (-2).
        break;
    case WIN_ITEM_STATE_LIST:
        // TODO: in a list: the cursor (winItemCursorMove, winItemCursorSe, the slide sounds
        // "SE_SYS_Menu_Item_Slide_Up"/"_Down"/"_UpStop"/"_DownStop" and winItemScrollUpdate), A
        // uses an item (winItemPush, winItemUseOpen) or opens Luigi's books
        // (ITEM_KEY_LUIGI__BOOK1-5, ITEM_KEY_GHOST_DIARY: winLugBookOpen), the sort key opens the
        // sort window (winSortEntry, WIN_ITEM_STATE_SORT), B goes back to the tabs.
        break;
    case WIN_ITEM_STATE_MAIL:
        // TODO: reading a letter (winMailListScroll, winMailUnitSelect, "Txt_Body_L"/"_R",
        // "Txt_Page_L_Num"/"_R_Num").
        break;
    case WIN_ITEM_STATE_SORT:
        if (!winSortCheck(wp)) {
            wp->itemState = wp->sortReturnState;
        }
        break;
    default:
        // TODO: the item-use window's states (winItemUseClose once it has closed) and Luigi's
        // book ("Wdw_LUGbook_Page", "_Closing_On"/"_Off", "_End", "_Continue", "_Type",
        // "Txt_Closing", "SE_SYS_Menu_Book_Page_Next_NG"); the mail window's "Wdw_Common_Out"
        // and "Fade_Thin_Black_Out" (0x71004b3070-0x71004b54b4).
        break;
    }
    return 0;
}

// The draw callbacks of the two item-use windows' descriptors (0x7100ed1b28, 0x7100ed1b58: the
// GC window_desc values). The Switch draws the windows with their layouts, so both are empty.
// 0x71004b5cf0
static void itemUseDisp(WinMgrEntry* entry) {}
// 0x71004b5d00
static void itemUseDisp2(WinMgrEntry* entry) {}

namespace {

// winBadgeListRefresh's body, which winBadgeInit repeats.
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

void winBadgeListRefresh(WinWork* wp) {
    RefreshBadgeEntries(wp);
}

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

// How many badges the pouch holds.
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

// 0x71004b99f0
void winBadgeCursorMove(WinWork* wp, bool list, s32 from, s32 to) {
    Layer* toUnit = &g_WinModel.m_BadgeUnits[to % WIN_BADGE_UNIT_COUNT];
    if (list) {
        toUnit = &g_WinModel.m_BadgeWindowUnits[to % WIN_BADGE_UNIT_COUNT];
    }
    Layer* fromUnit = &g_WinModel.m_BadgeUnits[from % WIN_BADGE_UNIT_COUNT];
    if (list) {
        fromUnit = &g_WinModel.m_BadgeWindowUnits[from % WIN_BADGE_UNIT_COUNT];
    }
    bool fromDisabled = winBadgeIsDisabled(wp, list, from);
    bool toDisabled = winBadgeIsDisabled(wp, list, to);
    fromUnit->playAnim(fromDisabled ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default", 0, false, false, false);
    toUnit->playAnim(toDisabled ? "Btn_Select_Badge_DisableSelect" : "Btn_Select_Badge_Select", 0, false, false,
                     false);
}

namespace {

// winBadgeButtonsUpdate's body, which winBadgeInit repeats.
inline void UpdateBadgeButtons(WinWork* wp) {
    s32 list = wp->badgeList;
    s32 count = wp->badgeEntryCount;
    if (list == 0) {
        count = CountHaveBadges();
    }
    s32 first = static_cast<s32>((wp->badgeScroll[list != 0] - 36.0f) / 72.0f);
    s32 last = std::min(count, first + 10);
    for (s32 i = first; i < last; i++) {
        Layer* unit = &g_WinModel.m_BadgeUnits[i % WIN_BADGE_UNIT_COUNT];
        if (list != 0) {
            unit = &g_WinModel.m_BadgeWindowUnits[i % WIN_BADGE_UNIT_COUNT];
        }
        unit->playAnim(winBadgeIsDisabled(wp, list != 0, i) ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default",
                      0, false, false, false);
    }
}

}  // namespace

// 0x71004b9d00
void winBadgeInit(WinWork* wp) {
    s32 badges = CountHaveBadges();
    Explain* explain = g_Manager->m_Explain;
    if (badges > 0) {
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_Ending = true;
        explain->m_Shown = true;
    } else {
        explain->out(1);
    }
    wp->badgeScroll[0] = wp->badgeScrollTo[0] = static_cast<f32>(wp->badgeTop[0] * 72);
    wp->badgeScroll[1] = wp->badgeScrollTo[1] = static_cast<f32>(wp->badgeTop[1] * 72);
    RefreshBadgeEntries(wp);
    UpdateBadgeButtons(wp);
}

// 0x71004b9860
void winBadgeButtonsUpdateList(WinWork* wp, bool list) {
    s32 count = wp->badgeEntryCount;
    if (!list) {
        count = CountHaveBadges();
    }
    s32 first = static_cast<s32>((wp->badgeScroll[list] - 36.0f) / 72.0f);
    s32 last = std::min(count, first + 10);
    for (s32 i = first; i < last; i++) {
        Layer* unit = &g_WinModel.m_BadgeUnits[i % WIN_BADGE_UNIT_COUNT];
        if (list) {
            unit = &g_WinModel.m_BadgeWindowUnits[i % WIN_BADGE_UNIT_COUNT];
        }
        unit->playAnim(winBadgeIsDisabled(wp, list, i) ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default",
                       0, false, false, false);
    }
}

void winBadgeButtonsUpdate(WinWork* wp) {
    UpdateBadgeButtons(wp);
}

// The badge menu's state while the worn badges' window closes.
const s32 WIN_BADGE_STATE_WINDOW_OUT = 2002;

// 0x71004b83c0
s32 winBadgeListMain(WinWork* wp, bool list) {
    s32 index = list ? 1 : 0;
    s32 count = list ? wp->badgeEntryCount : CountHaveBadges();
    u32 trigger = wp->trigger;
    if (count > 0 && (trigger & WIN_KEY_A)) {
        // A wears or takes off the badge under the cursor: refused (SE_SYS_Menu_NG) when it
        // costs more BP than are left.
        s32 slot = list ? wp->badgeEntries[wp->badgeCursor[1]].slot : wp->badgeCursor[0];
        bool worn = list ? wp->badgeEntries[wp->badgeCursor[1]].have
                         : pouch::g_PouchData->equipBadges[slot] != "ITEM_NULL";
        if (!worn) {
            s32 id = list ? wp->badgeEntries[wp->badgeCursor[1]].id
                          : GetItemIndex(std::string(pouch::g_PouchData->haveBadges[slot]).c_str());
            if (pouch::g_PouchData->unallocatedBp < GetItemDataAt(id)->needBp) {
                PlayMenuSe("SE_SYS_Menu_NG");
            } else {
                winBadgeOnSe();
                pouch::g_PouchData->equipBadgeIndex(slot);
            }
        } else {
            winBadgeOffSe();
            pouch::g_PouchData->unequipBadgeIndex(slot);
        }
        // TODO: the pushed button ("Btn_Select_Badge_Push"/"_DisablePush"), the BP gauge's
        // "MainMenu_Badge_BPlack", the list refreshed (RefreshBadgeEntries, UpdateBadgeButtons)
        // and Mario's picture's texture changed for the emblem badges
        // ("contents:/character/pera/MAR.W.bntx", "MAR.L.bntx", "MAR.WL.bntx",
        // ITEM_BADGE_SUPER_EMBLEM_L) (0x71004b85b8-0x71004b8fc0).
    }
    if (trigger & WIN_KEY_B) {
        if (list) {
            PlayMenuSe("SE_SYS_Menu_Badge_Window_Close");
            return -2;
        }
        return -2;
    }
    // TODO: the stick and the triggers (0x5000, 0xa000) move the cursor and page
    // (winBadgeCursorMove, the scroll to row * 72); X opens the worn badges' window
    // ("Wdw_Badge", at the menu's "Lct_Pos_Wdw" with winItemWindowOpen, "Wdw_Badge_View_Default",
    // WIN_BADGE_STATE_WINDOW); the sort key opens the sort window (winSortEntry,
    // WIN_BADGE_STATE_SORT) (0x71004b8fc0 on).
    (void)index;
    return 0;
}

// 0x71004ba100
s32 winBadgeMain(WinWork* wp) {
    s32 top = wp->badgeTop[0];
    s32 badges = CountHaveBadges();
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_BADGE];
    menu.playPartAnim("Lct_Scroll", badges > 8 ? "Scroll_L_Type_Badge" : "Scroll_L_Off", 0, false, false, false);
    winMenuScrollBar(wp, WIN_MENU_BADGE, "Lct_Scroll", top, badges, 8, "Scroll_L");
    switch (wp->badgeState) {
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
        if (wp->trigger & WIN_KEY_PAD_LEFT) {
            winSortClose();
        }
        break;
    case WIN_BADGE_STATE_WINDOW: {
        Layer* window = g_Manager->findBind("Wdw_Badge");
        if (window != nullptr && wp->badgeEntryCount > 7) {
            BindModel* scroll = nullptr;
            for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = window->m_PartModels.begin();
                 it != window->m_PartModels.end(); ++it) {
                if (strcmp("Lct_Scroll", it->first->m_Name) == 0) {
                    scroll = it->second;
                }
            }
            winScrollBar(scroll, wp->badgeTop[1], wp->badgeEntryCount, 7, "Scroll_S");
        }
        s32 result = winBadgeListMain(wp, true);
        if (result == -2) {
            RefreshBadgeEntries(wp);
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            wp->badgeState = WIN_BADGE_STATE_LIST;
        } else if (result != 0) {
            if (result != -1) {
                return result;
            }
            g_WinWork.flags |= WIN_CLOSING;
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            wp->badgeState = WIN_BADGE_STATE_WINDOW_OUT;
        }
        break;
    }
    case WIN_BADGE_STATE_WINDOW_OUT:
        // Back in the list once the window's closing animation has ended.
        if (g_WinModel.m_ItemWindow.isPartAnimEnd(nullptr, 0)) {
            RefreshBadgeEntries(wp);
            wp->badgeState = WIN_BADGE_STATE_LIST;
        }
        break;
    }
    winItemWindowClose(wp, false);
    return 0;
}

// 0x71004ba7f0
void winBadgeDisp(s32 camera, WinWork* wp, s32 sheet) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    SetMenuPos(WIN_MENU_BADGE, wp->sheets[sheet], sheet != 0 ? -50.0f : 0.0f);
    winMenuSetText(wp, WIN_MENU_BADGE, "Txt_BP", "MainMenuBadge_01", pouch->maxBp, 0);
    winMenuSetText(wp, WIN_MENU_BADGE, "Txt_BP_Sdw", "MainMenuBadge_01", pouch->maxBp, 0);
    winMenuSetText(wp, WIN_MENU_BADGE, "Txt_BPUnused", "MainMenuBadge_02", pouch->unallocatedBp, 0);
    winMenuSetText(wp, WIN_MENU_BADGE, "Txt_BPUnused_Sdw", "MainMenuBadge_02", pouch->unallocatedBp, 0);
    winBadgeBpAnim(wp, pouch->unallocatedBp, pouch->maxBp);
    // The held badges' rows are as far apart as the menu's first two badge locators.
    math::Vec3 first = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Badge00", nullptr);
    math::Vec3 second = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Badge01", nullptr);
    winBadgeListDisp(wp, false, math::Vec3Static::Zero(), first.get_y() - second.get_y());
    // The worn badges' window spaces its rows by its own locators (zero for a missing one).
    Layer* window = g_Manager->findBind("Wdw_Badge");
    gfx::lct::Locator* lct0 = window->findLocator("Lct_Badge00");
    f32 y0 = lct0 != nullptr ? lct0->m_WorldPos.y : 0.0f;
    gfx::lct::Locator* lct1 = window->findLocator("Lct_Badge01");
    f32 y1 = lct1 != nullptr ? lct1->m_WorldPos.y : 0.0f;
    winBadgeListDisp(wp, true, math::Vec3Static::Zero(), y0 - y1);
}

namespace {

// The index in the item table of the item called `name`, found by its name; -1 when it has none.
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

// 0x71004bae30
void winBadgeListDisp(WinWork* wp, bool list, const math::Vec3& offset, f32 rowHeight) {
    s32 count;
    if (list) {
        count = wp->badgeEntryCount;
    } else {
        count = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (pouch::g_PouchData->haveBadges[i] != "ITEM_NULL") {
                count++;
            }
        }
    }
    // The worn badges' window draws its rows only while it is open.
    s32 shown = 0;
    if (wp->badgeState == WIN_BADGE_STATE_WINDOW + 10 || wp->badgeState == WIN_BADGE_STATE_WINDOW ||
        (wp->badgeState == WIN_BADGE_STATE_SORT && wp->sortReturnState == WIN_BADGE_STATE_WINDOW)) {
        if (g_Manager->findBind("Wdw_Badge") != nullptr) {
            shown = count;
        }
    }
    if (!list) {
        shown = count;
    }
    for (s32 row = 0; row < WIN_BADGE_UNIT_COUNT; row++) {
        winBadgeUnitDisp(wp, row, math::Vec3Static::Zero(), 0, list, -1, false, false, false, false);
    }
    f32 scroll = wp->badgeScroll[list];
    s32 first = static_cast<s32>((scroll - 36.0f) / 72.0f);
    s32 last = first + 10;
    if (shown <= last) {
        last = shown;
    }
    for (s32 i = first; i < last; i++) {
        if (i < 0) {
            continue;
        }
        math::Vec3 pos(offset.get_x(), scroll + (offset.get_y() - static_cast<f32>(i) * rowHeight), offset.get_z());
        bool selected = i == wp->badgeCursor[list];
        if (!list) {
            s32 id = FindItemIndex(std::string(pouch::g_PouchData->haveBadges[i]).c_str());
            bool isNew = pouch::g_PouchData->newBadge[i];
            bool worn;
            bool disabled;
            if (pouch::g_PouchData->equipBadges[i] == "ITEM_NULL") {
                worn = false;
                disabled = pouch::g_PouchData->unallocatedBp < GetItemDataAt(id)->needBp;
            } else {
                worn = true;
                disabled = false;
            }
            winBadgeUnitDisp(wp, i, pos, id, false, GetItemDataAt(id)->needBp, worn, disabled, selected, isNew);
        } else {
            WinBadgeEntry& entry = wp->badgeEntries[i];
            s32 id = entry.id;
            bool worn = entry.have;
            bool isNew = pouch::g_PouchData->newBadge[entry.slot];
            bool disabled = !worn && pouch::g_PouchData->unallocatedBp < GetItemDataAt(id)->needBp;
            winBadgeUnitDisp(wp, i, pos, id, true, GetItemDataAt(id)->needBp, worn, disabled, selected, isNew);
        }
    }
}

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

void winBadgeOnSe() {
    PlayMenuSe("SE_SYS_Menu_Badge_On");
}

void winBadgeOffSe() {
    PlayMenuSe("SE_SYS_Menu_Badge_Off");
}

// main has it in another unit (its closures are $_0 and $_1 there). Defined last, so that
// its closures come after the sorts' ($_0-$_5) in this one.
// 0x71004acef0
s32 winMarioMain(WinWork* wp) {
    // TODO: the menu's keys (0x71004acef0-0x71004af17c): cursor moves between the status rows
    // and the special moves (winMarioCursorMove), the explanation (winExplainSet), the
    // controller window (A on the controller row) and the special move picture (A on a move).
    // Only the opening of the two windows is drafted below.
    s32 cursor = wp->marioCursor;
    if (cursor == WIN_MARIO_CURSOR_SKILLS) {
        Layer* parent = g_Manager->addBind("MainMenu_MAR_Controller_Parent");
        SetupWinLayer(parent, "Wdw_Common", false);
        Layer* controller = g_Manager->addBind("MainMenu_MAR_Controller");
        SetupWinLayer(controller, "MainMenu_MAR_Controller", false);
        f32 z = 210.0f;
        // $_0, once the controller window has loaded: the page of the controls Mario has
        // learnt (channel 1's frame is their count: the story's first chapters, the curse
        // moves, the boots' and the hammer's levels), the Joy-Con or Pro Controller picture,
        // and the party rows disabled while fewer than two partners are present.
        // 0x71004afb2c
        controller->setOnLoaded([controller, z] {
            FadeInBehind(z);
            controller->setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
            f32 count = 0.0f;
            if (pouch::GswEvent().CompareLE("STG0_07")) {
                count += 1.0f;
            }
            if (pouch::GswEvent().CompareLE("STG0_17")) {
                count += 1.0f;
            }
            if (pouch::GswEvent().CompareLE("STG1_07")) {
                count += 1.0f;
            }
            pouch::PouchData* pouch = pouch::g_PouchData;
            if (pouch->checkItem("ITEM_KEY_PLANE") > 0) {
                count += 1.0f;
            }
            if (pouch->checkItem("ITEM_KEY_SLIT") > 0) {
                count += 1.0f;
            }
            // The spin jump and the super hammer.
            if (pouch->getBootsLv() >= 2) {
                count += 1.0f;
            }
            if (pouch->getHammerLv() >= 2) {
                count += 1.0f;
            }
            if (pouch->checkItem("ITEM_KEY_ROLL") > 0) {
                count += 1.0f;
            }
            if (pouch->checkItem("ITEM_KEY_SHIP") > 0) {
                count += 1.0f;
            }
            // The tornado jump and the ultra hammer.
            if (pouch->getBootsLv() == 3) {
                count += 1.0f;
            }
            if (pouch->getHammerLv() == 3) {
                count += 1.0f;
            }
            controller->playAnim("MainMenu_MAR_Controller_Open", 1, false, false, false);
            HoldAnimFrame(controller, count);
            controller->playAnim(hid::g_Manager->m_IsFullKey ? "MainMenu_MAR_Controller_ProCon"
                                                              : "MainMenu_MAR_Controller_JoyCon",
                                 0, false, false, false);
            if (count >= 6.0f) {
                s32 partners = CountPresentPartners();
                if (partners == 0) {
                    controller->playAnim("MainMenu_MAR_Controller_Party_Disable", 2, false, false, false);
                    controller->playAnim("MainMenu_MAR_Controller_PartyAbility_Disable", 3, false, false,
                                         false);
                    controller->playAnim("MainMenu_MAR_Controller_PartyHint_Disable", 5, false, false, false);
                }
                if (partners <= 1) {
                    controller->playAnim("MainMenu_MAR_Controller_PartyChange_Disable", 4, false, false,
                                         false);
                }
                if (wld::fld::player::GetMario()->m_Pera->m_Type == wld::chr::PERA_DOT) {
                    controller->playAnim("MainMenu_MAR_Controller_MAR_Dot_Disable", 6, false, false, false);
                }
            }
            controller->playPartAnim("Lct_MAR_1", "N_WaitA1", 0, false, false, false);
            EnableLocator(controller, "Lct_MAR_1_1");
            controller->playPartAnim("Lct_MAR_2", "N_WaitA1", 0, false, false, false);
            controller->playPartAnim("Lct_MAR_3", "N_WaitA1", 0, false, false, false);
            EnableLocator(controller, "Lct_MAR_3_1");
            controller->refresh();
        });
    } else if (static_cast<u32>(cursor - WIN_MARIO_CURSOR_SKILL) < WIN_MARIO_SKILL_COUNT) {
        winMarioSkillPush(wp, cursor);
        PlayMenuSe("SE_SYS_Menu_Special_Window_Open");
        Layer* picture = g_Manager->addBind("Wdw_AcImg");
        SetupWinLayer(picture, "Wdw_AcImg", false);
        s32 skill = cursor - WIN_MARIO_CURSOR_SKILL;
        f32 z = 210.0f;
        // $_1, once the move picture's window has loaded: its type "Wdw_AcImg_Type_SpSkill"
        // held at the move's frame, and the title, action command and note texts of the move's
        // weapon ("Txt_Title", "Txt_Ac", "Txt_Note"), as party_skill_guide_disp does.
        // 0x71004b034c
        picture->setOnLoaded([picture, skill, z] {
            FadeInBehind(z);
            picture->playAnim("Wdw_AcImg_In", 0, false, false, false);
            picture->playAnim("Wdw_AcImg_Type_SpSkill", 1, false, false, false);
            HoldAnimFrame(picture, static_cast<f32>(skill));
            if (picture->m_Model != nullptr) {
                picture->m_Model->m_Translate = float32x4_t{0.0f, 0.0f, z, 0.0f};
            }
            const char* name = g_MarioSkillWeapons[skill];
            snd::fnd::StringFind<wld::btl::data::WEAPON>::SearchData** found =
                wld::btl::data::g_WeaponTable.SearchHash(name, snd::fnd::CalcCrc32(name, 0));
            const wld::btl::data::WEAPON* weapon = found != nullptr ? (*found)->m_Data : nullptr;

            msg::pm2::InsertValues title;
            title.values[0] = msg::Message::Value(weapon->m_MsgName);
            char16_t text[0x80];
            s32 length = msg::pm2::ExpandText(title, text, 0x100, "Wdw_AcImg_00");
            PrintStyled(NodeWriter(picture, "Txt_Title"), text, length, "Wdw_AcImg_00");

            msg::pm2::InsertValues ac;
            ac.values[0] = msg::Message::Value(weapon->m_MsgAc);
            length = msg::pm2::ExpandText(ac, text, 0x100, "Wdw_AcImg_02");
            PrintStyled(NodeWriter(picture, "Txt_Ac"), text, length, "Wdw_AcImg_02");

            std::string note = weapon->m_MsgNote;
            msg::TextWriter* writer = NodeWriter(picture, "Txt_Note");
            writer->StartPrint();
            writer->resetCursor();
            writer->printLabel(note.c_str());
            writer->EndPrint();
        });
    }
    return 0;
}

}  // namespace hud
}  // namespace ui
