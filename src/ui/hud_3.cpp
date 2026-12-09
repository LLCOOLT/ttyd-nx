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
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/fnd/string_find.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "sys/qqsort.h"
#include "sys/system.h"
#include "ui/hud/hud_3.h"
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

namespace ui {
namespace hud {

// The name of the sort window's button `index` of `count` (0x71004a17e0; file-local in main, which
// passes its result pointer in x0).
static std::string winSortButtonName(s32 count, s32 index);

namespace {

// Plays a menu sound effect.
__attribute__((always_inline)) inline void PlayMenuSe(const char* name) {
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
__attribute__((always_inline)) inline void PushSheet(WinWork* wp, s32 timer, const char* anim) {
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
        msg::CalcLabelWidth(writer, label);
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
    #pragma clang loop unroll(full)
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
namespace {
inline s32& TabState(WinTab& t) { return *reinterpret_cast<s32*>(t.pad_c); }
inline s32& TabTimer(WinTab& t) { return *reinterpret_cast<s32*>(t.pad_c + 4); }
inline s32& SheetStep(WinSheet& s) { return *reinterpret_cast<s32*>(s.pad_10); }
inline s32 CountBadges() {
    s32 n = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch::g_PouchData->haveBadges[i] != "ITEM_NULL") {
            n++;
        }
    }
    return n;
}
struct GoldEffectSetter {
    s32 goldCount;
    void operator()(gfx::models::PeraChara* chara) const {
        chara->m_YFlipBits[gfx::models::PeraChara::EFFECT_TYPE_GOLD] = goldCount > 0;
    }
};
}  // namespace

s32 winRootMain(WinWork* wp) {
    auto& menuTextX = *reinterpret_cast<f32*>(wp->pad_18c + 4);
    auto& menuTextY = *reinterpret_cast<f32*>(wp->pad_18c + 8);
    auto& menuTextState = *reinterpret_cast<s32*>(wp->pad_18c + 12);
    auto& menuTextTimer = *reinterpret_cast<s32*>(wp->pad_18c + 16);
    auto& cursorPosX = *reinterpret_cast<f32*>(&wp->mailSaveCursorX);
    auto& cursorPosY = *reinterpret_cast<f32*>(&wp->mailSaveCursorY);
    auto& partyDispCount = wp->marioSkillCount;

    s32 result = 0;
    switch (wp->state) {
    case WIN_STATE_OPEN: {
        gfx::SceneDrawEvent ev;
        ev.m_Width = 1.0f;
        ev.m_Height = 8.0f;
        *reinterpret_cast<f32*>(&ev.pad_08[0]) = 8.0f;
        *reinterpret_cast<f32*>(&ev.pad_08[1]) = 0.75f;
        ev.m_Arg = 6;
        g_Wld->m_GfxObj->m_Scenes[0].m_Scene2dEarly->m_HideFlags |= 1;
        g_Wld->m_GfxObj->m_Scenes[1].m_Scene2dEarly->m_HideFlags |= 1;
        gfx::g_Manager->m_Renderer->sendEvent(0xe, &ev);
        snd::g_GogoS->PauseMenuIn(0.0f, snd::data::GetDefineData("SND_VOLUME_MENU_BGM")->value.f);
        winMenuIn(wp);
        wp->partyChanged = 0;
        PlayMenuSe("SE_SYS_Menu_Open");

        wp->tabs[0].menu = WIN_MENU_MARIO;
        wp->tabs[0].x = 1000.0f;
        wp->tabs[0].y = 1000.0f;
        wp->tabs[0].msg = "msg_menu_mario";
        wp->tabCount = 1;

        bool haveBadge = false;
        pouch::GswEvent event;
        if (static_cast<u32>(event.CompareNo(as::string("STG0_17").c_str())) >= 2) {
            haveBadge = CountBadges() > 0;
        }

        s32 partyCount = 0;
        for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
            if (pouch::g_PouchData->party[i].joined && !pouch::g_PouchData->party[i].away) {
                partyCount++;
            }
        }
        if (partyCount >= 1) {
            WinTab& t = wp->tabs[wp->tabCount++];
            t.menu = WIN_MENU_PARTY;
            t.x = 1000.0f;
            t.y = 1000.0f;
            t.msg = "msg_menu_nakama";
        }
        {
            WinTab& t = wp->tabs[wp->tabCount++];
            t.menu = WIN_MENU_ITEM;
            t.x = 1000.0f;
            t.y = 1000.0f;
            t.msg = "msg_menu_mochimono";
        }
        if (haveBadge) {
            WinTab& t = wp->tabs[wp->tabCount++];
            t.menu = WIN_MENU_BADGE;
            t.x = 1000.0f;
            t.y = 1000.0f;
            t.msg = "msg_menu_badge";
        }
        {
            WinTab& t = wp->tabs[wp->tabCount++];
            t.menu = WIN_MENU_LOG;
            t.x = 1000.0f;
            t.y = 1000.0f;
            t.msg = "msg_menu_kiroku";
        }
        {
            WinTab& t = wp->tabs[wp->tabCount++];
            t.menu = WIN_MENU_SETTING;
            t.x = 1000.0f;
            t.y = 1000.0f;
            TabState(t) = 0;
            t.msg = "Wdw_Sort_Btn01";
        }

        for (s32 i = 0; i < wp->tabCount; i++) {
            if (wp->tabs[i].menu == wp->openPage) {
                wp->tab = i;
            }
        }

        wp->logWindowOffset = 160.0f;
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 6; i++) {
            wp->sheets[i].menu = -1;
            wp->sheets[i].timer = -1;
        }
        wp->sheets[0].x = 0.0f;
        wp->sheets[0].y = 0.0f;
        wp->sheets[0].timer = 0;
        wp->sheets[0].menu = wp->tabs[wp->tab].menu;
        winTabSelect(wp, wp->tabs[wp->tab].menu);
        SetMenuPos(wp->sheets[0].menu, wp->sheets[0], 0.0f);
        if (wp->sheets[1].menu >= 0 && wp->sheets[1].menu < 6) {
            SetMenuPos(wp->sheets[1].menu, wp->sheets[1], -50.0f);
        }

        menuTextState = 0;
        menuTextX = 0.0f;
        menuTextY = 0.0f;
        wp->menuText = "";
        wp->marioWork0 = 0;
        wp->marioState = 0;
        wp->marioSkillWork = 0;
        partyDispCount = 0;
        for (s32 i = 1; i < pouch::PARTY_COUNT; i++) {
            if (pouch::g_PouchData->party[i].joined) {
                partyDispCount++;
            }
        }

        wp->marioCursor = WIN_MARIO_CURSOR_SKILLS;
        winPartyListMake(wp);
        winItemListMake(wp);
        winBadgeListMake(wp);
        winLogListMake(wp);
        winSettingSetup(wp);
        wp->sortBusy = 0;
        cursorPosY = 300.0f;
        wp->sortX = -1000.0f;
        wp->sortY = -1000.0f;
        wp->sortToX = -1000.0f;
        wp->sortToY = -1000.0f;
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 4; i++) {
            wp->sortUsed[i] = false;
            wp->sortUsed[i + 4] = true;
            wp->sortTypes[i] = 0;
        }
        wp->state = WIN_STATE_TABS;
        switch (wp->tabs[wp->tab].menu) {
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
        }
        winTabInit(wp);
        break;
    }
    case WIN_STATE_TABS:
        if (wp->trigger & (WIN_KEY_B | WIN_KEY_PAD_LEFT)) {
            if (wp->sheets[0].timer == 100) {
                wp->state = 20;
            }
        } else if (wp->trigger & WIN_KEY_A) {
            if (wp->sheets[0].timer == 100) {
                switch (wp->tabs[wp->tab].menu) {
                case WIN_MENU_MARIO:
                    winMarioInit(wp);
                    wp->state = WIN_STATE_MENU + WIN_MENU_MARIO;
                    break;
                case WIN_MENU_PARTY:
                    winPartyInit(wp);
                    wp->state = WIN_STATE_MENU + WIN_MENU_PARTY;
                    break;
                case WIN_MENU_ITEM:
                    winItemInit(wp);
                    wp->state = WIN_STATE_MENU + WIN_MENU_ITEM;
                    break;
                case WIN_MENU_BADGE:
                    winBadgeInit(wp);
                    wp->state = WIN_STATE_MENU + WIN_MENU_BADGE;
                    break;
                case WIN_MENU_LOG:
                    winLogInit(wp);
                    wp->state = WIN_STATE_MENU + WIN_MENU_LOG;
                    break;
                case WIN_MENU_SETTING:
                    wp->state = WIN_STATE_MENU + WIN_MENU_SETTING;
                    break;
                }
                wp->flags |= 0x4000;
                winTabInit(wp);
                *reinterpret_cast<bool*>(wp->pad_34 + 12) = true;
            }
        } else if (wp->repeat & WIN_KEY_STICK_LEFT) {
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
    case WIN_STATE_MENU + WIN_MENU_SETTING:
        switch (wp->settingState) {
        case 0:
            result = winSettingMain(wp);
            break;
        case 1:
            result = winSettingVibeMain(wp);
            break;
        case 2:
            result = winSettingBrightMain(wp);
            break;
        case 3:
            result = winSettingTitleBackMain(wp);
            break;
        }
        break;
    case 20: {
        winMenuOut(wp);
        gfx::SceneDrawEvent ev;
        ev.m_Arg = 1;
        gfx::g_Manager->m_Renderer->sendEvent(0xe, &ev);
        u32 idx = g_Wld->m_GfxObj->m_SceneIndex;
        g_Wld->m_GfxObj->m_Scenes[0].m_Scene2dEarly->m_HideFlags =
            (g_Wld->m_GfxObj->m_Scenes[0].m_Scene2dEarly->m_HideFlags & ~1) | idx;
        g_Wld->m_GfxObj->m_Scenes[1].m_Scene2dEarly->m_HideFlags =
            (g_Wld->m_GfxObj->m_Scenes[1].m_Scene2dEarly->m_HideFlags & ~1) | (idx ^ 1);
        if (wp->partyChanged == 0) {
            PlayMenuSe("SE_SYS_Menu_Close");
        }
        if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
            wld::chr::color::SetBadgeColor(wld::chr::ChrHandle(mario));
        }
        if (wld::fld::party::Party* partner = wld::fld::g_Manager->m_PartyManager->m_Following) {
            wld::chr::color::SetBadgeColor(wld::chr::ChrHandle(partner));
        }
        if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
            s32 goldCount = 0;
            for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
                if (std::strcmp(pouch::g_PouchData->equipBadges[i].c_str(), "ITEM_BADGE_SUPER_EMBLEM_GOLD") == 0) {
                    goldCount++;
                }
            }
            wld::chr::pera_model::ForEachPeraChara(
                &mario->m_ModelLoads,
                GoldEffectSetter{goldCount});
        }
        if (!g_WinModel.m_Fade.m_Parts.empty() && !g_WinModel.m_Fade.isPartAnimEnd(nullptr, 0)) {
            break;
        }
        snd::g_GogoS->ResumeMenuOut(snd::data::GetDefineData("SND_FADE_MENU_OUT")->value.f);
        s32 musicCount = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (std::strcmp(pouch::g_PouchData->equipBadges[i].c_str(), "ITEM_BADGE_MUSIC_CHANGE") == 0) {
                musicCount++;
            }
        }
        if (musicCount > 0) {
            if (!snd::g_GogoS->m_BadgeBGMPM2) {
                snd::g_GogoS->ChangeBadgeBGM();
                if (snd::fx::FxMSEQ* mseq = snd::g_GogoS->GetFxMSEQ(snd::g_GogoS->m_FxMSEQ)) {
                    mseq->SetData("FXMSEQ_PM2");
                }
                snd::g_GogoS->m_BadgeBGMPM2 = true;
            }
        } else {
            snd::g_GogoS->ResetBadgeBGM();
        }
        wp->state++;
        break;
    }
    case 21: {
        if (void** p = *reinterpret_cast<void***>(wp->pad_34 + 4)) {
            if (*p != nullptr) {
                operator delete(*p);
            }
            *p = nullptr;
            *reinterpret_cast<u32*>(reinterpret_cast<u8*>(p) + 8) = 0;
            *reinterpret_cast<void**>(wp->pad_34 + 4) = nullptr;
        }
        *reinterpret_cast<bool*>(wp->pad_34 + 12) = false;
        if (!g_WinModel.m_Fade.m_Parts.empty() && !g_WinModel.m_Fade.isPartAnimEnd(nullptr, 0)) {
            break;
        }
        winModelHide();
        winMarioExit();
        winPartyExit(wp);
        wp->mails.clear();
        winMailUnitsHide();
        g_CounterEntries[wp->useWindows[0]].flags &= ~1;
        g_CounterEntries[wp->useWindows[1]].flags &= ~1;
        winItemWindowClose(wp, true);
        winBadgeUnitsShow(wp, false);
        winLogExit(wp);
        if (wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario")) {
            mario->m_StopWait->restart(mario, "Menu", true);
        }
        sys::g_SystemFlagsIgnored |= sys::SYSTEM_FLAG_MENU;
        if (wp->partyChanged != 0) {
            return wp->partyCursor != wp->partyFront ? -2 : -3;
        }
        return wp->useItem != 0 ? -3 : -1;
    }
    case 100: {
        for (s32 i = 0; i < wp->tabCount; i++) {
            TabState(wp->tabs[i]) = 10;
        }
        #pragma clang loop unroll(full)
        for (s32 i = 0; i < 6; i++) {
            wp->sheets[i].timer = 10;
        }
        menuTextState = 10;
        s32 musicCount = 0;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (std::strcmp(pouch::g_PouchData->equipBadges[i].c_str(), "ITEM_BADGE_MUSIC_CHANGE") == 0) {
                musicCount++;
            }
        }
        if ((musicCount > 0) != snd::g_GogoS->m_BadgeBGMPM2) {
            snd::g_GogoS->RefreshBGMChannels();
        }
        wp->state++;
        break;
    }
    }

    if (wp->state >= WIN_STATE_MENU && wp->state <= WIN_STATE_MENU + WIN_MENU_SETTING) {
        s32 lock = wp->lockCount - 1;
        if (wp->lockCount < 0) {
            lock = 0;
        } else {
            wp->lockCount = lock;
        }
        if (result == -2) {
            wp->state = 20;
            wp->flags &= ~0x4000;
        } else if (result == 1) {
            if (lock == 0) {
                wp->lockCount = 6;
                winTabNext(wp);
                winTabInit(wp);
            }
        } else if (result == -1) {
            if (lock == 0) {
                wp->lockCount = 6;
                winTabPrev(wp);
                winTabInit(wp);
            }
        }
    }

    s32 step = static_cast<s32>(pouch::g_PouchData->fieldTimeStep);
    for (s32 i = 0; i < 6; i++) {
        WinTab& tab = wp->tabs[i];
        switch (TabState(tab)) {
        case 0:
            tab.x = static_cast<f32>(i) * 105.0f - 205.0f;
            tab.y = 300.0f;
            TabTimer(tab) = i * 4;
            TabState(tab) = 1;
            break;
        case 1:
            TabTimer(tab) -= step;
            if (TabTimer(tab) < 0) {
                TabTimer(tab) = 0;
                TabState(tab)++;
            }
            break;
        case 2:
            tab.y = IntplValue(180.0f, 300.0f, 0, TabTimer(tab), 10, false);
            TabTimer(tab) += step;
            if (TabTimer(tab) >= 11) {
                TabState(tab)++;
            }
            break;
        case 10:
            tab.y = IntplValue(300.0f, 185.0f, 0, TabTimer(tab), 10, false);
            TabTimer(tab) += step;
            if (TabTimer(tab) >= 11) {
                TabState(tab)++;
            }
            break;
        case 11:
            TabTimer(tab) = 16 - i * 4;
            TabState(tab) = 12;
            break;
        case 12:
            TabTimer(tab) -= step;
            if (TabTimer(tab) < 0) {
                TabTimer(tab) = 0;
                TabState(tab)++;
            }
            break;
        }
    }

    for (s32 i = 0; i < 6; i++) {
        WinSheet& sheet = wp->sheets[i];
        switch (sheet.timer) {
        case 0:
            SheetStep(sheet) = 0;
            sheet.timer = 1;
            break;
        case 1:
            SheetStep(sheet) += step;
            if (SheetStep(sheet) >= 31) {
                if (g_WinWork.sheets[i].menu == WIN_MENU_BADGE) {
                    if (CountBadges() < 1) {
                        g_WinWork.flags |= WIN_CLOSING;
                    } else {
                        g_WinWork.flags &= ~WIN_CLOSING;
                    }
                    sheet.timer = 100;
                } else {
                    if (g_WinWork.useItem - 201U < 2) {
                        sheet.timer = 100;
                    } else {
                        g_WinWork.flags &= ~WIN_CLOSING;
                        sheet.timer = 100;
                    }
                }
            }
            break;
        case 10:
            SheetStep(sheet) = 0;
            sheet.timer = 11;
            break;
        case 11:
            SheetStep(sheet) += step;
            if (SheetStep(sheet) > 16) {
                sheet.timer = -1;
            }
            break;
        case 20:
            SheetStep(sheet) = 0;
            sheet.timer = 21;
            break;
        case 21:
            SheetStep(sheet) += step;
            if (SheetStep(sheet) >= 25) {
                if (g_WinWork.sheets[i].menu == WIN_MENU_BADGE) {
                    if (CountBadges() < 1) {
                        g_WinWork.flags |= WIN_CLOSING;
                    } else {
                        g_WinWork.flags &= ~WIN_CLOSING;
                    }
                    sheet.timer = 100;
                } else {
                    if (g_WinWork.useItem - 201U < 2) {
                        sheet.timer = 100;
                    } else {
                        g_WinWork.flags &= ~WIN_CLOSING;
                        sheet.timer = 100;
                    }
                }
            }
            break;
        case 30:
            SheetStep(sheet) = 0;
            sheet.timer = 31;
            break;
        case 31:
            SheetStep(sheet) += step;
            if (SheetStep(sheet) >= 25) {
                if (g_WinWork.sheets[i].menu == WIN_MENU_BADGE) {
                    if (CountBadges() < 1) {
                        g_WinWork.flags |= WIN_CLOSING;
                    } else {
                        g_WinWork.flags &= ~WIN_CLOSING;
                    }
                    sheet.timer = 100;
                } else {
                    if (g_WinWork.useItem - 201U < 2) {
                        sheet.timer = 100;
                    } else {
                        g_WinWork.flags &= ~WIN_CLOSING;
                        sheet.timer = 100;
                    }
                }
            }
            break;
        case 40:
            SheetStep(sheet) = 0;
            sheet.timer = 41;
            break;
        case 41:
            SheetStep(sheet) += step;
            if (SheetStep(sheet) >= 17) {
                sheet.timer = -1;
            }
            break;
        }
    }

    switch (menuTextState) {
    case 0:
        menuTextX = -1920.0f;
        menuTextY = -170.0f;
        menuTextState = 1;
        break;
    case 1:
        menuTextX = IntplValue(-576.0f, 0.0f, 0, menuTextTimer++, 16, false);
        if (menuTextTimer >= 17) {
            menuTextState++;
        }
        break;
    case 2: {
        u32 stick = pouch::g_PouchData->stickTrigger;
        if (stick & 0x100000) {
            wp->menuTextLine = wp->menuTextLine - 2 >= 0 ? wp->menuTextLine - 2 : 0;
        } else if (stick & 0x200000) {
            if (wp->menuTextLine / 2 < (wp->menuTextLines + 1) / 2 - 1) {
                wp->menuTextLine += 2;
            }
        }
        break;
    }
    case 10:
        menuTextX = IntplValue(0.0f, -576.0f, 0, menuTextTimer++, 16, false);
        if (menuTextTimer >= 17) {
            menuTextState++;
        }
        break;
    }

    wp->partyAngle += (wp->partyAngleTo - wp->partyAngle) / 3.0f;
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        wp->itemScrollTo[i] = wp->itemRowHeight * static_cast<f32>(wp->itemTop[i]);
        wp->itemScroll[i] += (wp->itemScrollTo[i] - wp->itemScroll[i]) * 0.5f;
    }
    winMailListScroll(wp, reinterpret_cast<f32*>(&wp->mailScroll), &wp->mailCursor, wp->mailTop, wp->mailSelect);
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

    if (wp->sortBusy == 2) {
        winSortMain(wp, wp->trigger, wp->repeat);
    } else if (wp->sortBusy == 1) {
        Layer* sort = g_Manager->findBind("Wdw_Sort");
        if (sort == nullptr || sort->m_Parts.empty() || sort->isPartAnimEnd(nullptr, 0)) {
            g_WinWork.flags &= ~WIN_CLOSING;
            wp->sortBusy = 2;
        }
        winSortMain(wp, 0, 0);
    }

    if (step > 0) {
        if (wp->state >= 20) {
            for (s32 i = 0; i < step; i++) {
                if (cursorPosY <= 180.0f) {
                    cursorPosX += (wp->cursorX + wp->sheets[0].x) - cursorPosX;
                    cursorPosY += wp->cursorY - cursorPosY;
                } else {
                    cursorPosX += wp->cursorX - cursorPosX;
                    cursorPosY += (wp->cursorY + (wp->tabs[wp->tab].y - 185.0f)) - cursorPosY;
                }
                wp->sortX += (wp->sortToX - wp->sortX) * 0.25f;
                wp->sortY += (wp->sortToY - wp->sortY) * 0.25f;
            }
        } else if (wp->flags & 0x4000) {
            for (s32 i = 0; i < step; i++) {
                cursorPosX += wp->cursorX - cursorPosX;
                cursorPosY += wp->cursorY - cursorPosY;
                wp->sortX += (wp->sortToX - wp->sortX) * 0.25f;
                wp->sortY += (wp->sortToY - wp->sortY) * 0.25f;
            }
        } else {
            for (s32 i = 0; i < step; i++) {
                cursorPosX += wp->cursorX - cursorPosX;
                cursorPosY += (wp->cursorY + (wp->tabs[wp->tab].y - 185.0f)) - cursorPosY;
                wp->sortX += (wp->sortToX - wp->sortX) * 0.25f;
                wp->sortY += (wp->sortToY - wp->sortY) * 0.25f;
            }
        }
    }
    return 0;
}

// 0x71004af180
// FAKE: weak (docs/FAKES.md): main passes `wp` though the body never reads it.
__attribute__((weak)) void winMarioSkillPush(WinWork* wp, s32 cursor) {
    if (cursor >= WIN_MARIO_CURSOR_SKILL) {
        std::string part = "Lct_Sp_Skill" + std::to_string(cursor - WIN_MARIO_CURSOR_SKILL + 1);
        g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Push", 0, true, false, false);
    }
}

// The HUD's 2D scene among the renderer's objects ("fldScene2d"), which the Mario menu's windows
// are set up in; out of line here, unlike the lookups of src/ui/hud.cpp.
// 0x71004af280
// FAKE: noinline (docs/FAKES.md): main keeps it out of line in winMarioMain.
__attribute__((noinline)) static gfx::SceneObj* FindScene2d(gfx::Renderer* renderer) {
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

// 0x71004acb10
void winMarioExit() {
    WinModel& model = g_WinModel;
    Layer& chr = model.m_MarioChr;
    chr.hide();
    gfx::models::DefaultObj* obj = chr.m_Model->m_Obj;
    obj->setTextureFile(0, nullptr);
    // Each material takes the textures of its resource again.
    s32 materialCount = obj->m_G3dModel.GetMaterialCount();
    for (s32 i = 0; i < materialCount; i++) {
        nn::g3d::MaterialObj* material = obj->m_G3dModel.GetMaterial(i);
        const nn::g3d::ResMaterial* resource = material->GetResource();
        s32 textureCount = resource->GetTextureCount();
        for (s32 j = 0; j < textureCount; j++) {
            material->SetTexture(j, resource->GetTexture(j));
        }
    }
    if (!chr.m_Parts.empty()) {
        if (chr.m_Model->m_SoundSignal.GetPtr() != nullptr) {
            snd::SoundSignal::StartAnime(chr.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                                         chr.m_Model->m_SignalTarget, "N_WaitA1", 0);
        }
        chr.m_Model->m_Obj->m_AnimSet->play("N_WaitA1", 0, 0);
    }
    if (model.m_Res0.isValid()) {
        wld::res::ReleaseHandle(wld::res::g_ResManager, wld::res::ResHandle(model.m_Res0.get()));
        model.m_Res0 = wld::res::ResHandle();
    }
    if (model.m_Res1.isValid()) {
        wld::res::ReleaseHandle(wld::res::g_ResManager, wld::res::ResHandle(model.m_Res1.get()));
        model.m_Res1 = wld::res::ResHandle();
    }
    g_Manager->removeBind("MainMenu_MAR_Controller");
    g_Manager->removeBind("MainMenu_MAR_Controller_Parent");
    g_Manager->removeBind("Wdw_AcImg");
}

namespace {

// The number of special moves Mario holds (the cursor places that show a name).
inline s32 WinMarioSkillCount(const WinWork* wp) {
    return wp->marioSkillCount;
}

// The weapon of Mario's special move `index`.
inline const wld::btl::data::WEAPON* FindMarioSkillWeapon(s32 index) {
    const char* name = g_MarioSkillWeapons[index];
    snd::fnd::StringFind<wld::btl::data::WEAPON>::SearchData** found =
        wld::btl::data::g_WeaponTable.SearchHash(name, snd::fnd::CalcCrc32(name, 0));
    return found != nullptr ? (*found)->m_Data : nullptr;
}

}  // namespace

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
    // The special moves' buttons: the name and the cost of each move held, blank for the others.
    for (s32 n = 1; n <= WIN_MARIO_SKILL_COUNT; n++) {
        std::string part = "Lct_Sp_Skill" + std::to_string(n);
        if (n - 1 < WinMarioSkillCount(wp)) {
            if (!menu.m_Parts.empty()) {
                winCalcTextWidth(wp, &menu, part.c_str(), "Txt_", "MainMenuMario_SpSkill_01",
                                 FindMarioSkillWeapon(n - 1)->m_MsgName);
            }
            if (!menu.m_Parts.empty()) {
                winCalcTextWidth(wp, &menu, part.c_str(), "Txt_Point", "MainMenuMario_SpSkill_02",
                                 FindMarioSkillWeapon(n - 1)->m_SpCost, 0);
            }
        } else {
            if (!menu.m_Parts.empty()) {
                winCalcTextWidth(wp, &menu, part.c_str(), "Txt_", nullptr, 0, 0);
            }
            if (!menu.m_Parts.empty()) {
                winCalcTextWidth(wp, &menu, part.c_str(), "Txt_Point", nullptr, 0, 0);
            }
        }
    }
    // The key assignment part shows while the cursor is on a special move.
    menu.playAnim(static_cast<u32>(wp->marioCursor - WIN_MARIO_CURSOR_SKILL) < WIN_MARIO_SKILL_COUNT
                      ? "MainMenu_MAR_KeyAssign_Enable"
                      : "MainMenu_MAR_KeyAssign_Disable",
                  3, false, false, false);
}

namespace {

// Sets layout `layer` up to load `name` under the HUD's root in its 2D scene (as Layer::setup,
// inlined here with the scene of FindScene2d).
__attribute__((always_inline)) inline void SetupWinLayer(Layer* layer, const char* name, bool visible) {
    SceneNode* root = g_SceneNodes->findRoot();
    gfx::SceneObj* scene = FindScene2d(gfx::g_Manager->m_Renderer);
    layer->finalize();
    layer->m_Root = root;
    layer->m_Scene = scene;
    layer->m_Name = name;
    layer->m_Visible = visible;
    layer->m_Model = nullptr;
    layer->m_State = 0;
    layer->load();
}

// Layer::show written out: main has it inlined before the caller is optimised, so the model
// pointer the caller tests afterwards is read again on every path.
inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_Flags &= ~Layer::OBJECT_DIRTY;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_Flags &= ~Layer::OBJECT_DIRTY;
    }
}

// Shows the thin black fade just behind a window at depth `z` and fades it in.
inline void FadeInBehind(f32 z) {
    Layer& fade = g_WinModel.m_Fade;
    if (fade.m_Parts.empty()) {
        return;
    }
    if (!fade.isShown()) {
        ShowLayer(fade);
    }
    if (fade.m_Model != nullptr) {
        fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, z - 1.0f, 0.0f};
    }
    fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
}

// Holds the animation on channel 1 of `layer` at `frame`.
inline void HoldAnimFrame(Layer* layer, f32 frame) {
    if (!layer->m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[1].get()) {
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
    memset(&wp->marioWork0, 0, 12);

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

}  // namespace

// Writes a letter's title in UTF-8, or nothing when it has none.
// Outside the anonymous namespace: an internal helper would get `data->title` loaded at the call
// (argument promotion), before the manager.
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
    return model->m_Obj->m_AnimSet->m_Anims[channel].get();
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
static std::string winSortButtonName(s32 count, s32 index) {
    return std::string("Lct_Btn") + std::to_string(count) + "_" + std::to_string(index + 1);
}

namespace {

// FAKE: always_inline (docs/FAKES.md): shared body inlined into winSortCheck while winSortClose
// stays out of line.
__attribute__((always_inline)) inline void SortCloseBody() {
    Layer* sort = g_Manager->findBind("Wdw_Sort");
    if (sort != nullptr) {
        sort->playAnim("Wdw_Sort_Out", 1, false, false, false);
    }
    PlayMenuSe("SE_SYS_Menu_Sort_Out");
}

}  // namespace

// FAKE: noinline (docs/FAKES.md): main keeps winSortClose out of line in winItemMain/winLogMain/
// winBadgeMain, while winSortCheck still inlines SortCloseBody.
__attribute__((noinline)) void winSortClose() {
    SortCloseBody();
}

bool winSortCheck(WinWork* wp) {
    s32 busy = wp->sortBusy;
    if (busy == 0) {
        SortCloseBody();
    }
    return busy != 0;
}

namespace {

// The buttons of each kind of sort window, each list ended by an empty entry.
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

// 0x7100ed0d38
const WinSortData* const g_WinSortData[WIN_SORT_KIND_COUNT] = {
    s_SortItem, s_SortKey, s_SortBadge, s_SortBadgeList, s_SortLogBadge, s_SortLogFood, s_SortLogEnemy, s_SortMail,
};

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
    while (g_WinSortData[kind][count].msg != nullptr) {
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
        const char* name = button.c_str();
        sort->playPartAnim(name, i == wp->sortCursor ? "Btn_Common_Sort_Select" : "Btn_Common_Sort_Default", 0, false,
                           false, false);
        const char* checkAnim = "Btn_Common_Sort_Check_Off";
        if (wp->sortUsed[wp->sortKind] && i == wp->sortCursor) {
            checkAnim = SortCheckAnim(wp, i);
        }
        sort->playPartAnim(name, checkAnim, 1, false, false, false);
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
    if (wp->sortBusy != 0) {
        std::string chosen = winSortButtonName(wp->sortCount, wp->sortCursor);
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
            } else if (cursor != wp->sortCursor) {
                PlayMenuSe("SE_SYS_Menu_Cursor");
                for (s32 i = 0; i < wp->sortCount; i++) {
                    std::string button = winSortButtonName(wp->sortCount, i);
                    sort->playPartAnim(button.c_str(),
                                       i == wp->sortCursor ? "Btn_Common_Sort_Select" : "Btn_Common_Sort_Default", 0,
                                       false, false, false);
                }
            }
            bool ended = sort->m_Parts.empty();
            if (!ended) {
                gfx::ModelAnim* anim = sort->m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
                ended = anim == nullptr || anim->isEnd();
            }
            if (ended) {
                winLogStoneCenterSet(wp, sort->getLocatorPos(chosen.c_str(), "Lct_C_"));
            }
        }
        winExplainSet(wp, 0, g_WinSortData[wp->sortKind][wp->sortCursor].msg, "", "", -1);
    }
    wp->sortX += (wp->sortToX - wp->sortX) * 0.125f;
    wp->sortY += (wp->sortToY - wp->sortY) * 0.125f;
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
inline s32 CompareLogEvent(const as::string& name) {
    // FAKE: CompareNo works on the global pouch and never reads its object.
    const pouch::GswEvent* event;
    return event->CompareNo(name.c_str());
}

// Makes the log's button for page `page`, titled by the message `label` (GC winLogAddMenu).
inline void AddLogText(WinWork* wp, s32 page, const char* label, bool enabled) {
    WinLogText& text = wp->logTexts[page];
    std::string name = "";
    name = label;
    text.page = page;
    text.text = name;
    s32 count = wp->logTextCount;
    text.enabled = enabled;
    wp->logTextCount = count + 1;
}

}  // namespace

// 0x71004b5d30
void winLogListMake(WinWork* wp) {
    wp->logState = 0;
    wp->logCursor = 0;
    wp->logTextCount = 0;
    bool food = winLogFoodEnabled(wp);
    AddLogText(wp, 0, "msg_menu_kiroku_map", true);
    // The pages open as the prologue's events pass.
    AddLogText(wp, WIN_LOG_PAGE_STONE, "msg_menu_kiroku_stone", CompareLogEvent(as::string("STG0_16")) < 2);
    AddLogText(wp, 1, "msg_menu_kiroku_mono", CompareLogEvent(as::string("STG0_07")) < 2);
    AddLogText(wp, WIN_LOG_PAGE_BADGE, "msg_menu_kiroku_badge", CompareLogEvent(as::string("STG0_17")) < 2);
    AddLogText(wp, WIN_LOG_PAGE_FOOD, "msg_menu_kiroku_ryori", food);
    AddLogText(wp, WIN_LOG_PAGE_MEMO, "msg_menu_kiroku_memo",
               pouch::g_Switch->getGswf("GSWF_IRI_1ST") || pouch::g_Switch->getGswf("GSWF_EVT_URANAISI_FIRST"));
    AddLogText(wp, WIN_LOG_PAGE_ART, "msg_menu_kiroku_artgallery", true);
    AddLogText(wp, WIN_LOG_PAGE_SOUND, "msg_menu_kiroku_soundgallery", true);
    // The map page opens on its map; the star stone, enemy and memo pages set themselves up.
    wp->logSubState = 0;
    wp->logMapOpen = true;
    wp->logMapScroll = wld::fld::item::SetupZeroPos();
    wp->logMapZoomFrom = wld::fld::item::SetupZeroPos();
    wp->logEntries.clear();
    wp->logMapZoomed = true;
    wp->logMapZooming = true;
    wp->logMapZoomTo = wld::fld::item::SetupZeroPos();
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
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 10; i++) {
        WinGalleryList& list = wp->artLists[i];
        list.cursor = 0;
        list.selected = 0;
        list.top = 0;
        list.row = 0;
        list.scroll = 0.0f;
        list.settled = false;
    }
    wp->logPos = wld::fld::item::SetupZeroPos();
    winArtViewExit();
    wp->galleryCount = 0;
    wp->soundPaused = false;
    wp->soundPlayMode = 0;
    wp->soundTrack = nullptr;
    #pragma clang loop unroll(full)
    for (s32 i = 0; i < 10; i++) {
        WinGalleryList& list = wp->soundLists[i];
        list.cursor = 0;
        list.selected = 0;
        list.top = 0;
        list.row = 0;
        list.scroll = 0.0f;
        list.settled = false;
    }
    wp->soundChapter = 0;
    wp->soundTracks.clear();
    wp->soundTitleScroll = 0.0f;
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
        std::string anim =
            i == wp->logCursor ? std::string("Btn_Common_Log_Select") : std::string("Btn_Common_Log_Default");
        button.playAnim(anim.c_str(), 0, false, false, false);
        std::string lockAnim =
            text.enabled ? std::string("Btn_Common_Log_Unlock") : std::string("Btn_Common_Log_Lock");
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
        math::Vec3 pos = lct != nullptr ? math::Vec3(lct->m_WorldPos.GetX(), lct->m_WorldPos.GetY(), lct->m_WorldPos.GetZ())
                                        : math::Vec3Static::Zero();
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
            winExplainSet(wp, 0, wp->logTexts[wp->logCursor].text.c_str(), "", "", -1);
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
            gfx::ModelAnim* anim = obj->m_AnimSet->m_Anims[0].get();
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
            gfx::ModelAnim* anim = win.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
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
        winLogStarStonePlace(wp, angle);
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
    typedef snd::fnd::StringFind<const wld::fld::item::ItemData> Table;
    const Table& table = wld::fld::data::g_ItemFind;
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

}  // namespace

// The important things the item menu does not list.
extern const char* g_HiddenKeyItems[19] = {
    "ITEM_KEY_HAMMER_LV1",   "ITEM_KEY_KAITEN_HAMMER", "ITEM_KEY_HAMMER_LV3",   "ITEM_KEY_BOOTS_LV1",
    "ITEM_KEY_BOOTS_LV2",    "ITEM_KEY_BELLOWS",       "ITEM_KEY_SHIP",         "ITEM_KEY_ROLL",
    "ITEM_KEY_SLIT",         "ITEM_KEY_PLANE",         "ITEM_KEY_TREASURE_MAP", "ITEM_KEY_DIAMOND_STAR",
    "ITEM_KEY_EMERALDSTAR",  "ITEM_KEY_GOLD_STAR",     "ITEM_KEY_RUBYSTAR",     "ITEM_KEY_SAPPHIRESTAR",
    "ITEM_KEY_GARNETSTAR",   "ITEM_KEY_CRYSTAL_STAR",  "ITEM_KEY_MAIL_RECIEVER",
};

namespace {

// Whether the item menu leaves the important thing called `name` out.
inline bool IsHiddenKeyItem(const std::string& name) {
    for (const char* hidden : g_HiddenKeyItems) {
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

inline s32 OpenItemUseWindow(const CounterDesc* desc) {
    CounterEntry* entries = g_CounterEntries;
    CounterEntry* entry = entries;
    s32 index = 0;
    if (g_CounterReady) {
        while (index < COUNTER_ENTRY_COUNT && (entry->flags & COUNTER_ENTRY_ACTIVE)) {
            index++;
            entry++;
        }
    }
    entry->flags = COUNTER_ENTRY_ACTIVE;
    entry->state = 0;
    entry->timer = 0;
    entry->desc = desc;
    entry->rect[0] = desc->rect[0];
    entry->rect[1] = desc->rect[1];
    entry->rect[2] = desc->rect[2];
    entry->rect[3] = desc->rect[3];
    entry->priority = 0;
    entry->param0 = nullptr;
    entry->param = 0;
    return index;
}

}  // namespace

static void itemUseDisp(WinMgrEntry* entry);
static void itemUseDisp2(WinMgrEntry* entry);

static const CounterDesc s_ItemUseDesc = {
    0, 0, 8, {-70, 150, 350, 264}, 0xfff0f0f0, nullptr, reinterpret_cast<void (*)(CounterEntry*)>(itemUseDisp),
};
static const CounterDesc s_ItemUseDesc2 = {
    2, 0, 8, {-280, 145, 200, 50}, 0xff0095ff, nullptr, reinterpret_cast<void (*)(CounterEntry*)>(itemUseDisp2),
};

// 0x71004b2da0
void winItemUseOpen(WinWork* wp) {
    OpenCounterEntry(wp->useWindows[0]);
    OpenCounterEntry(wp->useWindows[1]);
    // The use window is read from the manager anew after each store (no strict aliasing).
    Manager* manager = g_Manager;
    UseItem* use = manager->m_UseItem;
    use->m_Item = wp->useItem;
    use = manager->m_UseItem;
    use->m_WindowOffset = math::Vec3Static::Zero();
    if (use->m_Window.m_Model != nullptr) {
        use->m_Window.m_Model->m_Translate = vaddq_f32(use->m_Pos, use->m_WindowOffset._v);
    }
    g_Manager->m_UseItem->open(true);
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
    wp->itemState = CountHaveItems() > 0 ? WIN_ITEM_STATE_LIST : WIN_ITEM_STATE_TABS;
    wp->itemCursor[0] = wp->itemCursor[1] = 0;
    wp->itemTop[0] = wp->itemTop[1] = 0;

    if (!pouch::g_PouchData->checkItem("ITEM_KEY_MAIL_RECIEVER")) {
        pouch::g_PouchData->getItem("ITEM_KEY_MAIL_RECIEVER");
    }
    s32 mailCount = 0;
    for (s32 i = 0; i < pouch::MAIL_COUNT; i++) {
        if (!pouch::g_PouchData->mails[i].empty()) {
            mailCount++;
        }
    }
    wp->mailCount = mailCount;
    wp->mailScroll = 0;
    wp->mailSelect = 0;
    wp->mailSelected = 0;
    wp->mails.clear();
    wp->tab = WIN_MENU_ITEM;

    for (s32 i = 0; i < wp->mailCount; i++) {
        const std::string& name = pouch::g_PouchData->mails[wp->mailCount - 1 - i];
        s32 order = 0xff;
        for (s32 j = 0; j < pouch::MAIL_COUNT; j++) {
            if (pouch::g_PouchData->mails[j] == name) {
                order = j;
                break;
            }
        }
        WinMailEntry entry;
        entry.order = static_cast<u8>(order + 1);
        entry.name = name;
        wp->mails.push_back(std::move(entry));
    }

    wp->useItem = 0;
    winItemListRefresh(wp);
    wp->useWindows[0] = OpenItemUseWindow(&s_ItemUseDesc);
    wp->useWindows[1] = OpenItemUseWindow(&s_ItemUseDesc2);
    if (g_CounterEntries[wp->useWindows[0]].flags & COUNTER_ENTRY_ACTIVE) {
        g_CounterEntries[wp->useWindows[0]].priority = -200;
    }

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
    setTab("Lct_Btn_Item", "MainMenuItem_Btn01");
    setTab("Lct_Btn_KeyItem", "MainMenuItem_Btn02");
    setTab("Lct_Btn_Mail", "MainMenuItem_Btn03");

    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    menu.playPartAnim("Lct_Scroll_Item", "Scroll_L_Type_Item", 0, false, false, false);
    menu.playPartAnim("Lct_Scroll_KeyItem", "Scroll_L_Type_Item", 0, false, false, false);
    menu.playPartAnim("Lct_Scroll_Mail", "Scroll_L_Type_Mail", 0, false, false, false);
    winMailUnitsSet();

    s32 have = CountHaveItems();
    s32 limit = pouch::g_PouchData->checkItem("ITEM_KEY_POUCH") ? 20 : 15;
    s32 freeCount = 0;
    for (s32 i = 0; i < limit; i++) {
        if (pouch::g_PouchData->haveItems[i] == pouch::ITEM_NULL) {
            freeCount++;
        }
    }
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_00", "MainMenuItem_ItemNum01", have, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_00_Sdw", "MainMenuItem_ItemNum01", have, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_01", "MainMenuItem_ItemNum02", have + freeCount, 0);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_ItemNum_01_Sdw", "MainMenuItem_ItemNum02", have + freeCount, 0);

    if (!wp->mailOpenId.empty()) {
        wp->itemList = WIN_ITEM_LIST_MAIL;
        wp->itemState = 0xca;
        menu.playAnim("MainMenu_Item_Bg_KeyItem_In", 2, false, false, false);
        menu.playAnim("MainMenu_Item_Bg_Mail_In", 3, false, false, false);
        for (size_t i = 0; i < wp->mails.size(); i++) {
            if (wp->mails[i].name == wp->mailOpenId) {
                wp->mailSelect = static_cast<s32>(i);
            }
        }
        s32 idx = wp->mailSelect - wp->mailTop + 1;
        if (wp->mailCursor < WIN_MAIL_UNIT_COUNT) {
            g_WinModel.m_MailUnits[wp->mailCursor].playAnim("Btn_Select_Mail_Default", 4, false, false, false);
        }
        if (idx >= 0 && idx < WIN_MAIL_UNIT_COUNT) {
            g_WinModel.m_MailUnits[idx].playAnim("Btn_Select_Mail_Select", 4, false, false, false);
        }
        wp->mailCursor = idx;
        math::Vec3 mail01 = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Mail01", nullptr);
        math::Vec3 mail00 = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Mail00", nullptr);
        f32 rowStep = std::rint(mail01.get_y() - mail00.get_y());
        f32 rowOffset = static_cast<f32>(idx) * rowStep - rowStep;
        math::Vec3 cPos = g_WinModel.m_MailUnits[idx].getLocatorPos("Lct_C_", nullptr);
        f32 cx = cPos.get_x();
        f32 cy = mail00.get_y() + rowOffset;
        if (cx >= -1920.0f && cx <= 1920.0f && cy >= -1080.0f && cy <= 1080.0f) {
            wp->cursorX = cx;
            wp->cursorY = cy;
        }
        FadeInBehind(-25.0f);
    }
}

// 0x71004b5810
void winItemDisp(WinWork* wp, s32 list, f32 x, f32 y) {
    s32 count;
    switch (list) {
    case WIN_ITEM_LIST_ITEM:
        count = std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
        break;
    case WIN_ITEM_LIST_KEY:
        count = std::min<s32>(wp->keyCount, WIN_ITEM_UNIT_COUNT);
        break;
    case WIN_ITEM_LIST_MAIL:
        count = wp->mailCount;
        break;
    default:
        count = 0;
        break;
    }
    (void)x;
    s32 i = 0;
    for (; i < count; i++) {
        s32 id;
        if (list == WIN_ITEM_LIST_ITEM) {
            id = GetHaveItemId(i);
            (void)GetItemDataAt(id);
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
        math::Vec3 first;
        math::Vec3 second;
        math::Vec3 third;
        if (list == WIN_ITEM_LIST_ITEM) {
            first = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item00", nullptr);
            second = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item01", nullptr);
            third = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item02", nullptr);
        } else {
            first = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_KeyItem00", nullptr);
            second = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_KeyItem01", nullptr);
            third = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_KeyItem02", nullptr);
        }
        f32 rowHeight = first.get_y() - third.get_y();
        if (rowHeight > 0.0f) {
            wp->itemRowHeight = rowHeight;
            math::Vec3 pos(static_cast<f32>(i & 1) * (second.get_x() - first.get_x()),
                           scroll + rowHeight * static_cast<f32>(-row), 0.0f);
            winItemUnitSet(wp, list, pos, id, &g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM][i], "Txt_",
                           "MainMenuItem_Name", true);
        }
    }
    // The units past the last item are emptied.
    for (; i < WIN_ITEM_UNIT_COUNT; i++) {
        winItemUnitSet(wp, list, math::Vec3(), 0, &g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM][i], "Txt_",
                       "MainMenuItem_Name", true);
    }
}

namespace {

const char* const s_LugBook1Messages[] = {
    "msg_luigi_book1_txt1", "msg_luigi_book1_txt2", "msg_luigi_book1_txt3",  "msg_luigi_book1_txt4",
    "msg_luigi_book1_txt5", "msg_luigi_book1_txt6", "msg_luigi_book1_txt7",  "msg_luigi_book1_txt8",
    "msg_luigi_book1_txt9", "msg_luigi_book1_txt10", "msg_luigi_book1_txt11", "msg_luigi_book1_txt12",
    nullptr,
};

const char* const s_LugBook2Messages[] = {
    "msg_luigi_book2_txt1", "msg_luigi_book2_txt2", "msg_luigi_book2_txt3",  "msg_luigi_book2_txt4",
    "msg_luigi_book2_txt5", "msg_luigi_book2_txt6", "msg_luigi_book2_txt7",  "msg_luigi_book2_txt8",
    "msg_luigi_book2_txt9", "msg_luigi_book2_txt10", "msg_luigi_book2_txt11", "msg_luigi_book2_txt12",
    nullptr,
};

const char* const s_LugBook3Messages[] = {
    "msg_luigi_book3_txt1", "msg_luigi_book3_txt2", "msg_luigi_book3_txt3",  "msg_luigi_book3_txt4",
    "msg_luigi_book3_txt5", "msg_luigi_book3_txt6", "msg_luigi_book3_txt7",  "msg_luigi_book3_txt8",
    "msg_luigi_book3_txt9", "msg_luigi_book3_txt10", "msg_luigi_book3_txt11", "msg_luigi_book3_txt12",
    nullptr,
};

const char* const s_LugBook4Messages[] = {
    "msg_luigi_book4_txt1", "msg_luigi_book4_txt2", "msg_luigi_book4_txt3",  "msg_luigi_book4_txt4",
    "msg_luigi_book4_txt5", "msg_luigi_book4_txt6", "msg_luigi_book4_txt7",  "msg_luigi_book4_txt8",
    "msg_luigi_book4_txt9", "msg_luigi_book4_txt10", "msg_luigi_book4_txt11", "msg_luigi_book4_txt12",
    nullptr,
};

const char* const s_LugBook5Messages[] = {
    "msg_luigi_book5_txt1", "msg_luigi_book5_txt2", "msg_luigi_book5_txt3",  "msg_luigi_book5_txt4",
    "msg_luigi_book5_txt5", "msg_luigi_book5_txt6", "msg_luigi_book5_txt7",  "msg_luigi_book5_txt8",
    "msg_luigi_book5_txt9", "msg_luigi_book5_txt10", "msg_luigi_book5_txt11", "msg_luigi_book5_txt12",
    nullptr,
};

const char* const* const s_LugBookMessages[5] = {
    s_LugBook1Messages, s_LugBook2Messages, s_LugBook3Messages, s_LugBook4Messages, s_LugBook5Messages,
};

// FAKE: always_inline (docs/FAKES.md): main keeps these winItemMain helpers inlined even across
// cold switch paths where clang -O3 would otherwise outline them.
// Opens `id` in the pouch, recounts unread mail and updates the mail tab's badge.
__attribute__((always_inline)) inline void OpenMailAndUpdateUnread(WinWork* wp, const std::string& id) {
    pouch::g_PouchData->openMail(id);
    s32 unread = 0;
    for (s32 i = 0; i < wp->mailCount; i++) {
        if (pouch::g_PouchData->getMailState(wp->mails[i].name) == pouch::MAIL_RECEIVED) {
            unread++;
        }
    }
    g_WinModel.m_Menus[WIN_MENU_ITEM].playAnim(
        unread != 0 ? "MainMenu_Item_Mail_New_On" : "MainMenu_Item_Mail_New_Off", 5, false, false, false);
    winMenuSetText(wp, WIN_MENU_ITEM, "Txt_Num_New", "MainMenuItem_Btn03_Unread", unread, 0);
    pouch::g_Switch->setGswf("GSWF_EVT_FIRST_MAIL_OPEN", true);
}

// Sets the cursor finger target if moved and valid, clamping off-screen values.
__attribute__((always_inline)) inline void SetItemMenuCursorPos(WinWork* wp, f32 x, f32 y) {
    if (wp->cursorX != x || wp->cursorY != y) {
        if (__builtin_isnan(x) || __builtin_isnan(y)) {
            return;
        }
        if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
            x = std::fmax(std::min(x, 1920.0f), -1920.0f);
            // Main (and winLogStoneCenterSet) clamps y against x here.
            y = std::fmax(std::min(x, 1080.0f), -1080.0f);
        }
        wp->cursorX = x;
        wp->cursorY = y;
    }
}

// Holds channel `channel` of `layer` at `frame` with zero playback speed.
__attribute__((always_inline)) inline void HoldBookAnimFrame(Layer* layer, s32 channel, f32 frame) {
    if (!layer->m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get()) {
            anim->m_Speed = 0.0f;
        }
        layer->setAnimFrame(channel, frame);
    }
}

// Displays spread `page` of the currently open Luigi book and sets the closing indicator.
__attribute__((always_inline)) inline void SetLugBookPage(WinWork* wp, s32 page) {
    const char* const* msgs = s_LugBookMessages[wp->lugBook];
    Layer& book = g_WinModel.m_LugBook;
    book.setText("Txt_Body_L", msgs[page * 2], nullptr, -340.0f, 0.0f);
    book.setText("Txt_Body_R", msgs[page * 2 + 1], nullptr, -340.0f, 0.0f);
    book.setText("Txt_Page_L_Num", "Wdw_LUGbook_Page", page * 2 + 1, 0, 0, 0, 0);
    book.setText("Txt_Page_R_Num", "Wdw_LUGbook_Page", page * 2 + 2, 0, 0, 0, 0);
    book.playAnim("Wdw_LUGbook_Page", 1, false, false, false);
    HoldBookAnimFrame(&book, 1, static_cast<f32>(page));
    book.playAnim(page == wp->lugBookPages - 1 ? "Wdw_LUGbook_Closing_On" : "Wdw_LUGbook_Closing_Off", 2, false,
                  false, false);
}

// Whether channel `channel` of `layer`'s own model has ended (or there is none).
__attribute__((always_inline)) inline bool IsItemAnimEnd(Layer* layer, s32 channel) {
    if (layer->m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    if (anim == nullptr) {
        return true;
    }
    return anim->isEnd();
}

// World position of locator `name` on `layer`, or ConstantZero if absent.
__attribute__((always_inline)) inline const nn::util::Vector3f& FindLocatorWorldPos(Layer& layer, const char* name) {
    gfx::lct::Locator* locator = layer.findLocator(name);
    return locator == nullptr ? nn::util::Vector3f::ConstantZero
                              : reinterpret_cast<const nn::util::Vector3f&>(locator->m_WorldPos);
}

}  // namespace

// 0x71004b3070
s32 winItemMain(WinWork* wp) {
    winItemScrollUpdate(wp, wp->itemList == WIN_ITEM_LIST_ITEM, wp->itemList == WIN_ITEM_LIST_KEY,
                        wp->itemList == WIN_ITEM_LIST_MAIL);
    switch (wp->itemState) {
    case WIN_ITEM_STATE_TABS: {
        u32 trigger = wp->trigger;
        if ((trigger & WIN_KEY_B) != 0) {
            return -2;
        }
        if ((trigger & 0x5000) != 0) {
            return -1;
        }
        if ((trigger & 0xa000) != 0) {
            return 1;
        }
        if ((trigger & WIN_KEY_PAD_LEFT) != 0) {
            return -2;
        }
        s32 list = wp->itemList;
        u32 stick = wp->stickRepeat;
        if ((stick & WIN_KEY_STICK_DOWN) != 0) {
            s32 next = list + (static_cast<s32>(list < WIN_ITEM_LIST_MAIL) |
                               static_cast<s32>((wp->repeat & WIN_KEY_STICK_DOWN) != 0));
            if (wp->mailCount == 0) {
                if (next >= WIN_ITEM_LIST_MAIL) {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_UpStop");
                    next = WIN_ITEM_LIST_ITEM;
                } else if (next < 0) {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_Down");
                } else {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_DownStop");
                }
            } else {
                if (next >= 3) {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_UpStop");
                    next = WIN_ITEM_LIST_ITEM;
                } else if (next == WIN_ITEM_LIST_MAIL) {
                    winItemSlideSe(WIN_ITEM_LIST_MAIL, list, "SE_SYS_Menu_Item_Slide_DownStop");
                } else {
                    winItemSlideSe(next, list, "SE_SYS_Menu_Item_Slide_Down");
                }
            }
            wp->itemList = next;
        } else if ((stick & WIN_KEY_STICK_UP) != 0) {
            s32 next = list - (static_cast<s32>(list > WIN_ITEM_LIST_ITEM) |
                               static_cast<s32>((wp->repeat & WIN_KEY_STICK_UP) != 0));
            if (next < 0) {
                next = wp->mailCount != 0 ? WIN_ITEM_LIST_MAIL : WIN_ITEM_LIST_KEY;
                winItemSlideStopSe(next, list, "SE_SYS_Menu_Item_Slide_DownStop");
            } else if (next == 0) {
                winItemSlideStopSe(0, list, "SE_SYS_Menu_Item_Slide_UpStop");
            } else {
                winItemSlideStopSe(next, list, "SE_SYS_Menu_Item_Slide_Up");
            }
            wp->itemList = next;
        } else if ((wp->repeat & WIN_KEY_STICK_RIGHT) != 0) {
            if (winItemListCount(wp, list) != 0) {
                if (wp->itemList == WIN_ITEM_LIST_MAIL) {
                    wp->itemState = WIN_ITEM_STATE_MAIL;
                    winMailUnitSelect(wp, wp->mailSelect - wp->mailTop + 1);
                } else {
                    winItemCursorMove(wp, -1, wp->itemCursor[wp->itemList]);
                    wp->itemState = WIN_ITEM_STATE_LIST;
                }
                winItemCursorSe(wp->itemList);
            }
            break;
        } else if ((trigger & WIN_KEY_X) != 0) {
            winSortEntry(wp, list == WIN_ITEM_LIST_MAIL ? 7 : (list == WIN_ITEM_LIST_KEY ? 1 : 0), -310.0f, 150.0f);
            wp->sortReturnState = wp->itemState;
            wp->itemState = WIN_ITEM_STATE_SORT;
            goto update_tabs;
        } else {
            goto update_tabs;
        }

        winItemScrollUpdate(wp, wp->itemList == WIN_ITEM_LIST_ITEM, wp->itemList == WIN_ITEM_LIST_KEY,
                            wp->itemList == WIN_ITEM_LIST_MAIL);
    update_tabs:
        s32 nextList = wp->itemList;
        if (list != nextList) {
            Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
            switch (nextList) {
            case WIN_ITEM_LIST_ITEM:
                menu.playAnim(list == WIN_ITEM_LIST_KEY ? "MainMenu_Item_Select_KtoI" : "MainMenu_Item_Select_MtoI",
                              1, false, false, false);
                menu.playAnim("MainMenu_Item_Bg_KeyItem_Out", 2, false, false, false);
                menu.playAnim(list == WIN_ITEM_LIST_KEY ? "MainMenu_Item_Bg_Mail_Hide" : "MainMenu_Item_Bg_Mail_Out",
                              3, false, false, false);
                break;
            case WIN_ITEM_LIST_KEY:
                menu.playAnim(list == WIN_ITEM_LIST_ITEM ? "MainMenu_Item_Select_ItoK" : "MainMenu_Item_Select_MtoK",
                              1, false, false, false);
                if (list == WIN_ITEM_LIST_ITEM) {
                    menu.playAnim("MainMenu_Item_Bg_KeyItem_In", 2, false, false, false);
                    menu.playAnim("MainMenu_Item_Bg_Mail_Hide", 3, false, false, false);
                } else {
                    menu.playAnim("MainMenu_Item_Bg_Mail_Out", 3, false, false, false);
                }
                break;
            case WIN_ITEM_LIST_MAIL:
                menu.playAnim(list == WIN_ITEM_LIST_ITEM ? "MainMenu_Item_Select_ItoM" : "MainMenu_Item_Select_KtoM",
                              1, false, false, false);
                if (list == WIN_ITEM_LIST_ITEM) {
                    menu.playAnim("MainMenu_Item_Sub_KeyItem_In", 2, false, false, false);
                }
                menu.playAnim("MainMenu_Item_Bg_Mail_In", 3, false, false, false);
                winMailUnitsUpdate(wp, wp->mailTop);
                break;
            }
            winLogStoneCenterSet(wp, winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_C_Category", nullptr));
            std::string label = "";
            switch (wp->itemList) {
            case WIN_ITEM_LIST_ITEM:
                label = "msg_menu_mochi_item";
                break;
            case WIN_ITEM_LIST_KEY:
                label = "msg_menu_mochi_daiji";
                break;
            case WIN_ITEM_LIST_MAIL:
                label = "msg_mail_receiver";
                break;
            }
            winExplainSet(wp, 0, label.c_str(), "", "", -1);
        }
        break;
    }
    case WIN_ITEM_STATE_LIST: {
        s32 count = 0;
        switch (wp->itemList) {
        case WIN_ITEM_LIST_ITEM:
            count = std::min(CountHaveItems(), WIN_ITEM_UNIT_COUNT);
            break;
        case WIN_ITEM_LIST_KEY:
            count = std::min<s32>(wp->keyCount, WIN_ITEM_UNIT_COUNT);
            break;
        case WIN_ITEM_LIST_MAIL:
            count = wp->mailCount;
            break;
        }
        s32 list = wp->itemList;
        if (g_WinWork.sheets[WIN_MENU_MARIO].timer == 100) {
            u32 stick = wp->stickRepeat;
            u32 trigger = wp->trigger;
            if ((stick & WIN_KEY_STICK_LEFT) != 0 && (wp->itemCursor[list] & 1) == 0) {
                winItemCursorMove(wp, wp->itemCursor[list], -1);
                wp->itemState = WIN_ITEM_STATE_TABS;
                winItemCursorOutSe();
                break;
            }
            if ((trigger & WIN_KEY_A) != 0) {
                if (list == WIN_ITEM_LIST_ITEM) {
                    s32 itemId = winItemGetId(wp->itemCursor[WIN_ITEM_LIST_ITEM]);
                    if (wld::fld::data::GetItemData(itemId)->statField) {
                        wp->useItem = itemId;
                        wp->itemState = 300;
                        wp->useItemParam = 0;
                        wp->useItemSlot = wp->itemCursor[WIN_ITEM_LIST_ITEM];
                        winItemPush(wp, wp->itemCursor[WIN_ITEM_LIST_ITEM], true);
                        snd::se::Play("", "SE_SYS_Menu_Item_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
                        winItemUseOpen(wp);
                    } else {
                        winItemPush(wp, wp->itemCursor[WIN_ITEM_LIST_ITEM], false);
                        snd::se::Play("", "SE_SYS_Menu_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                } else if (list == WIN_ITEM_LIST_KEY) {
                    s32 itemId = wp->keyIds[wp->itemCursor[WIN_ITEM_LIST_KEY]];
                    if (itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK1")) ||
                        itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK2")) ||
                        itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK3")) ||
                        itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK4")) ||
                        itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK5"))) {
                        wp->itemState = 100;
                        g_WinWork.flags |= WIN_CLOSING;
                        wp->lugBook = itemId - static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK1"));
                        const char* const* msgs = s_LugBookMessages[wp->lugBook];
                        wp->lugBookPages = 0;
                        wp->lugBookPage = 0;
                        while (msgs[wp->lugBookPages] != nullptr) {
                            wp->lugBookPages++;
                        }
                        wp->lugBookPages /= 2;
                        winItemPush(wp, wp->itemCursor[WIN_ITEM_LIST_KEY], true);
                        winLugBookOpen();
                        Layer& book = g_WinModel.m_LugBook;
                        s32 page = wp->lugBookPage;
                        book.setText("Txt_Body_L", msgs[page * 2], nullptr, -340.0f, 0.0f);
                        book.setText("Txt_Body_R", msgs[page * 2 + 1], nullptr, -340.0f, 0.0f);
                        book.setText("Txt_Page_L_Num", "Wdw_LUGbook_Page", page * 2 + 1, 0, 0, 0, 0);
                        book.setText("Txt_Page_R_Num", "Wdw_LUGbook_Page", page * 2 + 2, 0, 0, 0, 0);
                        book.setText("Txt_Closing",
                                     itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_LUIGI__BOOK5"))
                                         ? "Wdw_LUGbook_End"
                                         : "Wdw_LUGbook_Continue");
                        book.playAnim("Wdw_LUGbook_Type", 0, false, false, false);
                        HoldBookAnimFrame(&book, 0, static_cast<f32>(wp->lugBook));
                        book.playAnim("Wdw_LUGbook_Page", 1, false, false, false);
                        HoldBookAnimFrame(&book, 1, static_cast<f32>(wp->lugBookPage));
                        book.playAnim("Wdw_LUGbook_Closing_Off", 2, false, false, false);
                        snd::se::Play("", "SE_SYS_Menu_Book_Open", snd::Fade(0.0f), 0.0f, 1.0f);
                    } else if (itemId == static_cast<s32>(wld::fld::data::GetItemIndex("ITEM_KEY_GHOST_DIARY"))) {
                        wp->useItem = itemId;
                        snd::se::Play("", "SE_SYS_Menu_Decide_Small", snd::Fade(0.0f), 0.0f, 1.0f);
                        return -2;
                    }
                }
            } else if ((stick & (WIN_KEY_STICK_LEFT | WIN_KEY_STICK_RIGHT)) != 0) {
                u32 repeat = wp->repeat;
                s32 prev = wp->itemCursor[list];
                s32 next;
                if ((prev & 1) == 0) {
                    if (prev < -1 || prev + 1 >= count) {
                        goto list_ng;
                    }
                    next = prev + 1;
                    wp->itemCursor[list] = next;
                    goto list_move;
                } else if (prev >= 1 && prev <= count) {
                    next = prev - 1;
                    wp->itemCursor[list] = next;
                    if ((stick & WIN_KEY_STICK_RIGHT) == 0 || (repeat & WIN_KEY_STICK_RIGHT) != 0) {
                    list_move:
                        winItemCursorMove(wp, prev, next);
                        snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
                        goto list_done;
                    }
                    wp->itemCursor[list] = prev;
                }
            list_ng:
                if ((repeat & (WIN_KEY_STICK_LEFT | WIN_KEY_STICK_RIGHT)) != 0) {
                    snd::se::Play("", "SE_SYS_Menu_Cursor_S_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            list_done:;
            } else if ((stick & WIN_KEY_STICK_UP) != 0) {
                s32 prev = wp->itemCursor[list];
                s32 next = prev - 2;
                if (next >= 0 && next < count) {
                    wp->itemCursor[list] = next;
                } else if ((wp->repeat & WIN_KEY_STICK_UP) != 0 && count >= 2) {
                    if (prev == 0) {
                        next = ((count - 1) & 1) != 0 ? count - 2 : count - 1;
                    } else {
                        next = ((count - 1) & 1) != 0 ? count - 1 : count - 2;
                    }
                    wp->itemCursor[list] = next;
                } else {
                    next = prev;
                }
                s32 row = next / 2;
                if (row < wp->itemTop[list]) {
                    wp->itemTop[list] = row;
                }
                if (row > wp->itemTop[list] + 7) {
                    wp->itemTop[list] = row - 7;
                }
                if (prev != next) {
                    winItemCursorMove(wp, prev, next);
                    snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else if ((stick & WIN_KEY_STICK_DOWN) != 0) {
                s32 prev = wp->itemCursor[list];
                s32 next = prev + 2;
                if (next >= 0 && next < count) {
                    wp->itemCursor[list] = next;
                } else if ((wp->repeat & WIN_KEY_STICK_DOWN) != 0) {
                    next = prev & 1;
                    wp->itemCursor[list] = next;
                } else {
                    next = prev;
                }
                s32 row = next / 2;
                if (row < wp->itemTop[list]) {
                    wp->itemTop[list] = row;
                }
                if (row > wp->itemTop[list] + 7) {
                    wp->itemTop[list] = row - 7;
                }
                if (prev != next) {
                    winItemCursorMove(wp, prev, next);
                    snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else if ((trigger & WIN_KEY_X) != 0) {
                winSortEntry(wp, list == WIN_ITEM_LIST_MAIL ? 7 : (list == WIN_ITEM_LIST_KEY ? 1 : 0), -310.0f,
                             150.0f);
                wp->sortReturnState = wp->itemState;
                wp->itemState = WIN_ITEM_STATE_SORT;
            } else if ((trigger & 0x201) != 0) {
                return -2;
            } else if ((trigger & 0x5000) != 0) {
                return -1;
            } else if ((trigger & 0xa000) != 0) {
                return 1;
            }
        }
        wp->itemScrollTo[list] = wp->itemRowHeight * static_cast<f32>(wp->itemTop[list]);
        {
            f32 cx = FindLocatorWorldPos(g_WinModel.m_ItemUnits[list][wp->itemCursor[list]], "Lct_C_").GetX();
            math::Vec3 item00 = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item00", nullptr);
            math::Vec3 item02 = winGetLocatorPos(wp, WIN_MENU_ITEM, "Lct_Item02", nullptr);
            f32 cy = wp->itemScrollTo[list] +
                     (item00.get_y() + (item02.get_y() - item00.get_y()) * static_cast<f32>(wp->itemCursor[list] / 2));
            SetItemMenuCursorPos(wp, cx, cy);
        }
        s32 itemId = -1;
        if (wp->itemList == WIN_ITEM_LIST_ITEM) {
            itemId = GetHaveItemId(wp->itemCursor[WIN_ITEM_LIST_ITEM]);
        } else if (wp->itemList == WIN_ITEM_LIST_KEY) {
            itemId = wp->keyIds[wp->itemCursor[WIN_ITEM_LIST_KEY]];
        }
        if (itemId >= 0) {
            winExplainSet(wp, itemId, GetItemDataAt(itemId)->monosiriLabel, "", "", -1);
        }
        break;
    }
    case 100:
        if (IsItemAnimEnd(&g_WinModel.m_ItemWindow, 0)) {
            wp->itemState = 101;
        }
        break;
    case 101:
        if ((wp->trigger & WIN_KEY_B) != 0) {
            wp->itemState = 102;
            snd::se::Play("", "SE_SYS_Menu_Book_Close", snd::Fade(0.0f), 0.0f, 1.0f);
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            if (!g_WinModel.m_Fade.m_Parts.empty()) {
                g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
            }
        } else if ((wp->trigger & WIN_KEY_PAD_LEFT) != 0) {
            g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
            wp->itemWindowOpen = true;
            if (!g_WinModel.m_Fade.m_Parts.empty()) {
                g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
            }
            return -2;
        } else {
            s32 page = wp->lugBookPage;
            s32 pages = wp->lugBookPages;
            s32 nextPage = page;
            if ((wp->stickRepeat & WIN_KEY_STICK_LEFT) != 0) {
                nextPage = page - 1;
                if (nextPage < 0) {
                    if ((wp->repeat & WIN_KEY_STICK_LEFT) != 0) {
                        snd::se::Play("", "SE_SYS_Menu_Book_Page_Next_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    nextPage = 0;
                }
            } else if ((wp->stickRepeat & WIN_KEY_STICK_RIGHT) != 0) {
                nextPage = page + 1;
                if (nextPage >= pages) {
                    if ((wp->repeat & WIN_KEY_STICK_RIGHT) != 0) {
                        snd::se::Play("", "SE_SYS_Menu_Book_Page_Next_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    nextPage = pages - 1;
                }
            }
            if (nextPage != page) {
                snd::se::Play("", "SE_SYS_Menu_Book_Page_Next", snd::Fade(0.0f), 0.0f, 1.0f);
                SetLugBookPage(wp, nextPage);
                wp->lugBookPage = nextPage;
            }
        }
        break;
    case 102:
        if (IsItemAnimEnd(&g_WinModel.m_ItemWindow, 0)) {
            g_WinWork.flags &= ~WIN_CLOSING;
            wp->itemState = WIN_ITEM_STATE_LIST;
        }
        break;
    case WIN_ITEM_STATE_MAIL: {
        s32 select = wp->mailSelect;
        u32 trigger = wp->trigger;
        u32 stick = wp->stickRepeat;
        if ((trigger & WIN_KEY_A) != 0) {
            if (pouch::g_PouchData->getMailState(wp->mails[select].name) == pouch::MAIL_RECEIVED) {
                OpenMailAndUpdateUnread(wp, wp->mails[wp->mailSelect].name);
            }
            snd::se::Play("", "SE_SYS_Menu_Mail_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            const wld::fld::data::UIMailData* mail = FindMailData(wp->mails[wp->mailSelect].name.c_str());
            wp->itemState = 201;
            winMailOpen(wp, mail, wp->mailCursor, wp->mailTop, wp->mailSelect);
            wp->mailOpenScroll = wp->mailOpenScrollTo = 0.0f;
            wp->mailOpenScrollMax = winMailScrollMax(wp, mail);
            g_WinWork.flags |= WIN_CLOSING;
        } else if ((stick & WIN_KEY_STICK_LEFT) != 0) {
            wp->itemState = WIN_ITEM_STATE_TABS;
            PlayMenuSe("SE_SYS_Menu_Item_Cursor_Out");
            winMailUnitSelect(wp, -1);
        } else if ((stick & WIN_KEY_STICK_UP) != 0) {
            if ((wp->repeat & WIN_KEY_STICK_UP) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
            }
            if (wp->mailSelect != 0) {
                wp->mailSelect--;
            } else if ((wp->repeat & WIN_KEY_STICK_UP) != 0) {
                wp->mailSelect = wp->mailCount - 1;
            }
        } else if ((stick & WIN_KEY_STICK_DOWN) != 0) {
            if ((wp->repeat & WIN_KEY_STICK_DOWN) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
            }
            if (wp->mailSelect != wp->mailCount - 1) {
                wp->mailSelect++;
            } else if ((wp->repeat & WIN_KEY_STICK_DOWN) != 0) {
                wp->mailSelect = 0;
            }
        } else if ((stick & 0x20) != 0) {
            bool advance = true;
            if ((wp->repeat & 0x20) != 0) {
                pouch::g_PouchData->lookMail(wp->mails[select].name);
                winMailStatesUpdate(wp, wp->mailCursor);
                if (wp->mailSelect == wp->mailCount - 1) {
                    wp->mailSelect = 0;
                    advance = false;
                }
            } else if (select == wp->mailCount - 1) {
                advance = false;
            }
            if (advance) {
                wp->mailSelect += 5;
                if (wp->mailSelect >= wp->mailCount) {
                    wp->mailSelect = wp->mailCount - 1;
                }
            }
        } else if ((trigger & WIN_KEY_X) != 0) {
            pouch::g_PouchData->lookMail(wp->mails[select].name);
            winMailStatesUpdate(wp, wp->mailCursor);
            winSortEntry(wp, 7, -310.0f, 150.0f);
            wp->sortReturnState = wp->itemState;
            wp->itemState = WIN_ITEM_STATE_SORT;
            winMailUnitSelect(wp, -1);
        } else if ((trigger & 0x201) != 0) {
            pouch::g_PouchData->lookMail(wp->mails[select].name);
            return -2;
        } else if ((trigger & 0x5000) != 0) {
            pouch::g_PouchData->lookMail(wp->mails[select].name);
            winMailStatesUpdate(wp, wp->mailCursor);
            return -1;
        } else if ((trigger & 0xa000) != 0) {
            pouch::g_PouchData->lookMail(wp->mails[select].name);
            winMailStatesUpdate(wp, wp->mailCursor);
            return 1;
        }
        if (wp->mailSelect != select) {
            snd::se::Play("", "SE_SYS_Menu_Mail_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
            s32 diff = wp->mailSelect - wp->mailCursor;
            winMailUnitSelect(wp, std::abs(wp->mailCursor - wp->mailTop) > 1 ? -1 : diff + 1);
        }
        if (wp->mailSelect < wp->mailTop) {
            wp->mailTop = std::min(wp->mailTop - 1, wp->mailSelect);
        } else if (wp->mailSelect > wp->mailTop + 5) {
            wp->mailTop = (wp->mailSelect > wp->mailTop + 6 ? wp->mailSelect : wp->mailTop + 6) - 5;
        }
        s32 unitIdx = wp->mailSelect - wp->mailTop + 1;
        Layer& itemMenu = g_WinModel.m_Menus[WIN_MENU_ITEM];
        f32 step = std::round(FindLocatorWorldPos(itemMenu, "Lct_Mail01").GetY() -
                              FindLocatorWorldPos(itemMenu, "Lct_Mail00").GetY());
        f32 y = step * static_cast<f32>(unitIdx) - step + FindLocatorWorldPos(itemMenu, "Lct_Mail00").GetY();
        f32 x = FindLocatorWorldPos(g_WinModel.m_MailUnits[unitIdx], "Lct_C_").GetX();
        SetItemMenuCursorPos(wp, x, y);
        if (wp->itemState == WIN_ITEM_STATE_MAIL) {
            g_WinWork.flags &= ~WIN_CLOSING;
        }
        winExplainSet(wp, 0, "msg_mail_receiver", "", "", -1);
        break;
    }
    case 201: {
        f32 prevScroll = wp->mailOpenScroll;
        if (IsItemAnimEnd(&g_WinModel.m_ItemWindow, 0)) {
            if ((wp->stickHold & 0x110000) != 0) {
                wp->mailOpenScrollTo -= 35.0f;
                if (wp->mailOpenScrollTo < 0.0f) {
                    wp->mailOpenScrollTo = 0.0f;
                }
            } else if ((wp->stickHold & 0x220000) != 0) {
                wp->mailOpenScrollTo += 35.0f;
                if (wp->mailOpenScrollTo > wp->mailOpenScrollMax) {
                    wp->mailOpenScrollTo = wp->mailOpenScrollMax;
                }
            } else if ((wp->trigger & WIN_KEY_B) != 0) {
                snd::se::Play("", "SE_SYS_Menu_Mail_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
                wp->itemState = 210;
                wp->mailSaveCursorX = wp->cursorX;
                wp->mailSaveCursorY = wp->cursorY;
                winMailClose(wp);
                if (wp->mailVoice.isValid()) {
                    snd::se::Stop(wp->mailVoice, snd::Fade(0.0f));
                }
                return 0;
            } else if ((wp->trigger & WIN_KEY_PAD_LEFT) != 0) {
                wp->mailSaveCursorX = wp->cursorX;
                wp->mailSaveCursorY = wp->cursorY;
                winMailClose(wp);
                if (wp->mailVoice.isValid()) {
                    snd::se::Stop(wp->mailVoice, snd::Fade(0.0f));
                }
                return -2;
            }
        }
        wp->mailOpenScroll = prevScroll + (wp->mailOpenScrollTo - prevScroll) * 0.6f;
        const wld::fld::data::UIMailData* mail = FindMailData(wp->mails[wp->mailSelect].name.c_str());
        winMailScroll(wp, mail, wp->mailOpenScroll);
        if (std::fabs(wp->mailOpenScroll - prevScroll) < 21.0f) {
            wp->mailOpenScroll = wp->mailOpenScrollTo;
            if (wp->mailVoice.isValid()) {
                snd::se::Stop(wp->mailVoice, snd::Fade(0.0f));
            }
        } else if (!wp->mailVoice.isValid()) {
            wp->mailVoice = snd::se::Play("", "SE_SYS_Menu_Mail_Scroll_lp", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        break;
    }
    case 202:
        if (IsItemAnimEnd(&g_WinModel.m_Common, 0) && !wp->mailOpenId.empty()) {
            wp->itemState = 201;
            OpenMailAndUpdateUnread(wp, wp->mailOpenId);
            snd::se::Play("", "SE_SYS_Menu_Mail_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
            const wld::fld::data::UIMailData* mail = FindMailData(wp->mailOpenId.c_str());
            winMailOpen(wp, mail, wp->mailCursor, wp->mailTop, wp->mailSelect);
            wp->mailOpenScroll = wp->mailOpenScrollTo = 0.0f;
            wp->mailOpenScrollMax = winMailScrollMax(wp, mail);
            wp->mailOpenId.clear();
        }
        break;
    case 210:
        if (IsItemAnimEnd(&g_WinModel.m_ItemWindow, 0)) {
            wp->itemState = WIN_ITEM_STATE_MAIL;
        }
        break;
    case 300: {
        UseItem* use = g_Manager->m_UseItem;
        if (use->m_Busy == 0) {
            switch (use->m_Result) {
            case 2:
                wp->itemState = WIN_ITEM_STATE_LIST;
                wp->useItem = 0;
                winItemUseClose(wp);
                break;
            case 3:
                wp->useItem = 0;
                winItemUseClose(wp);
                return -2;
            case 1: {
                pouch::g_PouchData->removeItemIndex(
                    std::string(pouch::g_PouchData->haveItems[wp->useItemSlot]).c_str(), wp->useItemSlot);
                wp->useItem = 0;
                s32 count = winItemListCount(wp, wp->itemList);
                if (count == 0) {
                    wp->itemState = WIN_ITEM_STATE_TABS;
                } else {
                    wp->itemState = WIN_ITEM_STATE_LIST;
                    if (wp->itemCursor[WIN_ITEM_LIST_ITEM] >= count) {
                        wp->itemCursor[WIN_ITEM_LIST_ITEM] = count - 1;
                    }
                }
                winItemButtonsUpdate(wp, wp->itemList);
                if (count > 0) {
                    winItemCursorMove(wp, -1, wp->itemCursor[WIN_ITEM_LIST_ITEM]);
                }
                winItemNumUpdate(wp);
                winItemUseClose(wp);
                wp->itemTop[WIN_ITEM_LIST_ITEM] = std::max(wp->itemCursor[WIN_ITEM_LIST_ITEM] / 2 - 7, 0);
                break;
            }
            }
        }
        break;
    }
    case WIN_ITEM_STATE_SORT:
        if (!winSortCheck(wp)) {
            wp->itemState = wp->sortReturnState;
            if (wp->itemList == WIN_ITEM_LIST_MAIL && wp->mailCursor == wp->mailTop) {
                winMailUnitSelect(wp, wp->mailSelect - wp->mailCursor + 1);
            }
        }
        if ((wp->trigger & WIN_KEY_PAD_LEFT) != 0) {
            winSortClose();
            return -2;
        }
        break;
    }
    winItemWindowClose(wp, false);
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
const s32 WIN_BADGE_STATE_WINDOW_OUT = 2010;

// 0x71004b83c0
s32 winBadgeListMain(WinWork* wp, bool list) {
    s32 index = list ? 1 : 0;
    s32 count = list ? wp->badgeEntryCount : CountHaveBadges();
    if (wp->sheets[WIN_MENU_BADGE].timer == 100 && g_WinModel.m_Menus[WIN_MENU_BADGE].isPartAnimEnd(nullptr, 0)) {
        if (count > 0) {
            g_WinWork.flags &= ~WIN_CLOSING;
            u32 trigger = wp->trigger;
            if ((trigger & WIN_KEY_A) != 0) {
                if (!list) {
                    s32 cursor = wp->badgeCursor[0];
                    s32 id = GetItemIndex(std::string(pouch::g_PouchData->haveBadges[cursor]).c_str());
                    pouch::g_PouchData->newBadge[cursor] = false;
                    if (pouch::g_PouchData->equipBadges[cursor] == "ITEM_NULL") {
                        if (pouch::g_PouchData->unallocatedBp < GetItemDataAt(id)->needBp) {
                            PlayMenuSe("SE_SYS_Menu_NG");
                        } else {
                            winBadgeOnSe();
                            pouch::g_PouchData->equipBadgeIndex(cursor);
                        }
                    } else {
                        winBadgeOffSe();
                        pouch::g_PouchData->unequipBadgeIndex(cursor);
                    }
                    pouch::g_PouchData->reviseMarioParam();
                    pouch::g_PouchData->revisePartyParam();
                    RefreshBadgeEntries(wp);
                    s32 haveCount = CountHaveBadges();
                    s32 first = static_cast<s32>((wp->badgeScroll[0] - 36.0f) / 72.0f);
                    s32 last = std::min(haveCount, first + 10);
                    for (s32 i = first; i < last; i++) {
                        bool disabled = winBadgeIsDisabled(wp, false, i);
                        g_WinModel.m_BadgeUnits[i % WIN_BADGE_UNIT_COUNT].playAnim(
                            disabled ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default", 0, false, false,
                            false);
                    }
                    s32 cur = wp->badgeCursor[0];
                    bool curDisabled = winBadgeIsDisabled(wp, false, cur);
                    g_WinModel.m_BadgeUnits[cur % WIN_BADGE_UNIT_COUNT].playAnim(
                        curDisabled ? "Btn_Select_Badge_DisablePush" : "Btn_Select_Badge_Push", 0, true, false, false);
                    if (curDisabled) {
                        g_WinModel.m_Menus[WIN_MENU_BADGE].playAnim("MainMenu_Badge_BPlack", 0, false, false, false);
                    }
                } else if (wp->badgeEntryCount > 0) {
                    s32 cursor = wp->badgeCursor[1];
                    s32 slot = wp->badgeEntries[cursor].slot;
                    bool worn = wp->badgeEntries[cursor].have;
                    s32 id = GetItemIndex(std::string(pouch::g_PouchData->haveBadges[slot]).c_str());
                    pouch::g_PouchData->newBadge[slot] = false;
                    bool ok = true;
                    if (!worn) {
                        if (pouch::g_PouchData->unallocatedBp < GetItemDataAt(id)->needBp) {
                            pouch::g_PouchData->reviseMarioParam();
                            pouch::g_PouchData->revisePartyParam();
                            ok = false;
                        } else {
                            winBadgeOnSe();
                            pouch::g_PouchData->equipBadgeIndex(slot);
                            wp->badgeEntries[cursor].have = true;
                        }
                    } else {
                        winBadgeOffSe();
                        pouch::g_PouchData->unequipBadgeIndex(slot);
                        wp->badgeEntries[cursor].have = false;
                    }
                    if (ok) {
                        pouch::g_PouchData->reviseMarioParam();
                        pouch::g_PouchData->revisePartyParam();
                        s32 listCount = wp->badgeEntryCount;
                        s32 first = static_cast<s32>((wp->badgeScroll[1] - 36.0f) / 72.0f);
                        s32 last = std::min(listCount, first + 10);
                        for (s32 i = first; i < last; i++) {
                            bool disabled = winBadgeIsDisabled(wp, true, i);
                            g_WinModel.m_BadgeWindowUnits[i % WIN_BADGE_UNIT_COUNT].playAnim(
                                disabled ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default", 0, false, false,
                                false);
                        }
                        s32 cur = wp->badgeCursor[1];
                        bool curDisabled = winBadgeIsDisabled(wp, true, cur);
                        g_WinModel.m_BadgeWindowUnits[cur % WIN_BADGE_UNIT_COUNT].playAnim(
                            curDisabled ? "Btn_Select_Badge_DisablePush" : "Btn_Select_Badge_Push", 0, true, false,
                            false);
                        if (curDisabled) {
                            g_WinModel.m_Menus[WIN_MENU_BADGE].playAnim("MainMenu_Badge_BPlack", 0, false, false, false);
                        }
                    }
                }

                const char* texPath = nullptr;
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
                    } else if (pouch::g_PouchData->isWEmblemEquipped()) {
                        texPath = "contents:/character/pera/MAR.W.bntx";
                    }
                }
                if (texPath != nullptr) {
                    wld::res::g_Manager->loadNow<wld::res::ResTexture>(texPath);
                }
                goto update_cursor;
            }
        }

        u32 trigger = wp->trigger;
        if ((trigger & WIN_KEY_B) != 0) {
            if (list) {
                if (count > 0) {
                    pouch::g_PouchData->newBadge[wp->badgeEntries[wp->badgeCursor[1]].slot] = false;
                }
                PlayMenuSe("SE_SYS_Menu_Badge_Window_Close");
                return -1;
            }
            if (count > 0) {
                pouch::g_PouchData->newBadge[wp->badgeCursor[0]] = false;
            }
            return -2;
        }
        if (!list && (trigger & 0x5000) != 0) {
            if (count > 0) {
                pouch::g_PouchData->newBadge[wp->badgeCursor[0]] = false;
            }
            return -1;
        }
        if (!list && (trigger & 0xa000) != 0) {
            if (count > 0) {
                pouch::g_PouchData->newBadge[wp->badgeCursor[0]] = false;
            }
            return 1;
        }
        if ((trigger & 1) != 0) {
            if (count > 0) {
                s32 slot = list ? wp->badgeEntries[wp->badgeCursor[1]].slot : wp->badgeCursor[0];
                pouch::g_PouchData->newBadge[slot] = false;
            }
            return -2;
        }

        u32 repeat = wp->repeat;
        if ((repeat & 0x10010) != 0) {
            bool page = (repeat & 0x10) != 0;
            u32 wrapMask = page ? 0x10 : 0x10000;
            s32 step = page ? -5 : -1;
            if (count > 0) {
                s32 prev = wp->badgeCursor[index];
                bool wrap = (wp->trigger & wrapMask) != 0;
                if (wrap) {
                    s32 slot = list ? wp->badgeEntries[prev].slot : prev;
                    pouch::g_PouchData->newBadge[slot] = false;
                }
                wp->badgeCursor[index] += step;
                if (wp->badgeCursor[index] < 0) {
                    wp->badgeCursor[index] = (wrap && prev == 0) ? (count - 1) : 0;
                } else if (wp->badgeCursor[index] >= count) {
                    wp->badgeCursor[index] = count - 1;
                }
                s32 cur = wp->badgeCursor[index];
                if (prev != cur) {
                    winBadgeCursorMove(wp, list, prev, cur);
                    PlayMenuSe("SE_SYS_Menu_Cursor_S");
                }
            }
        } else if ((repeat & 0x20020) != 0) {
            bool page = (repeat & 0x20) != 0;
            u32 wrapMask = page ? 0x20 : 0x20000;
            s32 step = page ? 5 : 1;
            if (count > 0) {
                s32 prev = wp->badgeCursor[index];
                bool wrap = (wp->trigger & wrapMask) != 0;
                if (wrap) {
                    s32 slot = list ? wp->badgeEntries[prev].slot : prev;
                    pouch::g_PouchData->newBadge[slot] = false;
                }
                wp->badgeCursor[index] += step;
                if (wp->badgeCursor[index] < 0) {
                    wp->badgeCursor[index] = 0;
                } else if (wp->badgeCursor[index] >= count) {
                    wp->badgeCursor[index] = (wrap && prev == count - 1) ? 0 : (count - 1);
                }
                s32 cur = wp->badgeCursor[index];
                if (prev != cur) {
                    winBadgeCursorMove(wp, list, prev, cur);
                    PlayMenuSe("SE_SYS_Menu_Cursor_S");
                }
            }
        } else if ((trigger & WIN_KEY_PAD_LEFT) != 0) {
            s32 kind = 2;
            if (list) {
                if (wp->badgeEntryCount < 1) {
                    goto update_cursor;
                }
                kind = 3;
            }
            winSortEntry(wp, kind, -310.0f, 150.0f);
            wp->sortReturnState = wp->badgeState;
            wp->badgeState = WIN_BADGE_STATE_SORT;
            winBadgeButtonsUpdateList(wp, wp->badgeList != 0);
        } else if ((trigger & WIN_KEY_X) != 0) {
            if (list) {
                PlayMenuSe("SE_SYS_Menu_Badge_Window_Close");
                return -1;
            }
            wp->badgeCursor[1] = 0;
            wp->badgeState = WIN_BADGE_STATE_WINDOW;
            wp->badgeTop[1] = 0;
            wp->badgeScroll[1] = 0.0f;
            wp->badgeScrollTo[1] = 0.0f;
            wp->sortTypes[3] = wp->sortTypes[2];
            wp->sortUsed[3] = wp->sortUsed[2];
            if (Layer* window = g_Manager->findBind("Wdw_Badge")) {
                math::Vec3 pos = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Pos_Wdw", nullptr);
                winItemWindowOpen(wp, pos);
                window->show();
                if (window->m_Model != nullptr) {
                    window->m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 147.0f, 0.0f};
                }
                g_WinWork.flags |= WIN_CLOSING;
                window->playAnim(wp->badgeEntryCount > 0 ? "Wdw_Badge_View_Default" : "Wdw_Badge_View_None", 1,
                                 false, false, false);
                if (wp->badgeEntryCount < 8) {
                    window->hideLocator("Lct_Scroll");
                } else {
                    window->showLocator("Lct_Scroll");
                }
                PlayMenuSe("SE_SYS_Menu_Badge_Window_Open");
            }
        }
    }

update_cursor:
    s32 cur = wp->badgeCursor[index];
    if (cur < 0) {
        cur = count - 1;
        wp->badgeCursor[index] = cur;
    } else if (cur >= count) {
        cur = 0;
        wp->badgeCursor[index] = cur;
    }
    s32 top = wp->badgeTop[index];
    if (cur < top) {
        top = cur;
        wp->badgeTop[index] = cur;
    }
    s32 maxVisible = list ? 6 : 7;
    if (cur > top + maxVisible) {
        wp->badgeTop[index] = cur - maxVisible;
    }

    f32 targetScroll0 = static_cast<f32>(wp->badgeTop[0] * 72);
    wp->badgeScrollTo[0] = targetScroll0;
    if (std::fabs(targetScroll0 - wp->badgeScroll[0]) >= 1.0f) {
        wp->badgeScroll[0] += (targetScroll0 - wp->badgeScroll[0]) * 0.25f;
    } else {
        wp->badgeScroll[0] = targetScroll0;
    }

    f32 targetScroll1 = static_cast<f32>(wp->badgeTop[1] * 72);
    wp->badgeScrollTo[1] = targetScroll1;
    if (std::fabs(targetScroll1 - wp->badgeScroll[1]) >= 1.0f) {
        wp->badgeScroll[1] += (targetScroll1 - wp->badgeScroll[1]) * 0.25f;
    } else {
        wp->badgeScroll[1] = targetScroll1;
    }

    if (count > 0) {
        s32 idx = wp->badgeCursor[index];
        Layer* unit = &g_WinModel.m_BadgeUnits[idx % WIN_BADGE_UNIT_COUNT];
        if (list) {
            unit = &g_WinModel.m_BadgeWindowUnits[idx % WIN_BADGE_UNIT_COUNT];
        }
        gfx::lct::Locator* lct = unit->findLocator("Lct_C_");
        f32 x = lct != nullptr ? lct->m_WorldPos.GetX() : 0.0f;
        f32 y = 0.0f;
        s32 itemId = -1;
        if (!list) {
            math::Vec3 pos0 = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Badge00", nullptr);
            math::Vec3 pos1 = winGetLocatorPos(wp, WIN_MENU_BADGE, "Lct_Badge01", nullptr);
            y = wp->badgeScrollTo[0] + pos0.get_y() + (pos1.get_y() - pos0.get_y()) * static_cast<f32>(idx);
            itemId = GetItemIndex(std::string(pouch::g_PouchData->haveBadges[idx]).c_str());
        } else {
            if (Layer* window = g_Manager->findBind("Wdw_Badge")) {
                gfx::lct::Locator* lct0 = window->findLocator("Lct_Badge00");
                f32 y0 = lct0 != nullptr ? lct0->m_WorldPos.GetY() : 0.0f;
                gfx::lct::Locator* lct1 = window->findLocator("Lct_Badge01");
                f32 y1 = lct1 != nullptr ? lct1->m_WorldPos.GetY() : 0.0f;
                y = wp->badgeScrollTo[1] + y0 + (y1 - y0) * static_cast<f32>(idx);
            }
            itemId = wp->badgeEntries[idx].id;
        }
        if ((wp->cursorX != x || wp->cursorY != y) && !std::isnan(x) && !std::isnan(y)) {
            if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
                x = std::fmax(std::min(x, 1920.0f), -1920.0f);
                y = std::fmax(std::min(x, 1080.0f), -1080.0f);
            }
            wp->cursorX = x;
            wp->cursorY = y;
        }
        winExplainSet(wp, itemId, GetItemDataAt(itemId)->monosiriLabel, "", "", -1);
    }
    return 0;
}

// 0x71004ba100
s32 winBadgeMain(WinWork* wp) {
    s32 top = wp->badgeTop[0];
    s32 badges = CountHaveBadges();
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_BADGE];
    menu.playPartAnim("Lct_Scroll", badges < 9 ? "Scroll_L_Off" : "Scroll_L_Type_Badge", 0, false, false, false);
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
            return -2;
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
    case WIN_BADGE_STATE_WINDOW_OUT: {
        // Back in the list once the window's closing animation has ended.
        Layer& window = g_WinModel.m_ItemWindow;
        bool ended = window.m_Parts.empty();
        if (!ended) {
            gfx::ModelAnim* anim = window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
            ended = anim == nullptr || anim->m_FrameCtrl == nullptr || anim->isEnd();
        }
        if (ended) {
            RefreshBadgeEntries(wp);
            wp->badgeState = WIN_BADGE_STATE_LIST;
        }
        break;
    }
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
    f32 rowHeight = first.get_y() - second.get_y();
    winBadgeListDisp(wp, false, math::Vec3(math::Vec3Static::Zero()), rowHeight);
    // The worn badges' window spaces its rows by its own locators (zero for a missing one).
    Layer* window = g_Manager->findBind("Wdw_Badge");
    gfx::lct::Locator* lct0 = window->findLocator("Lct_Badge00");
    nn::util::Vector3f pos0 = lct0 != nullptr ? reinterpret_cast<const nn::util::Vector3f&>(lct0->m_WorldPos)
                                              : nn::util::Vector3f::ConstantZero;
    gfx::lct::Locator* lct1 = window->findLocator("Lct_Badge01");
    nn::util::Vector3f pos1 = lct1 != nullptr ? reinterpret_cast<const nn::util::Vector3f&>(lct1->m_WorldPos)
                                              : nn::util::Vector3f::ConstantZero;
    winBadgeListDisp(wp, true, math::Vec3(math::Vec3Static::Zero()), pos0.GetY() - pos1.GetY());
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
        winBadgeUnitDisp(wp, row, math::Vec3(), 0, list, -1, false, false, false, false);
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

namespace {

// The Mario menu's states (WinWork + 0x234).
enum WinMarioState {
    WIN_MARIO_STATE_IDLE = 0,
    WIN_MARIO_STATE_SKILL_IN = 1,
    WIN_MARIO_STATE_SKILL_OUT = 2,
    WIN_MARIO_STATE_CTRL_LOAD = 3,
    WIN_MARIO_STATE_CTRL_IN = 4,
    WIN_MARIO_STATE_CTRL_OPEN = 5,
    WIN_MARIO_STATE_CTRL_OUT = 6,
};

// The buttons winMarioMain handles (matching WinWork::trigger, repeat, stickRepeat).
const u32 WIN_MARIO_PAD_CLOSE = 0x1;
const u32 WIN_MARIO_PAD_DECIDE = 0x100;
const u32 WIN_MARIO_PAD_CANCEL = 0x200;
const u32 WIN_MARIO_PAD_TAB_PREV = 0x5000;
const u32 WIN_MARIO_PAD_TAB_NEXT = 0xa000;
const u32 WIN_MARIO_PAD_UP = 0x10000;
const u32 WIN_MARIO_PAD_DOWN = 0x20000;
const u32 WIN_MARIO_PAD_LEFT = 0x40000;
const u32 WIN_MARIO_PAD_RIGHT = 0x80000;

// Reads the unmapped requirement item (+0x30), explain label (+0x38), and directional neighbor (+0x40 + dir)
// from `g_WinMarioCursors[index]`.
inline const char* MarioCursorReqItem(s32 index) {
    return *reinterpret_cast<const char* const*>(reinterpret_cast<const u8*>(&g_WinMarioCursors[index]) + 0x30);
}

inline const char* MarioCursorExplain(s32 index) {
    return *reinterpret_cast<const char* const*>(reinterpret_cast<const u8*>(&g_WinMarioCursors[index]) + 0x38);
}

inline u8 MarioCursorDir(s32 index, s32 dir) {
    return *(reinterpret_cast<const u8*>(&g_WinMarioCursors[index]) + 0x40 + dir);
}

// Whether `layer`'s channel-0 animation has ended (or is absent / unbuilt).
inline bool IsLayerAnimEnded(Layer* layer) {
    if (layer->m_Parts.empty()) {
        return true;
    }
    gfx::ModelAnim* anim = layer->m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
    return anim == nullptr || anim->isEnd();
}

// Whether `part`'s channel-0 animation in `layer->m_PartModels` has ended (or `part` is missing).
inline bool IsPartAnimEnded(Layer* layer, const char* part) {
    for (std::map<gfx::lct::Locator*, BindModel*>::const_iterator it = layer->m_PartModels.begin();
         it != layer->m_PartModels.end(); ++it) {
        if (std::strcmp(part, it->first->m_Name) == 0) {
            BindModel* model = it->second;
            if (model == nullptr) {
                return true;
            }
            gfx::ModelAnim* anim = model->m_Obj->m_AnimSet->m_Anims[0].get();
            return anim == nullptr || anim->isEnd();
        }
    }
    return true;
}

// Makes locator `name` visible, enabling it first when hidden.
inline void ShowLocatorNode(Layer* layer, const char* name) {
    gfx::lct::Locator* locator = layer->findLocator(name);
    if (!locator->m_IsVisible) {
        if (!locator->m_IsEnabled) {
            locator->m_IsEnabled = true;
        }
        locator->m_IsVisible = true;
    }
}

// Switches a controller demo character from `fromPart` to `toPart` and starts `anim`.
inline void SwitchControllerPart(Layer* layer, const char* fromPart, const char* toPart, const char* anim) {
    layer->removeAnime(fromPart, 0);
    EnableLocator(layer, fromPart);
    ShowLocatorNode(layer, toPart);
    layer->playPartAnim(toPart, anim, 0, false, false, false);
}

// Resolves the current boots or hammer explanation label when `cursor` is on those rows; on the
// other rows the own label of `place` (the place the frame started on).
inline const char* ResolveMarioExplain(WinWork* wp, s32 cursor, s32 place) {
    const char* explainLabel;
    if (cursor == 2) {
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
        static const char* const s_HammerExplain[] = {nullptr, "msg_hammer_1", "msg_hammer_2", "msg_hammer_3"};
        explainLabel = s_HammerExplain[lv];
    } else if (cursor == 3) {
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
        static const char* const s_BootsExplain[] = {nullptr, "msg_boots_1", "msg_boots_2", "msg_boots_3"};
        explainLabel = s_BootsExplain[lv];
    } else {
        explainLabel = MarioCursorExplain(place);
    }
    return explainLabel;
}

// The place a sideways step lands on in the special-move row: `place`, or the last move's place when
// `skillIdx` is past the `count` moves.
inline s32 SkillRowPlace(s32 place, s32 count, s32 skillIdx) {
    return count > skillIdx ? place : count + WIN_MARIO_CURSOR_SKILL - 1;
}

// Walks `g_WinMarioCursors` in direction `kDir` (`0=up, 1=down, 2=left, 3=right`) to the next valid place.
// False when the first place that way is closed to a held stick: the menu then skips the rest of its frame.
template <s32 kDir>
__attribute__((always_inline)) inline bool StepMarioCursor(WinWork* wp, u32 padMask) {
    s64 next = wp->marioCursor;
    bool freshPress = (wp->repeat & padMask) != 0;
    bool horizontal = kDir >= 2;
    u32 raw = MarioCursorDir(static_cast<s32>(next), kDir);
    if ((raw & 0x80) != 0 && !freshPress) {
        return false;
    }
    for (;;) {
        next = raw & 0x7f;
        if (next == 11) {
            if (WinMarioSkillCount(wp) != 0) {
                break;
            }
        } else {
            s32 skillIdx = static_cast<s32>(next) - WIN_MARIO_CURSOR_SKILL;
            if (static_cast<u32>(skillIdx) < WIN_MARIO_SKILL_COUNT) {
                s32 count = WinMarioSkillCount(wp);
                if (horizontal) {
                    if (count > 0) {
                        next = SkillRowPlace(static_cast<s32>(next), count, skillIdx);
                        break;
                    }
                } else if (count > skillIdx) {
                    break;
                }
            } else {
                const u64 noReqMask = 0x03fff873ull;
                if (((noReqMask >> next) & 1) != 0 ||
                    pouch::g_PouchData->checkItem(MarioCursorReqItem(static_cast<s32>(next))) != 0) {
                    break;
                }
            }
        }
        raw = MarioCursorDir(static_cast<s32>(next), kDir);
        if ((raw & 0x80) != 0 && !freshPress) {
            return true;
        }
    }
    winMarioCursorMove(wp, wp->marioCursor, static_cast<s32>(next));
    return true;
}

// Updates the three animated Mario demonstrations inside `MainMenu_MAR_Controller`.
inline void UpdateControllerDemos(WinWork* wp) {
    Layer* controller = g_Manager->findBind("MainMenu_MAR_Controller");
    if (controller->m_Parts.empty()) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 hammerLv = pouch->getHammerLv();

    s32& hammerState = wp->marioHammerState;
    s32& spinState = wp->marioSpinState;
    s32& jumpState = wp->marioJumpState;
    f32& hammerTimer = wp->marioHammerTimer;
    f32& spinTimer = wp->marioSpinTimer;
    f32& jumpTimer = wp->marioJumpTimer;

    switch (hammerState) {
    case 0:
        hammerTimer += pouch::g_PouchData->fieldTimeStep;
        if (hammerTimer >= 60.0f) {
            controller->playPartAnim("Lct_MAR_1", hammerLv == 3 ? "N_HammerSwingC3" : "N_HammerSwingB3", 0, false,
                                     false, false);
            hammerState++;
            hammerTimer = 0.0f;
        }
        break;
    case 1:
        if (IsPartAnimEnded(controller, "Lct_MAR_1")) {
            controller->playPartAnim("Lct_MAR_1", "N_GazeA1", 0, false, false, false);
            hammerState++;
        }
        break;
    case 2:
        if (IsPartAnimEnded(controller, "Lct_MAR_1")) {
            controller->removeAnime("Lct_MAR_1", 0);
            EnableLocator(controller, "Lct_MAR_1");
            ShowLocatorNode(controller, "Lct_MAR_1_1");
            controller->playPartAnim("Lct_MAR_1_1", hammerLv == 3 ? "N_HammerJ_UIall" : "N_HammerH_UIall", 0, false, false, false);
            hammerState++;
        }
        break;
    case 3:
        if (IsPartAnimEnded(controller, "Lct_MAR_1_1")) {
            SwitchControllerPart(controller, "Lct_MAR_1_1", "Lct_MAR_1", "N_HammerJ_End");
            hammerState++;
        }
        break;
    case 4:
        if (IsPartAnimEnded(controller, "Lct_MAR_1")) {
            controller->playPartAnim("Lct_MAR_1", "N_WaitA1", 0, false, false, false);
            hammerState = 0;
        }
        break;
    }

    switch (spinState) {
    case 0:
        spinTimer += pouch::g_PouchData->fieldTimeStep;
        if (spinTimer >= 60.0f) {
            controller->playPartAnim("Lct_MAR_2", "N_JumpA1_UI", 0, false, false, false);
            spinState++;
            spinTimer = 0.0f;
        }
        break;
    case 1:
        if (IsPartAnimEnded(controller, "Lct_MAR_2")) {
            controller->playPartAnim("Lct_MAR_2", "N_KururinA1_UI", 0, false, false, false);
            spinState++;
        }
        break;
    case 2:
        if (IsPartAnimEnded(controller, "Lct_MAR_2")) {
            controller->playPartAnim("Lct_MAR_2", "N_KururinA2_UI", 0, false, false, false);
            spinState++;
        }
        break;
    case 3:
        if (IsPartAnimEnded(controller, "Lct_MAR_2")) {
            controller->playPartAnim("Lct_MAR_2", "N_KururinA3_UI", 0, false, false, false);
            spinState++;
        }
        break;
    case 4:
        if (IsPartAnimEnded(controller, "Lct_MAR_2")) {
            controller->playPartAnim("Lct_MAR_2", "N_WaitA1", 0, false, false, false);
            spinState = 0;
        }
        break;
    }

    switch (jumpState) {
    case 0:
        jumpTimer += pouch::g_PouchData->fieldTimeStep;
        if (jumpTimer >= 60.0f) {
            SwitchControllerPart(controller, "Lct_MAR_3", "Lct_MAR_3_1", "N_JumpA1_UI");
            jumpState++;
            jumpTimer = 0.0f;
        }
        break;
    case 1:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            controller->playPartAnim("Lct_MAR_3_1", "N_JumpA3_UI", 0, false, false, false);
            jumpState++;
        }
        break;
    case 2:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            controller->playPartAnim("Lct_MAR_3_1", "N_JumpA5_UI", 0, false, false, false);
            jumpState++;
        }
        break;
    case 3:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            controller->playPartAnim("Lct_MAR_3_1", "N_JumpA6_UI", 0, false, false, false);
            jumpState++;
        }
        break;
    case 4:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            SwitchControllerPart(controller, "Lct_MAR_3_1", "Lct_MAR_3", "N_JumpB1_UI");
            jumpState++;
        }
        break;
    case 5:
        if (IsPartAnimEnded(controller, "Lct_MAR_3")) {
            SwitchControllerPart(controller, "Lct_MAR_3", "Lct_MAR_3_1", "N_FallA3_UI");
            jumpState++;
        }
        break;
    case 6:
        if (IsPartAnimEnded(controller, "Lct_MAR_3_1")) {
            SwitchControllerPart(controller, "Lct_MAR_3_1", "Lct_MAR_3", "N_JumpA1_UI");
            jumpState++;
        }
        break;
    case 7:
        if (IsPartAnimEnded(controller, "Lct_MAR_3")) {
            controller->playPartAnim("Lct_MAR_3", "N_JumpA2_UI", 0, false, false, false);
            jumpState++;
        }
        break;
    case 8:
        if (IsPartAnimEnded(controller, "Lct_MAR_3")) {
            controller->playPartAnim("Lct_MAR_3", "N_WaitA1", 0, false, false, false);
            jumpState = 0;
        }
        break;
    }
}

}  // namespace

// main has it in another unit (its closures are $_0 and $_1 there). Defined last, so that
// its closures come after the sorts' ($_0-$_5) in this one.
// 0x71004acef0
s32 winMarioMain(WinWork* wp) {
    s32& state = wp->marioState;
    switch (state) {
    case WIN_MARIO_STATE_IDLE: {
        if (g_WinWork.sheets[0].timer == 100) {
            u32 trigger = wp->trigger;
            if (trigger & WIN_MARIO_PAD_DECIDE) {
                s32 cursor = wp->marioCursor;
                if (cursor == WIN_MARIO_CURSOR_SKILLS) {
                    g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim("Lct_Btn", "Btn_Common_MAR_Push", 0, true, false,
                                                                    false);
                    state = WIN_MARIO_STATE_CTRL_LOAD;
                    wp->marioHammerState = 0;
                    wp->marioSpinState = 0;
                    wp->marioJumpState = 0;
                    wp->marioHammerTimer = 0.0f;
                    wp->marioSpinTimer = 0.0f;
                    wp->marioJumpTimer = 0.0f;
                    snd::se::Play("", "SE_SYS_Menu_Operation_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
                    Layer* parent = g_Manager->addBind("MainMenu_MAR_Controller_Parent");
                    SetupWinLayer(parent, "Wdw_Common", false);
                    Layer* controller = g_Manager->addBind("MainMenu_MAR_Controller");
                    SetupWinLayer(controller, "MainMenu_MAR_Controller", false);
                    f32 z = 210.0f;
                    // $_0, once the controller window has loaded.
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
                        if (pouch::g_PouchData->checkItem("ITEM_KEY_PLANE") > 0) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->checkItem("ITEM_KEY_SLIT") > 0) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->getBootsLv() >= 2) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->getHammerLv() >= 2) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->checkItem("ITEM_KEY_ROLL") > 0) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->checkItem("ITEM_KEY_SHIP") > 0) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->getBootsLv() == 3) {
                            count += 1.0f;
                        }
                        if (pouch::g_PouchData->getHammerLv() == 3) {
                            count += 1.0f;
                        }
                        controller->playAnim("MainMenu_MAR_Controller_Open", 1, false, false, false);
                        if (!controller->m_Parts.empty()) {
                            if (gfx::ModelAnim* anim = controller->m_Model->m_Obj->m_AnimSet->m_Anims[1].get()) {
                                anim->m_Speed = 0.0f;
                            }
                            controller->setAnimFrame(1, count);
                        }
                        controller->playAnim(hid::g_Manager->m_IsFullKey ? "MainMenu_MAR_Controller_ProCon"
                                                                          : "MainMenu_MAR_Controller_JoyCon",
                                             0, false, false, false);
                        if (count >= 6.0f) {
                            switch (pouch::g_PouchData->getPartyCount()) {
                            case 0:
                                controller->playAnim("MainMenu_MAR_Controller_Party_Disable", 2, false, false, false);
                                controller->playAnim("MainMenu_MAR_Controller_PartyAbility_Disable", 3, false, false,
                                                     false);
                                controller->playAnim("MainMenu_MAR_Controller_PartyHint_Disable", 5, false, false,
                                                     false);
                                [[fallthrough]];
                            case 1:
                                controller->playAnim("MainMenu_MAR_Controller_PartyChange_Disable", 4, false, false,
                                                     false);
                                break;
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
                    state = WIN_MARIO_STATE_SKILL_IN;
                    wp->marioSkillWork = 0;
                    snd::se::Play("", "SE_SYS_Menu_Special_Window_Open", snd::Fade(0.0f), 0.0f, 1.0f);
                    s32 skill = wp->marioCursor - WIN_MARIO_CURSOR_SKILL;
                    Layer* picture = g_Manager->addBind("Wdw_AcImg");
                    SetupWinLayer(picture, "Wdw_AcImg", false);
                    f32 z = 210.0f;
                    // $_1, once the move picture's window has loaded.
                    // 0x71004b034c
                    picture->setOnLoaded([picture, skill, z] {
                        FadeInBehind(z);
                        picture->playAnim("Wdw_AcImg_In", 0, false, false, false);
                        picture->playAnim("Wdw_AcImg_Type_SpSkill", 1, false, false, false);
                        if (!picture->m_Parts.empty()) {
                            if (gfx::ModelAnim* anim = picture->m_Model->m_Obj->m_AnimSet->m_Anims[1].get()) {
                                anim->m_Speed = 0.0f;
                            }
                            picture->setAnimFrame(1, static_cast<f32>(skill));
                        }
                        if (picture->m_Model != nullptr) {
                            picture->m_Model->m_Translate = float32x4_t{0.0f, 0.0f, z, 0.0f};
                        }
                        const char* name = g_MarioSkillWeapons[skill];
                        snd::fnd::StringFind<wld::btl::data::WEAPON>::SearchData** found =
                            wld::btl::data::g_WeaponTable.SearchHash(name, snd::fnd::CalcCrc32(name, 0));
                        const wld::btl::data::WEAPON* weapon = found != nullptr ? (*found)->m_Data : nullptr;

                        msg::pm2::InsertValues values;
                        values.values[0] = msg::Message::Value(weapon->m_MsgName);
                        char16_t text[0x80];
                        s32 length = msg::pm2::ExpandText(values, text, 0x100, "Wdw_AcImg_00");
                        PrintStyled(NodeWriter(picture, "Txt_Title"), text, length, "Wdw_AcImg_00");

                        values.values[0] = msg::Message::Value(weapon->m_MsgAc);
                        length = msg::pm2::ExpandText(values, text, 0x100, "Wdw_AcImg_02");
                        PrintStyled(NodeWriter(picture, "Txt_Ac"), text, length, "Wdw_AcImg_02");

                        if (weapon->m_MsgNote != nullptr) {
                            msg::TextWriter* writer = NodeWriter(picture, "Txt_Note");
                            writer->StartPrint();
                            writer->resetCursor();
                            msg::CalcLabelWidth(writer, weapon->m_MsgNote);
                            writer->EndPrint();
                        }
                    });
                }
            } else if (trigger & WIN_MARIO_PAD_CANCEL) {
                return -2;
            } else if (trigger & WIN_MARIO_PAD_TAB_PREV) {
                return -1;
            } else if (trigger & WIN_MARIO_PAD_TAB_NEXT) {
                return 1;
            } else if (trigger & WIN_MARIO_PAD_CLOSE) {
                return -2;
            } else if (wp->stickRepeat & WIN_MARIO_PAD_UP) {
                if (!StepMarioCursor<0>(wp, WIN_MARIO_PAD_UP)) {
                    break;
                }
            } else if (wp->stickRepeat & WIN_MARIO_PAD_DOWN) {
                if (!StepMarioCursor<1>(wp, WIN_MARIO_PAD_DOWN)) {
                    break;
                }
            } else if (wp->stickRepeat & WIN_MARIO_PAD_LEFT) {
                if (!StepMarioCursor<2>(wp, WIN_MARIO_PAD_LEFT)) {
                    break;
                }
            } else if (wp->stickRepeat & WIN_MARIO_PAD_RIGHT) {
                if (!StepMarioCursor<3>(wp, WIN_MARIO_PAD_RIGHT)) {
                    break;
                }
            }
        }
        s32 cursorNow = wp->marioCursor;
        math::Vec3 pos = winGetLocatorPos(wp, WIN_MENU_MARIO, g_WinMarioCursors[cursorNow].part, nullptr);
        f32 x = pos.get_x();
        f32 y = pos.get_y();
        if (__builtin_isnan(x) || __builtin_isnan(y) || __builtin_isnan(pos.get_z())) {
            if (wp->cursorX != -960.0f || wp->cursorY != -1080.0f) {
                wp->cursorX = -960.0f;
                wp->cursorY = -1080.0f;
            }
        } else if (wp->cursorX != x || wp->cursorY != y) {
            if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
                x = std::fmax(std::min(x, 1920.0f), -1920.0f);
                y = std::fmax(std::min(x, 1080.0f), -1080.0f);
            }
            wp->cursorX = x;
            wp->cursorY = y;
        }
        winExplainSet(wp, WIN_MENU_MARIO, ResolveMarioExplain(wp, wp->marioCursor, cursorNow),
                      "", "", -1);
        break;
    }
    case WIN_MARIO_STATE_SKILL_IN: {
        if (!g_Manager->findBind("Wdw_AcImg")->m_Parts.empty() && IsLayerAnimEnded(&g_WinModel.m_Fade) &&
            IsLayerAnimEnded(g_Manager->findBind("Wdw_AcImg"))) {
            u32 trigger = wp->trigger;
            if (trigger & WIN_MARIO_PAD_CANCEL) {
                state = WIN_MARIO_STATE_SKILL_OUT;
                winFadeThinOut();
                g_Manager->findBind("Wdw_AcImg")->playAnim("Wdw_AcImg_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Menu_Special_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if (trigger & WIN_MARIO_PAD_CLOSE) {
                winFadeThinOut();
                g_Manager->findBind("Wdw_AcImg")->playAnim("Wdw_AcImg_Out", 0, false, false, false);
                snd::se::Play("", "SE_SYS_Menu_Special_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
                return -2;
            }
        }
        break;
    }
    case WIN_MARIO_STATE_SKILL_OUT: {
        if (IsLayerAnimEnded(&g_WinModel.m_Fade) && IsLayerAnimEnded(g_Manager->findBind("Wdw_AcImg"))) {
            g_Manager->removeBind("Wdw_AcImg");
            state = WIN_MARIO_STATE_IDLE;
        }
        break;
    }
    case WIN_MARIO_STATE_CTRL_LOAD: {
        Layer* parent = g_Manager->findBind("MainMenu_MAR_Controller_Parent");
        Layer* controller = g_Manager->findBind("MainMenu_MAR_Controller");
        if (!parent->m_Parts.empty() && !controller->m_Parts.empty()) {
            controller->show();
            parent->show();
            if (parent->m_Model != nullptr) {
                parent->m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 210.0f, 0.0f};
            }
            parent->attach("Lct_IO", controller);
            parent->playAnim("Wdw_Common_L_In", 0, false, false, false);
            state++;
        }
        break;
    }
    case WIN_MARIO_STATE_CTRL_IN: {
        Layer* parent = g_Manager->findBind("MainMenu_MAR_Controller_Parent");
        if (IsLayerAnimEnded(parent)) {
            state++;
        }
        break;
    }
    case WIN_MARIO_STATE_CTRL_OPEN: {
        if (IsLayerAnimEnded(&g_WinModel.m_Fade)) {
            u32 trigger = wp->trigger;
            if (trigger & WIN_MARIO_PAD_CANCEL) {
                state = WIN_MARIO_STATE_CTRL_OUT;
                if (!g_WinModel.m_Fade.m_Parts.empty()) {
                    g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
                }
                g_Manager->findBind("MainMenu_MAR_Controller_Parent")->playAnim("Wdw_Common_L_Out", 0, false, false,
                                                                               false);
                g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim("Lct_Btn", "Btn_Common_MAR_Select", 0, false, false,
                                                                false);
                wp->marioCursor = WIN_MARIO_CURSOR_SKILLS;
                snd::se::Play("", "SE_SYS_Menu_Operation_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if (trigger & WIN_MARIO_PAD_CLOSE) {
                winFadeThinOut();
                g_Manager->findBind("MainMenu_MAR_Controller_Parent")->playAnim("Wdw_Common_L_Out", 0, false, false,
                                                                               false);
                snd::se::Play("", "SE_SYS_Menu_Operation_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
                return -2;
            }
        }
        break;
    }
    case WIN_MARIO_STATE_CTRL_OUT: {
        if (IsLayerAnimEnded(&g_WinModel.m_Fade) &&
            IsLayerAnimEnded(g_Manager->findBind("MainMenu_MAR_Controller_Parent"))) {
            g_Manager->removeBind("MainMenu_MAR_Controller");
            g_Manager->removeBind("MainMenu_MAR_Controller_Parent");
            state = WIN_MARIO_STATE_IDLE;
        }
        break;
    }
    }
    if (static_cast<u32>(state - WIN_MARIO_STATE_CTRL_IN) <= 2) {
        UpdateControllerDemos(wp);
    }
    return 0;
}

}  // namespace hud
}  // namespace ui
