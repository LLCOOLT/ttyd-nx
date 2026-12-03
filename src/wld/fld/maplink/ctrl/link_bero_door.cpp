// What the links of the background door exits (背景ドアベロ) do
// (wld::fld::maplink::ctrl::LinkBeroDoor).

#include "wld/fld/maplink/ctrl/link_bero_door.h"

#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>

#include "fs/file.h"
#include "gfx/anim/anim_set.h"
#include "gfx/models/default_obj.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "nn/gfx/gfx_Texture.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/hud/hud.h"
#include "ui/hud/hud_3.h"
#include "ui/hud/items.h"
#include "ui/hud/win_model.h"
#include "ui/layer.h"
#include "ui/manager.h"
#include "wld/fld/cases/manager.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/res/res_script.h"
#include "fs/manager.h"

namespace wld {
namespace fld {
namespace maplink {
namespace ctrl {

// The access balloon the door's case shows (script chr::BalloonType_*).
static const s32 BERO_DOOR_BALLOON = 8;
// The hit place of a character that the case answers to, and the places of its hit it takes.
static const s32 BERO_DOOR_HIT_TYPE = 0xd;
static const u32 BERO_DOOR_HIT_PLACES = 0x1200c03;

// The door is a case the player accesses (Check_Access), like a door, that runs the link's exit
// like a bero.
// 0x7100aa69d4
void LinkBeroDoor::entry(LinkNode* link) {
    cases::Check_Access::Param* param = new cases::Check_Access::Param(BERO_DOOR_BALLOON);
    cases::EntryData data;
    static cases::Check_Access s_Check;
    data.m_Check = &s_Check;
    data.m_Param = cases::any_unique(param);
    data.m_Flags = 0x20;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    data.m_Type = BERO_DOOR_HIT_TYPE;
    data.m_Script = g_Manager->m_GmapManager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
    cases::Obj* obj = g_Manager->m_CasesManager->find(data.m_Name, data.m_Arg, data.m_Func);
    if (obj != nullptr) {
        obj->m_TypeMask |= BERO_DOOR_HIT_PLACES;
    }
}

// The deleting destructor is 0x7100aa6d64.
// 0x7100aa6d50
LinkBeroDoor::~LinkBeroDoor() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld

// The request natives' hint helpers (src/script/gor_Irai.cpp, not decompiled yet): the hint
// level of the current request worked out (0x7100a4e590), and its hint's message (0x7100a4cd50).
namespace gor_Irai {
void PrepareHintLevel();
const char* GetHintMsg();
}  // namespace gor_Irai

namespace ui {
namespace hud {
// The request tips, by request and hint level (0x7100f005a8; 7 levels to a request).
extern const char* const g_IraiHintTips[][7];
}  // namespace hud
}  // namespace ui

// ---- The pause menu log's memo and art gallery (ui::hud). FIXME: this code is the pause menu's
// (it works on g_WinModel and WinWork), not the links'; the unit split puts it after
// LinkBeroDoor, and it may belong to a file of its own.

namespace ui {
namespace hud {

namespace {

// Plays a menu sound effect.
inline void PlayMenuSe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

// Stops the animation on channel `channel` of `layer`'s own model and puts it back to its start
// (inlined: the frame controller's reset and m_IsEnded cleared).
inline void RewindAnim(Layer& layer, s32 channel) {
    if (layer.m_Parts.empty()) {
        return;
    }
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel];
    if (anim != nullptr) {
        anim->m_Speed = 0.0f;
    }
    // TODO: the frame controller's reset (m_FrameCtrl's callback, then m_IsEnded and the byte
    // after it cleared).
    layer.setAnimFrame(channel, 0.0f);
}

// The HUD's art file as a texture archive.
inline nn::gfx::ResTextureFile* GetArtTextures() {
    // TODO: the file's data at 0x340 (fs::File not mapped that far).
    return nn::gfx::ResTextureFile::ResCast(ui::g_Manager->m_Files[2]);
}

// Shows a layer's parts again (Layer::refresh the other way round).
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

// Whether chapter `chapter` of the art gallery is open: the story has passed it and its
// star pieces are all found; the specials need neither.
inline bool IsArtChapterOpen(s32 chapter) {
    if (chapter + 1 >= winGetGalleryChapter() && winGetChapter() != 10) {
        return false;
    }
    if (chapter > 8) {
        return true;
    }
    return wld::fld::data::IsStarpieceAllGot(chapter);
}

// Whether a picture of art chapter `chapter` has not been seen yet.
inline bool ArtChapterHasNew(s32 chapter) {
    s32 count = wld::fld::data::GetGalleryArtCount(chapter);
    const bool* open = &pouch::g_PouchData->galleryArtOpen[chapter * pouch::GALLERY_GROUP_SIZE];
    for (s32 i = 0; i < count; i++) {
        if (!open[i]) {
            return true;
        }
    }
    return false;
}

// Sets the explanation of chapter `chapter` of the art gallery.
inline void ArtChapterExplainSet(WinWork* wp, s32 chapter) {
    char label[0x20];
    std::sprintf(label, "MainMenuLog_Gallery_Btn_%02d", chapter);
    const char* text;
    const char* text2;
    if (IsArtChapterOpen(chapter)) {
        text = "msg_menu_kiroku_artgallery_open";
        text2 = "";
    } else {
        if (chapter == 0) {
            text = "msg_menu_kiroku_artgallery_unopen_1";
        } else if (chapter == 8) {
            text = "msg_menu_kiroku_gallery_unopen_stg8";
        } else {
            text = "msg_menu_kiroku_artgallery_unopen";
        }
        text2 = "MainMenuMario_Info3_03";
    }
    winExplainSet(wp, 0, text, label, text2, -1);
}

// Puts the menu's cursor finger at `pos`, unless it is there already or not a number; a place
// far off the screen is pulled to its edge.
inline void CursorFingerSet(WinWork* wp, f32 x, f32 y) {
    if (wp->cursorX == x && wp->cursorY == y) {
        return;
    }
    if (std::isnan(x) || std::isnan(y)) {
        return;
    }
    if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
        x = std::fmax(std::fmin(x, 1920.0f), -1920.0f);
        y = std::fmax(std::fmin(y, 1080.0f), -1080.0f);
    }
    wp->cursorX = x;
    wp->cursorY = y;
}

// The names of the memo's page animations, by page (the request tips have their own).
inline std::vector<std::string> MemoPageAnims(bool in) {
    std::vector<std::string> names;
    names.emplace_back();
    names.push_back(in ? "MainMenu_Log_Memo_Next_In" : "MainMenu_Log_Memo_Next_Out");
    names.push_back(in ? "MainMenu_Log_Memo_Starpiece_Select_In" : "MainMenu_Log_Memo_Starpiece_Select_Out");
    names.push_back(in ? "MainMenu_Log_Memo_Shine_Select_In" : "MainMenu_Log_Memo_Shine_Select_Out");
    return names;
}

}  // namespace

// Whether the memo's page `page` has more than it shows: the texts of pages 0 and 1 scroll, the
// star piece and shine sprite lists hold more than 8 rows.
// 0x7100aa6d90
bool winMemoCanScroll(WinWork* wp, s32 page) {
    switch (page) {
    case 0:
        return wp->memoScrollMax[0] > 0.0f;
    case 1:
        return wp->memoScrollMax[1] > 0.0f;
    case 2:
        return wp->memoStarPieces.size() > 8;
    case 3:
        return wp->memoShines.size() > 8;
    default:
        return false;
    }
}

// Slides the memo's pages in up to `page` (each on channel 3 + its number).
// 0x7100aa6e10
void winMemoPagesIn(WinWork* wp, s32 page) {
    if (page > 3) {
        return;
    }
    std::vector<std::string> names = MemoPageAnims(true);
    for (s32 i = 0; i <= page; i++) {
        if (!names[i].empty()) {
            g_WinModel.m_LogMemo.playAnim(names[i].c_str(), i + 3, false, false, false);
        }
    }
}

// Slides the memo's pages after `page` out.
// 0x7100aa7700
void winMemoPagesOut(WinWork* wp, s32 page) {
    if (page > 3) {
        return;
    }
    std::vector<std::string> names = MemoPageAnims(false);
    for (s32 i = page + 1; i < 4; i++) {
        if (!names[i].empty()) {
            g_WinModel.m_LogMemo.playAnim(names[i].c_str(), i + 3, false, false, false);
        }
    }
}

// Shows memo page `page`: the request tip of the current request at its hint level (sliding in
// on page 0, out on the others), and the page's scroll bar.
// 0x7100aa7e70
void winMemoPageSet(WinWork* wp, s32 page) {
    wp->memoScroll = 0.0f;
    wp->memoScrollTo = 0.0f;
    if (pouch::g_Switch->getGsw("GSW_IRI_NUM") > 0) {
        gor_Irai::PrepareHintLevel();
        s32 request = pouch::g_Switch->getGsw("GSW_IRI_NUM");
        s32 level = pouch::g_Switch->getGsw("GSW_IRI_HINT_LEVEL");
        // The request tips, by request and hint level (0x7100f005a8 + request * 0x38).
        std::string tip = level < 1 ? "" : g_IraiHintTips[request][level - 1];
        if (tip.size() != 0) {
            std::string anim = page != 0 ? "MainMenu_Log_Memo_Quest_Tips_Out" : "MainMenu_Log_Memo_Quest_Tips_In";
            g_WinModel.m_LogMemo.playAnim(anim.c_str(), 3, false, false, false);
        }
    }
    switch (page) {
    case 0:
        RewindAnim(g_WinModel.m_LogMemo, 9);
        break;
    case 1:
        RewindAnim(g_WinModel.m_LogMemo, 10);
        break;
    case 2:
        if (wp->memoStarPieces.size() >= 9) {
            winMemoScrollBar(wp, "Lct_Scroll_Starpiece_Select", wp->memoStarPieceTop,
                             static_cast<s32>(wp->memoStarPieces.size()), 8);
        }
        break;
    case 3:
        if (wp->memoShines.size() >= 9) {
            winMemoScrollBar(wp, "Lct_Scroll_Shine_Select", wp->memoShineTop, static_cast<s32>(wp->memoShines.size()),
                             8);
        }
        break;
    default:
        break;
    }
}

// The memo's main while no list has the cursor: the page turns, the text scrolls, the request
// tip's pages turn and B closes the log's page (-2).
// 0x7100aa8260
s32 winMemoMain(WinWork* wp) {
    bool opened = pouch::g_Switch->getGswf("GSWF_IRI_1ST") || pouch::g_Switch->getGswf("GSWF_EVT_URANAISI_FIRST");
    f32 scroll = wp->memoScroll;
    s32 page = wp->memoPage;
    static_cast<void>(opened);
    static_cast<void>(scroll);
    if (wp->trigger & WIN_KEY_B) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
        PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
        return -2;
    }
    // TODO: the page turns up and down ("SE_SYS_Menu_Memo_Slide_Up", "..._UpStop",
    // "..._Slide_Down", "..._DownStop"; winMemoPagesIn/Out and winMemoPageSet), A on the star
    // piece and shine sprite pages giving the list the cursor (memoState 1,
    // "MainMenu_Log_Memo_KeyAssign_Enable" on channel 13, winMemoStarPieceSelect or
    // winMemoShineSelect, "SE_SYS_Menu_Memo_Cursor_StarPiece"/"..._Shine").
    if (winMemoCanScroll(wp, page)) {
        // The stick scrolls the text by 30 within the page's text.
        if (wp->repeat & WIN_KEY_STICK_UP) {
            wp->memoScrollTo = std::max(wp->memoScrollTo - 30.0f, 0.0f);
        } else if (wp->repeat & WIN_KEY_STICK_DOWN) {
            wp->memoScrollTo = std::min(wp->memoScrollTo + 30.0f, wp->memoScrollMax[page == 0 ? 0 : 1]);
        }
    }
    // The request tip's pages ("Lct_Tips", "Txt_Body_Tips").
    if (page == 0 && pouch::g_Switch->getGsw("GSW_IRI_NUM") > 0) {
        const char* tip = gor_Irai::GetHintMsg();
        s32 pages = msg::GetPageNum(tip);
        // TODO: the page turn's keys.
        if (wp->memoTipsPage + 1 < pages) {
            g_WinModel.m_LogMemo.setPartAnimFrame("Lct_Tips", 0, static_cast<f32>(wp->memoTipsPage));
            g_WinModel.m_LogMemo.setPartText("Lct_Tips", "Txt_Body_Tips", tip, wp->memoTipsPage);
        }
    }
    if (wp->memoScrollMax[0] > 0.0f) {
        wp->memoScroll += (wp->memoScrollTo - wp->memoScroll) * 0.6f;
        // TODO: the text moved by the scroll ("MainMenuLog_Memo_Next_Body" or
        // "MainMenuLog_Memo_Quest_Body" printed again with winMemoPrintText, the scroll bar's
        // frames on channels 2 and 3) and the scroll sound ("SE_SYS_Menu_Memo_Scroll_lp" on
        // logVoice while it moves).
    }
    return 0;
}

// The memo's star piece and shine sprite lists while one has the cursor: the cursor's moves, A
// opening the window of the piece or sprite chosen, B giving the cursor back.
// 0x7100aa92d0
s32 winMemoListMain(WinWork* wp) {
    bool starPiece = wp->memoPage == 2;
    if (wp->trigger & WIN_KEY_B) {
        wp->memoState = 0;
        g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_KeyAssign_Disable", 13, false, false, false);
        Layer* buttons = starPiece ? g_WinModel.m_MemoStarPieceButtons : g_WinModel.m_MemoShineButtons;
        s32 cursor = starPiece ? wp->memoStarPieceCursor : wp->memoShineCursor;
        if (cursor < WIN_MEMO_BUTTON_COUNT) {
            buttons[cursor].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
        PlayMenuSe("SE_SYS_Menu_Memo_Cursor_Out");
        return 0;
    }
    if (wp->trigger & WIN_KEY_A) {
        std::vector<std::string>& list = starPiece ? wp->memoStarPieces : wp->memoShines;
        s32 index = starPiece ? wp->memoStarPieceIndex : wp->memoShineIndex;
        std::string label = (starPiece ? "un_starpiece_00" : "un_supercoin_00") + list[index];
        // TODO: the button's push ("Btn_Select_Log_Memo_Push" through its sound signal and model
        // animation), the window's title ("MainMenuLog_Memo_List_Title", winMemoTextBox), its
        // text (winMemoPrintText of "MainMenuLog_Memo_Starpiece_Body"/"..._Shine_Body" from
        // logMessage2/3) and how far it scrolls (winMemoTextHeight into memoDetailScrollMax).
        g_WinModel.m_LogMemo.playAnim(starPiece ? "MainMenu_Log_Memo_Starpiece_In" : "MainMenu_Log_Memo_Shine_In", 1,
                                      false, false, false);
        f32 max = wp->memoDetailScrollMax[starPiece ? 0 : 1];
        g_WinModel.m_LogMemo.playPartAnim(starPiece ? "Lct_Scroll_Starp" : "Lct_Scroll_Shine",
                                          max > 0.0f ? "Scroll_Log_Memo_On" : "Scroll_Log_Memo_Off", 1, false, false,
                                          false);
        PlayMenuSe(starPiece ? "SE_SYS_Menu_Memo_StarPiece_Window_Open" : "SE_SYS_Menu_Memo_Shine_Window_Open");
        return 0;
    }
    // TODO: the cursor's moves over the two columns ("Lct_Btn_Starpiece_1"/"_2",
    // "Lct_Btn_Shine_1"/"_2"; "SE_SYS_Menu_Cursor_S", "Btn_Select_Log_Memo_Default"/"_Select",
    // the lists' scrolling) and X closing the log ("Fade_Thin_Black_Out", "SE_SYS_Menu_Cancel",
    // "Wdw_Common_L_Out", "SE_SYS_Menu_Record_Window_Out", "Wdw_Explain_In"; -2).
    return 0;
}

// The window of a star piece or shine sprite: the stick scrolls its text, B closes it and X the
// log's page (-2).
// 0x7100aaa690
s32 winMemoDetailMain(WinWork* wp) {
    bool starPiece = wp->memoPage == 2;
    if (wp->trigger & WIN_KEY_B) {
        wp->memoScroll = 0.0f;
        wp->memoScrollTo = 0.0f;
        wp->memoState = 1;
        wp->memoDetailScrollMax[0] = 0.0f;
        wp->memoDetailScrollMax[1] = 0.0f;
        g_WinWork.flags &= 0x7fff;
        g_WinModel.m_LogMemo.playAnim(starPiece ? "MainMenu_Log_Memo_Starpiece_Out" : "MainMenu_Log_Memo_Shine_Out",
                                      starPiece ? 7 : 8, false, false, false);
        PlayMenuSe(starPiece ? "SE_SYS_Menu_Memo_StarPiece_Window_Close" : "SE_SYS_Menu_Memo_Shine_Window_Close");
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
        return 0;
    }
    if (wp->trigger & WIN_KEY_X) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        if (!g_WinModel.m_LogWindow.m_Parts.empty()) {
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        }
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
        return -2;
    }
    f32 max = wp->memoDetailScrollMax[starPiece ? 0 : 1];
    if (wp->repeat & WIN_KEY_STICK_UP) {
        wp->memoScrollTo = std::max(wp->memoScrollTo - 30.0f, 0.0f);
    } else if (wp->repeat & WIN_KEY_STICK_DOWN) {
        wp->memoScrollTo = std::min(wp->memoScrollTo + 30.0f, max);
    }
    if (max <= 0.0f) {
        return 0;
    }
    f32 prevScroll = wp->memoScroll;
    f32 scroll = prevScroll + (wp->memoScrollTo - prevScroll) * 0.6f;
    wp->memoScroll = scroll;
    if (!g_WinModel.m_LogWindow.m_Parts.empty()) {
        g_WinModel.m_LogMemo.setAnimFrame(starPiece ? 11 : 12, static_cast<f32>(static_cast<s32>(scroll) % 70));
    }

    static const s32 s_PageHeights[4] = {490, 630, 420, 420};
    s32 page = wp->memoPage;
    s32 pageHeight = (static_cast<u32>(page) < 4) ? s_PageHeights[page] : 0;
    s32 scrollToInt = static_cast<s32>(wp->memoScrollTo);
    s32 totalHeight = static_cast<s32>(max + static_cast<f32>(pageHeight));
    f32 posFrame = 0.0f;
    f32 lenFrame = 100.0f;
    if (totalHeight != 0 && scrollToInt < totalHeight) {
        f32 lenPct = std::min(std::max((static_cast<f32>(pageHeight) * 100.0f) / static_cast<f32>(totalHeight), 0.0f),
                              100.0f);
        f32 posPct = std::min(
            std::max((static_cast<f32>(scrollToInt) * 100.0f) / static_cast<f32>(totalHeight), 0.0f), 100.0f);
        posFrame = static_cast<f32>(static_cast<s32>(posPct));
        s32 lenInt = 100 - static_cast<s32>(posPct);
        if (pageHeight + scrollToInt != totalHeight &&
            static_cast<s32>(posPct) + static_cast<s32>(lenPct) < 101) {
            lenInt = static_cast<s32>(lenPct);
        }
        lenFrame = static_cast<f32>(lenInt);
    }

    const char* barPart = "";
    const char* textNode = "";
    s32 line = static_cast<s32>(scroll / 70.0f) + 1;
    const std::string* msg = nullptr;
    const char* bodyStyle = "MainMenuLog_Memo_Starpiece_Body";
    std::string emptyMsg;
    switch (page) {
    case 0:
        barPart = "Lct_Scroll_Quest";
        textNode = "Txt_Body_Quest";
        line += 7;
        msg = &wp->logMessage0;
        break;
    case 1:
        barPart = "Lct_Scroll_Next";
        textNode = "Txt_Body_Next";
        line += 9;
        msg = &wp->logMessage1;
        break;
    case 2:
        barPart = "Lct_Scroll_Starpiece";
        textNode = "Txt_Body_Starpiece";
        line += 6;
        msg = &wp->logMessage2;
        break;
    case 3:
        barPart = "Lct_Scroll_Shine";
        textNode = "Txt_Body_Shine";
        line += 6;
        msg = &wp->logMessage3;
        bodyStyle = "MainMenuLog_Memo_Shine_Body";
        break;
    default:
        msg = &emptyMsg;
        break;
    }
    g_WinModel.m_LogMemo.setPartAnimFrame(barPart, 3, posFrame);
    g_WinModel.m_LogMemo.setPartAnimFrame(barPart, 2, lenFrame);
    if (msg != &emptyMsg) {
        winMemoPrintText(wp, textNode, *msg, {0.0f, scroll - 70.0f}, 1, line, bodyStyle, true);
    }

    if (fabsf(wp->memoScroll - prevScroll) >= 18.0f) {
        if (!wp->logVoice.isValid()) {
            wp->logVoice = snd::se::Play("", "SE_SYS_Menu_Memo_Scroll_lp", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if (wp->logVoice.isValid()) {
        snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
    }
    return 0;
}

// Sets the memo page up: the request's texts and tip, the fortune teller's next goal, the lists
// of the star pieces and shine sprites found, and the pages' scroll bars; then shows page
// memoPage.
// 0x7100aaafc0
void winMemoSetup(WinWork* wp) {
    bool opened = pouch::g_Switch->getGswf("GSWF_IRI_1ST") || pouch::g_Switch->getGswf("GSWF_EVT_URANAISI_FIRST");
    wp->memoStarPieces.clear();
    wp->memoShines.clear();
    wp->memoState = 0;
    wp->memoScroll = 0.0f;
    wp->memoScrollTo = 0.0f;
    wp->memoScrollMax[0] = 0.0f;
    wp->memoScrollMax[1] = 0.0f;
    wp->memoDetailScrollMax[0] = 0.0f;
    wp->memoDetailScrollMax[1] = 0.0f;
    // TODO: the rest of the reset (the lists' rows and scrolls, logMessage0 to 3), the first
    // page by `opened`, "MainMenu_Log_Memo_KeyAssign_Disable" and winMemoPagesIn/Out of memoPage.
    static_cast<void>(opened);
    g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_KeyAssign_Disable", 13, false, false, false);
    winMemoPagesIn(wp, wp->memoPage);
    winMemoPagesOut(wp, wp->memoPage);

    // The request: its contents, client and help ("irai_contents_%02d", "irai_client_%02d",
    // "irai_help_%02d" by GSW_IRI_NUM), and the tip of its hint level with its pages and check
    // mark.
    s32 request = pouch::g_Switch->getGsw("GSW_IRI_NUM");
    if (request > 0) {
        char label[0x40];
        std::sprintf(label, "irai_contents_%02d", request);
        // TODO: the nodes the three texts go to (setLayerText on m_LogMemo), the body
        // ("MainMenuLog_Memo_Quest_Body" through winMemoPrintText, its height into
        // memoScrollMax[0]), the tip's page count ("Lct_Tips": "Unit_Memo_Tips_PageMax" and
        // "Unit_Memo_Tips_PageProgress" at msg::GetPageNum's frame, memoTipsPage,
        // "Txt_Body_Tips") and "Unit_Memo_Tips_Check_On"/"_Off" by
        // gor_Irai::GetProgressHintLevel.
        gor_Irai::PrepareHintLevel();
    }

    // The next goal: "un_next" of uranaisi's data at GSW_URANAI_NEXT_NUM ("%s_%04d"), or none
    // after STG8_END; printed as "MainMenuLog_Memo_Next_Body" with its height in
    // memoScrollMax[1].
    // TODO: the text and its height.

    // The star pieces and shine sprites found: the numbers whose flag ("GSWF_STARPIECE_" or
    // "GSWF_SHINE_" + number) is set, by uranaisi's labels ("un_starpiece", "un_supercoin";
    // GetStarpieceReadLabel, GetSupercoinReadLabel and msg::GetReadFlag).
    // TODO: the loops over uranaisi::DataAlloc's tables pushing into memoStarPieces and
    // memoShines.

    // The windows and scroll bars put back.
    g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Starpiece_Out", 1, false, false, false);
    g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Shine_Out", 1, false, false, false);
    // TODO: the four winMemoScrollBarReset calls (the pages' bars by memoScrollMax, the lists'
    // "Lct_Scroll_Starpiece_Select" and "Lct_Scroll_Shine_Select" with "Scroll_L_Type_Log_Memo",
    // or "Scroll_L_Off" for 8 rows or fewer).
    winMemoPageSet(wp, wp->memoPage);
}

// Puts scroll bar `part` of `layer` back at its top: its look `anim`, "Scroll_Log_Memo_On" or
// "..._Off", its move and ratio animations stopped at their starts.
// 0x7100aac970
void winMemoScrollBarReset(Layer*& layer, const std::string& part, const std::string& anim, bool on) {
    layer->playPartAnim(part.c_str(), anim.c_str(), 0, false, false, false);
    layer->playPartAnim(part.c_str(), on ? "Scroll_Log_Memo_On" : "Scroll_Log_Memo_Off", 1, false, false, false);
    layer->playPartAnim(part.c_str(), "Scroll_Log_Memo_Move", 3, false, false, false);
    layer->setPartAnimSpeed(part.c_str(), 3, 0.0f);
    layer->setPartAnimFrame(part.c_str(), 3, 0.0f);
    layer->playPartAnim(part.c_str(), "Scroll_Log_Memo_Ratio", 2, false, false, false);
    layer->setPartAnimSpeed(part.c_str(), 2, 0.0f);
}

// Opens the memo page: the lists' buttons from their first rows shown, the selected button of
// the list that has the cursor, the line animations and the explanation's window out.
// 0x7100aacc30
void winMemoOpen(WinWork* wp) {
    wp->logState = 5;
    winLogMemoOpen();
    if (!wp->memoStarPieces.empty()) {
        winMemoStarPieceButtonsUpdate(wp, wp->memoStarPieceTop);
    }
    if (!wp->memoShines.empty()) {
        winMemoShineButtonsUpdate(wp, wp->memoShineTop);
    }
    if (wp->memoState == 1) {
        if (wp->memoPage == 2) {
            u32 selected = wp->memoStarPieceIndex - wp->memoStarPieceRow + 1;
            if (selected < WIN_MEMO_BUTTON_COUNT) {
                if (static_cast<u32>(wp->memoStarPieceCursor) < WIN_MEMO_BUTTON_COUNT) {
                    g_WinModel.m_MemoStarPieceButtons[wp->memoStarPieceCursor].playAnim("Btn_Select_Log_Memo_Default",
                                                                                       0, false, false, false);
                }
                g_WinModel.m_MemoStarPieceButtons[selected].playAnim("Btn_Select_Log_Memo_Select", 0, false, false,
                                                                     false);
                wp->memoStarPieceCursor = selected;
            }
        } else {
            u32 selected = wp->memoShineIndex - wp->memoShineRow + 1;
            if (selected < WIN_MEMO_BUTTON_COUNT) {
                if (static_cast<u32>(wp->memoShineCursor) < WIN_MEMO_BUTTON_COUNT) {
                    g_WinModel.m_MemoShineButtons[wp->memoShineCursor].playAnim("Btn_Select_Log_Memo_Default", 0,
                                                                                false, false, false);
                }
                g_WinModel.m_MemoShineButtons[selected].playAnim("Btn_Select_Log_Memo_Select", 0, false, false, false);
                wp->memoShineCursor = selected;
            }
        }
    }
    wp->memoScroll = 0.0f;
    wp->memoScrollTo = 0.0f;
    // The pages' line animations, each stopped at its start.
    g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Quest_Line_Loop", 9, false, false, false);
    RewindAnim(g_WinModel.m_LogMemo, 9);
    g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Next_Line_Loop", 10, false, false, false);
    RewindAnim(g_WinModel.m_LogMemo, 10);
    g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Starpiece_Line_Loop", 11, false, false, false);
    RewindAnim(g_WinModel.m_LogMemo, 11);
    g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Shine_Line_Loop", 12, false, false, false);
    RewindAnim(g_WinModel.m_LogMemo, 12);
    ui::g_Manager->m_Explain->out(1);
}

// Puts the art gallery's picture viewer away: the dummy picture back on the units and the
// viewer, and the art file released.
// 0x7100aad240
void winArtViewExit() {
    for (s32 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        Layer& unit = g_WinModel.m_ArtUnits[i];
        if (!unit.m_Parts.empty()) {
            ui::g_Manager->bindTexture(unit.m_Model->m_Obj->getG3dModel(), "Cmn_Dummy_AM", "1",
                                       nn::gfx::ResTextureFile::ResCast(ui::g_Manager->m_Files[1]));
        }
    }
    BindModel* view = g_WinModel.m_LogGallery.getPartModel("Lct_Artview");
    ui::g_Manager->bindTexture(view->m_Obj->getG3dModel(), "Cmn_Dummy_AM", "1",
                               nn::gfx::ResTextureFile::ResCast(ui::g_Manager->m_Files[1]));
    if (fs::File* art = ui::g_Manager->m_Files[2]) {
        art->m_Manager->release(art);
        ui::g_Manager->m_Files[2] = nullptr;
    }
}

// Shows the art units of row `row` of the open chapter (four to a row, from the row before):
// each with its picture and its new mark, those past the chapter's pictures hidden.
// 0x7100aad3f0
void winArtUnitsSet(WinWork* wp, s32 row) {
    if (ui::g_Manager->m_Files[2] == nullptr) {
        return;
    }
    s32 chapter = wp->artChapter;
    s32 count = wp->galleryCount;
    for (s32 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        Layer& unit = g_WinModel.m_ArtUnits[i];
        if (unit.m_Parts.empty()) {
            continue;
        }
        s32 index = i + row * 4 - 4;
        if (index < 0 || index >= count) {
            unit.refresh();
            continue;
        }
        ShowLayer(unit);
        bool seen = pouch::g_PouchData->galleryArtOpen[chapter * pouch::GALLERY_GROUP_SIZE + index];
        unit.playPartAnim("Lct_New", seen ? "Info_New_Off" : "Info_New_On", 0, false, false, false);
        if (const wld::fld::data::UIGalleryArtData* art = wld::fld::data::GetGalleryArt(wp->artChapter, index)) {
            ui::g_Manager->bindTexture(unit.m_Model->m_Obj->getG3dModel(), "Cmn_Dummy_AM", art->texture,
                                       GetArtTextures());
        }
    }
}

// Opens the art list of the chosen chapter: its title, its units from the first row with the
// cursor's selected, its scroll bar, and the chapter's art file loaded.
// 0x7100aad690
void winArtListOpen(WinWork* wp) {
    wp->galleryState = 2;
    ui::g_Manager->m_Explain->out(1);
    char button[0x40];
    std::sprintf(button, "MainMenuLog_Gallery_Btn_%02d", wp->artChapter + 1);
    g_WinModel.m_LogGallery.setText("Txt_Art_Stage_title", "MainMenuLog_Gallery_Art_Stage", button, "", "", "");
    wp->galleryCount = wld::fld::data::GetGalleryArtCount(wp->artChapter);
    for (s32 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        g_WinModel.m_ArtUnits[i].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
    }
    WinGalleryList& list = wp->artLists[wp->artChapter];
    s32 selected = list.cursor - list.top * 4 + 4;
    if (static_cast<u32>(selected) < WIN_ART_UNIT_COUNT) {
        g_WinModel.m_ArtUnits[selected].playAnim("Unit_ArtGallery_Select", 0, false, false, false);
    }
    // TODO: the scroll bar ("Lct_Scroll_Art", winScrollBar with the rows of galleryCount), the
    // viewer put away first (winArtViewExit) and the chapter's icon archive loaded into the art
    // file (Manager::loadIconFile of artChapter + 1, kept at WinWork 0x15ac).
    winArtViewExit();
    ui::g_Manager->loadIconFile(wp->artChapter + 1);
}

// Moves the cursor of the gallery's chapter buttons (two columns) by `dx` and `dy`; only the
// chapters the story has reached take it, wrapping around when `trigger` is true.
// "SE_SYS_Menu_Cursor" when it moved, "SE_SYS_Menu_Cursor_NG" when it could not (and `trigger`).
// 0x7100aadc00
s32 winGalleryCursorMove(WinWork* wp, s32 dx, s32 dy, bool trigger) {
    s32 cursor = wp->artChapter;
    s32 row = cursor / 2;
    s32 col = cursor % 2;
    s32 chapters = winGetChapter();
    s32 maxCol = chapters > 1 ? 1 : 0;
    s32 maxRow = (chapters - 1 - col) / 2;
    s32 next = cursor;
    do {
        s32 prev = next;
        if (dx != 0) {
            col += dx;
            if (col < 0) {
                col = trigger ? maxCol : 0;
            } else if (col > maxCol) {
                col = trigger ? 0 : maxCol;
            }
        }
        if (dy != 0) {
            row += dy;
            if (row < 0) {
                row = trigger ? maxRow : 0;
            } else if (row > maxRow) {
                row = trigger ? 0 : maxRow;
            }
        }
        next = row * 2 + col;
        if (next == prev) {
            break;
        }
    } while (next >= chapters);
    if (next == cursor) {
        if (trigger) {
            PlayMenuSe("SE_SYS_Menu_Cursor_NG");
        }
        return cursor;
    }
    PlayMenuSe("SE_SYS_Menu_Cursor");
    return next;
}

// The art gallery's chapter choice: the stick moves the chapter, A opens an open chapter's list,
// B closes the log's page, +/PAD_LEFT exits (-2). The chapter buttons show which chapters are open and new.
// 0x7100aade10
s32 winArtChapterMain(WinWork* wp) {
    s32 chapter = wp->artChapter;
    s32 next;
    if (wp->trigger & WIN_KEY_B) {
        g_WinWork.flags |= WIN_CLOSING;
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        PlayMenuSe("SE_SYS_Menu_Cancel");
        wp->logState = 12;
        g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
        PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        bool isNew = false;
#pragma unroll
        for (s32 i = 0; i < WIN_GALLERY_BUTTON_COUNT; i++) {
            if (IsArtChapterOpen(i)) {
                if (i < 9 ? ArtChapterHasNew(i) : !pouch::g_PouchData->isGalleryArtAllOpen(i)) {
                    isNew = true;
                    break;
                }
            }
        }
        g_WinModel.m_LogButtons[6].playPartAnim("Lct_New", isNew ? "Info_New_On" : "Info_New_Off", 0, false, false,
                                                false);
    } else if (wp->trigger & WIN_KEY_PAD_LEFT) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
        PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        return -2;
    } else if (wp->stickRepeat & WIN_KEY_STICK_UP) {
        next = winGalleryCursorMove(wp, 0, -1, (wp->repeat & WIN_KEY_STICK_UP) != 0);
        goto check_move;
    } else if (wp->stickRepeat & WIN_KEY_STICK_DOWN) {
        next = winGalleryCursorMove(wp, 0, 1, (wp->repeat & WIN_KEY_STICK_DOWN) != 0);
        goto check_move;
    } else if (wp->stickRepeat & WIN_KEY_STICK_LEFT) {
        next = winGalleryCursorMove(wp, -1, 0, (wp->repeat & WIN_KEY_STICK_LEFT) != 0);
        goto check_move;
    } else if (wp->stickRepeat & WIN_KEY_STICK_RIGHT) {
        next = winGalleryCursorMove(wp, 1, 0, (wp->repeat & WIN_KEY_STICK_RIGHT) != 0);
    check_move:
        if (next != chapter) {
            g_WinModel.m_GalleryButtons[next].playAnim(
                IsArtChapterOpen(next) ? "Btn_Common_Gallery_Select" : "Btn_Common_Gallery_Disable_Select", 1, false,
                false, false);
            g_WinModel.m_GalleryButtons[chapter].playAnim(
                IsArtChapterOpen(chapter) ? "Btn_Common_Gallery_Default" : "Btn_Common_Gallery_Disable_Default", 1,
                false, false, false);
            ArtChapterExplainSet(wp, next);
            chapter = next;
        }
    } else if (wp->trigger & WIN_KEY_A) {
        bool open = winMemoStarPieceChapterComplete(wp, chapter);
        Layer& button = g_WinModel.m_GalleryButtons[chapter];
        button.playAnim(open ? "Btn_Common_Gallery_Push" : "Btn_Common_Gallery_Disable_Push", 1, true, false, false);
        if (!open) {
            PlayMenuSe("SE_SYS_Menu_NG");
            return 0;
        }
        winArtListOpen(wp);
        PlayMenuSe("SE_SYS_Menu_ArtGallery_In");
        return 0;
    }
    gfx::lct::Locator* lct = g_WinModel.m_GalleryButtons[chapter].findLocator("Lct_C_");
    nn::util::Float3 pos =
        lct != nullptr ? lct->m_WorldPos : *reinterpret_cast<const nn::util::Float3*>(&nn::util::Vector3f::ConstantZero);
    CursorFingerSet(wp, pos.x, pos.y);
    wp->artChapter = chapter;
    return 0;
}

// Opens the art gallery's page: the chapter buttons, or the list of the open chapter once its
// art file has loaded.
// 0x7100aae8f0
s32 winArtGalleryOpen(WinWork* wp) {
    fs::File* art = ui::g_Manager->m_Files[2];
    if (art == nullptr) {
        wp->galleryState = 0;
        ui::g_Manager->m_Explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
    } else if (art->isFlag(fs::File::FLAG_READY)) {
        wp->galleryState = 2;
        g_WinModel.m_LogGallery.playAnim("MainMenu_Log_Gallery_Art_In", 1, false, false, false);
        winArtUnitsSet(wp, wp->artLists[wp->artChapter].top);
        PlayMenuSe("SE_SYS_Menu_ArtGallery_In_Board");
    }
    return 0;
}

// Marks the picture under the cursor as seen: its unit's new mark off, and the chapter button's
// off once every picture of the chapter is seen.
// 0x7100aaea10
void winArtSeenSet(WinWork* wp) {
    s32 chapter = wp->artChapter;
    WinGalleryList& list = wp->artLists[chapter];
    bool& seen = pouch::g_PouchData->galleryArtOpen[chapter * pouch::GALLERY_GROUP_SIZE + list.cursor];
    if (seen) {
        return;
    }
    seen = true;
    g_WinModel.m_ArtUnits[list.cursor - list.top * 4 + 4].playPartAnim("Lct_New", "Info_New_Off", 0, false, false,
                                                                       false);
    s32 count = wld::fld::data::GetGalleryArtCount(wp->artChapter);
    const bool* open = &pouch::g_PouchData->galleryArtOpen[wp->artChapter * pouch::GALLERY_GROUP_SIZE];
    const char* mark = "Info_New_Off";
    for (s32 i = 0; i < count; i++) {
        if (!open[i]) {
            mark = "Info_New_On";
            break;
        }
    }
    g_WinModel.m_GalleryButtons[wp->artChapter].playPartAnim("Lct_New", mark, 0, false, false, false);
}

// The art list: the stick moves the cursor over the units (four to a row), A shows the picture
// in the viewer, B goes back to the chapters and X closes the log's page (-2).
// 0x7100aaeb90
s32 winArtListMain(WinWork* wp) {
    if (wp->trigger & WIN_KEY_B) {
        winArtSeenSet(wp);
        PlayMenuSe("SE_SYS_Menu_ArtGallery_Out");
        PlayMenuSe("SE_SYS_Menu_ArtGallery_Out_Board");
        wp->galleryState = 0;
        Explain* explain = ui::g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_Ending = true;
        explain->m_Shown = true;
        g_WinModel.m_LogGallery.playAnim("MainMenu_Log_Gallery_Art_Out", 1, false, false, false);
        return 0;
    }
    if (wp->trigger & WIN_KEY_X) {
        winArtSeenSet(wp);
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
        PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        return -2;
    }
    if (wp->trigger & WIN_KEY_A) {
        g_WinWork.flags |= 0x8000;
        wp->galleryState = 3;
        wp->artZoomed = false;
        static const nn::util::Vector3f s_Zero = nn::util::Vector3f::ConstantZero;
        wp->logPos = s_Zero;
        g_WinModel.m_LogGallery.playAnim("MainMenu_Log_Gallery_Artview_In", 2, false, false, false);
        g_WinModel.m_LogGallery.playPartAnim("Lct_Artview", "Unit_Artview_In", 0, false, false, false);
        wp->artView = wld::fld::data::GetGalleryArt(wp->artChapter, wp->artLists[wp->artChapter].cursor);
        if (wp->artView != nullptr) {
            BindModel* view = g_WinModel.m_LogGallery.getPartModel("Lct_Artview");
            ui::g_Manager->bindTexture(view->m_Obj->getG3dModel(), "Cmn_Dummy_AM", wp->artView->texture,
                                       GetArtTextures());
            const nn::gfx::TextureInfo* texture = static_cast<const nn::gfx::TextureInfo*>(
                ui::g_Manager->findTexture(GetArtTextures(), wp->artView->texture));
            f32 width = static_cast<f32>(texture->GetWidth());
            f32 height = static_cast<f32>(texture->GetHeight());
            f32 fit = texture->GetWidth() <= 1920 ? 1.0f : 1920.0f / width;
            if (texture->GetHeight() > 1080) {
                fit = std::min(fit, 1080.0f / height);
            }
            gfx::lct::Locator* lct = g_WinModel.m_LogGallery.findLocator("Lct_Artview");
            lct->m_Scale->setX(fit * width);
            lct->m_Scale->setY(fit * height);
        }
        if (gfx::lct::Locator* viewLct = g_WinModel.m_LogGallery.findLocator("Lct_Artview")) {
            viewLct->m_Translate->set(wp->logPos);
        }
        if (g_WinModel.m_SystemKey.m_Model == nullptr || g_WinModel.m_SystemKey.m_Model->m_Obj->isHidden()) {
            ShowLayer(g_WinModel.m_SystemKey);
            if (g_WinModel.m_SystemKey.m_Model != nullptr) {
                g_WinModel.m_SystemKey.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 131.0f, 0.0f};
            }
        }
        g_WinModel.m_SystemKey.playAnim("Info_System_Key_TypeL", 1, false, false, false);
        g_WinModel.m_SystemKey.playAnim("Info_System_Key_In", 0, false, false, false);
        PlayMenuSe("SE_SYS_Menu_ArtGallery_Art_In");
        winArtSeenSet(wp);
        return 0;
    }
    WinGalleryList& list = wp->artLists[wp->artChapter];
    s32 count = wp->galleryCount;
    s32 cursor = list.cursor;
    s32 next = cursor;
    if (wp->stickRepeat & 0x10000) {
        if (wp->repeat & 0x10000) {
            winArtSeenSet(wp);
        }
        if (cursor <= 3) {
            s32 last = ((count - 1 < 0 ? count + 2 : count - 1) & ~3) + cursor;
            next = last < count ? last : count - 1;
        } else {
            next = cursor - 4;
        }
        if (!(wp->repeat & 0x10000) && next > cursor) {
            next = cursor;
        }
    } else if (wp->stickRepeat & 0x20000) {
        if (wp->repeat & 0x20000) {
            winArtSeenSet(wp);
        }
        next = cursor + 4;
        if (next >= count) {
            s32 lastRow = (count - 1 < 0 ? count + 2 : count - 1) & ~3;
            if (cursor >= lastRow) {
                next %= lastRow + 4;
            } else {
                next = count - 1;
            }
        }
        if (!(wp->repeat & 0x20000) && next < cursor) {
            next = cursor;
        }
    } else if (wp->stickRepeat & 0x40000) {
        if (wp->repeat & 0x40000) {
            winArtSeenSet(wp);
        }
        s32 rowBase = cursor & ~3;
        next = rowBase | ((cursor - 1) & 3);
        if (next >= count) {
            next = count - 1;
        }
        if (!(wp->repeat & 0x40000) && next > cursor) {
            next = cursor;
        }
    } else if (wp->stickRepeat & 0x80000) {
        if (wp->repeat & 0x80000) {
            winArtSeenSet(wp);
        }
        s32 rowBase = (cursor / 4) * 4;
        next = rowBase + (cursor + 1 < count ? (cursor + 1) % 4 : 0);
        if (!(wp->repeat & 0x80000) && next < cursor) {
            next = cursor;
        }
    }
    if (next != cursor) {
        PlayMenuSe("SE_SYS_Menu_Cursor_S");
        list.cursor = next;
        s32 unit = std::abs(list.top - list.row) < 2 ? next - list.top * 4 + 4 : -1;
        if (static_cast<u32>(list.selected) < WIN_ART_UNIT_COUNT) {
            g_WinModel.m_ArtUnits[list.selected].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
        }
        if (static_cast<u32>(unit) < WIN_ART_UNIT_COUNT) {
            g_WinModel.m_ArtUnits[unit].playAnim("Unit_ArtGallery_Select", 0, false, false, false);
        }
        list.selected = unit;
        while (list.cursor < list.row * 4) {
            list.row--;
        }
        while (list.cursor > (list.row * 4 | 3)) {
            list.row++;
        }
    }
    s32 curUnit = list.cursor - list.row * 4 + 4;
    Layer& shown = g_WinModel.m_ArtUnits[curUnit];
    if (shown.m_Model != nullptr && !shown.m_Model->m_Obj->isHidden()) {
        f32 x = shown.findLocator("Lct_C_") != nullptr ? shown.findLocator("Lct_C_")->m_WorldPos.x : 0.0f;
        gfx::lct::Locator* first = g_WinModel.m_LogGallery.findLocator("Lct_ArtTmb_1");
        gfx::lct::Locator* third = g_WinModel.m_LogGallery.findLocator("Lct_ArtTmb_3");
        f32 firstY = first != nullptr ? first->m_WorldPos.y : 0.0f;
        f32 rowHeight = (third != nullptr ? third->m_WorldPos.y : 0.0f) - firstY;
        f32 y = firstY + (rowHeight * static_cast<f32>(curUnit / 4) - rowHeight);
        if (wp->cursorX != x || wp->cursorY != y) {
            if (!std::isnan(x) && !std::isnan(y)) {
                if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
                    x = std::fmax(std::fmin(x, 1920.0f), -1920.0f);
                    y = std::fmax(std::fmin(y, 1080.0f), -1080.0f);
                }
                wp->cursorX = x;
                wp->cursorY = y;
            }
        }
    }
    return 0;
}

}  // namespace hud
}  // namespace ui
