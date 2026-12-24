// What the links of the background door exits (背景ドアベロ) do
// (wld::fld::maplink::ctrl::LinkBeroDoor). Most of the file is the memo and the art gallery of the pause menu.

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
#include "script/game.h"
#include "script/gor_Irai.h"
#include "script/uranaisi.h"
#include "nn/gfx/gfx_Texture.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_root.h"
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

// The hit place of a character that the case answers to.
static const s32 BERO_DOOR_HIT_PLACE = collision::hit::HIT_PLACE_BUTTON;

// FAKE: a second, kept user of the table of GetDefaultExitFunc (as in link_door.cpp).
__attribute__((used)) static const char* DefaultExitFuncUse(s32 type) {
    return GetDefaultExitFunc(type);
}

/**
 * The door is a case the player accesses (Check_Access), like a door, that runs the link's exit
 * like a bero.
 */
void LinkBeroDoor::entry(LinkNode* link) {
    cases::Check_Access::Param* param = new cases::Check_Access::Param(ACTION_BALLOON_TYPE_IN);
    cases::EntryData data;
    static cases::Check_Access s_Check;
    data.m_Check = &s_Check;
    data.m_Param.reset();
    data.m_Param = cases::any_unique(param);
    data.m_Flags = cases::Obj::FLG_LOCK;
    data.m_Name = link->nameOrNull();
    data.m_Locate = link->locateOrNull();
    data.m_Func = link->getExitFunc();
    data.m_Type = BERO_DOOR_HIT_PLACE;
    as::ScriptHandle script = g_Manager->m_GmapManager->getGmap()->m_ScriptRes.getAs<res::ResScript>()->getScript();
    // FAKE: the assignment below sets this pointer again; without this store the compiler shortens the
    // assignment.
    data.m_Script.m_Ptr = script.m_Ptr;
    data.m_Script = script;
    data.m_Callback = ExitByCase;
    g_Manager->m_CasesManager->entry(data);
    const void* arg = data.m_Arg;
    const char* name = data.m_Name;
    const char* func = data.m_Func;
    cases::Obj* obj = g_Manager->m_CasesManager->find(name, arg, func);
    if (obj != nullptr) {
        obj->m_TypeMask |= BERO_HIT_PLACES;
    }
}

LinkBeroDoor::~LinkBeroDoor() {}

}  // namespace ctrl
}  // namespace maplink
}  // namespace fld
}  // namespace wld

// The request natives' hint helpers (src/script/gor_Irai.cpp): the hint level of the
// current request worked out, and its hint's message.
namespace gor_Irai {
void PrepareHintLevel();
const char* GetHintMsg();
s32 GetProgressHintLevel();
}  // namespace gor_Irai

// ---- The pause menu log's memo and art gallery (ui::hud).
// Unknown: this code is the pause menu's (it works on g_WinModel and WinWork), not the links', but it follows
// LinkBeroDoor in the game's code; it may come from a file of its own.

namespace ui {
namespace hud {

namespace {

/** The pages of the memo (WinWork::memoPage). */
enum MemoPage {
    MEMO_PAGE_QUEST = 0,      // the request from the Trouble Center
    MEMO_PAGE_NEXT = 1,       // the fortune teller's word on the way on
    MEMO_PAGE_STARPIECE = 2,  // the star pieces she told of
    MEMO_PAGE_SHINE = 3,      // the shine sprites she told of
};

// Which of them can be turned to.
const s32 MEMO_PAGES_REQUESTS = 0;  // the request alone
const s32 MEMO_PAGES_FORTUNES = 1;  // all but the request
const s32 MEMO_PAGES_ALL = 2;

/** Plays a menu sound effect. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) inline void PlayMenuSe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

/** Stops the animation on channel `channel` of the layer's own model and puts it back to its start. */
inline void RewindAnim(Layer& layer, s32 channel) {
    if (layer.m_Parts.empty()) {
        return;
    }
    gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel].get();
    if (anim != nullptr) {
        anim->m_Speed = 0.0f;
    }
    layer.setAnimFrame(channel, 0.0f);
}

/** Starts the layer's animation `name` on `channel` from its first frame. */
inline void ResetAnim(Layer& layer, const std::string& name, s32 channel) {
    layer.playAnim(name.c_str(), channel, false, false, false);
    RewindAnim(layer, channel);
}

/** The HUD's art file as a texture archive. */
inline nn::gfx::ResTextureFile* GetArtTextures() {
    return nn::gfx::ResTextureFile::ResCast(ui::g_Manager->m_Files[2]->getData());
}

/** Shows a layer's parts again (Layer::refresh the other way round). */
inline void ShowLayer(Layer& layer) {
    for (const std::unique_ptr<BindModel>& part : layer.m_Parts) {
        part->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
    }
    if (layer.m_ScissorTop != nullptr) {
        layer.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
    if (layer.m_ScissorBottom != nullptr) {
        layer.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
    }
}

/**
 * Whether chapter `chapter` of the art gallery is open: the story has passed it and its
 * star pieces are all found; the specials need neither.
 */
inline bool IsArtChapterOpen(s32 chapter) {
    s32 current = winGetChapter();
    s32 gallery = winGetGalleryChapter();
    if (chapter + 1 < gallery || current == 10) {
        return chapter > 8 || wld::fld::data::IsStarpieceAllGot(chapter);
    }
    return false;
}

/** Whether every picture of art chapter `chapter` has been seen. */
inline bool IsArtAllSeen(s32 chapter) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    if (chapter > 8) {
        // FAKE: called through a pointer to a function with an s64, so that it stays a call.
        auto allOpen = reinterpret_cast<bool (pouch::PouchData::*)(s64)>(&pouch::PouchData::isGalleryArtAllOpen);
        return (pouch->*allOpen)(chapter);
    }
    return pouch->isGalleryArtAllOpen(chapter);
}

/** Sets the explanation of chapter `chapter` of the art gallery. */
inline void ArtChapterExplainSet(WinWork* wp, s32 chapter) {
    char label[0x20];
    std::sprintf(label, "MainMenuLog_Gallery_Btn_%02d", chapter);
    const char* text2;
    const char* text;
    if (IsArtChapterOpen(chapter)) {
        text = "msg_menu_kiroku_artgallery_open";
        // FAKE: both FAKE_VALUEs keep the texts of the two cases apart.
        FAKE_VALUE(text);
        text2 = "";
    } else {
        text = chapter == 0   ? "msg_menu_kiroku_artgallery_unopen_1"
               : chapter == 8 ? "msg_menu_kiroku_gallery_unopen_stg8"
                              : "msg_menu_kiroku_artgallery_unopen";
        text2 = "MainMenuMario_Info3_03";
        // FAKE: an empty asm hides `text2` from the optimiser.
        FAKE_VALUE(text2);
    }
    winExplainSet(wp, 0, text, label, text2, -1);
}

/** The names of the memo's page animations, by page (the request tips have their own). */
inline std::vector<std::string> MemoPageAnims(bool in) {
    std::vector<std::string> names;
    names.emplace_back("");
    names.push_back(in ? "MainMenu_Log_Memo_Next_In" : "MainMenu_Log_Memo_Next_Out");
    names.push_back(in ? "MainMenu_Log_Memo_Starpiece_Select_In" : "MainMenu_Log_Memo_Starpiece_Select_Out");
    names.push_back(in ? "MainMenu_Log_Memo_Shine_Select_In" : "MainMenu_Log_Memo_Shine_Select_Out");
    return names;
}

}  // namespace

/** Whether the list of the memo's page `page` has no rows; the two text pages have no list. */
static inline bool MemoListEmpty(const WinWork* wp, s32 page) {
    switch (page) {
    case MEMO_PAGE_STARPIECE:
        return wp->memoStarPieces.empty();
    case MEMO_PAGE_SHINE:
        return wp->memoShines.empty();
    }
    return true;
}

/**
 * Whether the memo's page `page` has more than it shows: the texts of the first two scroll, the
 * star piece and shine sprite lists hold more than 8 rows.
 */
bool winMemoCanScroll(WinWork* wp, s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return wp->memoScrollMax[0] > 0.0f;
    case MEMO_PAGE_NEXT:
        return wp->memoScrollMax[1] > 0.0f;
    case MEMO_PAGE_STARPIECE:
        return wp->memoStarPieces.size() > 8;
    case MEMO_PAGE_SHINE:
        return wp->memoShines.size() > 8;
    default:
        return false;
    }
}

/** Slides the memo's pages in up to `page` (each on channel 3 + its number). */
// FAKE: weak: it never reads its WinWork, and its callers would leave the argument out otherwise.
__attribute__((weak)) void winMemoPagesIn(WinWork* wp, s32 page) {
    if (page > 3) {
        return;
    }
    std::vector<std::string> names;
    names.emplace_back("");
    names.emplace_back("MainMenu_Log_Memo_Next_In");
    names.emplace_back("MainMenu_Log_Memo_Starpiece_Select_In");
    names.emplace_back("MainMenu_Log_Memo_Shine_Select_In");
    if (names.size() > 3) {
        for (s32 i = 0; i <= page; i++) {
            if (!names.at(i).empty()) {
                g_WinModel.m_LogMemo.playAnim(names.at(i).c_str(), i + 3, false, false, false);
            }
        }
        names.clear();
    }
}

/** Slides the memo's pages after `page` out. */
// FAKE: weak: it never reads its WinWork, and its callers would leave the argument out otherwise.
__attribute__((weak)) void winMemoPagesOut(WinWork* wp, s32 page) {
    if (page > 3) {
        return;
    }
    std::vector<std::string> names;
    names.emplace_back("");
    names.emplace_back("MainMenu_Log_Memo_Next_Out");
    names.emplace_back("MainMenu_Log_Memo_Starpiece_Select_Out");
    names.emplace_back("MainMenu_Log_Memo_Shine_Select_Out");
    if (names.size() > 3) {
        for (s32 i = page + 1; i < 4; i++) {
            if (!names.at(i).empty()) {
                g_WinModel.m_LogMemo.playAnim(names.at(i).c_str(), i + 3, false, false, false);
            }
        }
        names.clear();
    }
}

/**
 * Shows memo page `page`: the request tip of the current request at its hint level (sliding in
 * on the request's page, out on the others), and the page's scroll bar.
 */
void winMemoPageSet(WinWork* wp, s32 page) {
    wp->memoScroll = 0.0f;
    wp->memoScrollTo = 0.0f;
    if (pouch::g_Switch->getGsw("GSW_IRI_NUM") > 0) {
        gor_Irai::PrepareHintLevel();
        s32 request = pouch::g_Switch->getGsw("GSW_IRI_NUM");
        s32 level = pouch::g_Switch->getGsw("GSW_IRI_HINT_LEVEL");
        // The request tips, by request and hint level.
        std::string tip = level < 1 ? "" : gor_Irai::g_HintTips[request][level - 1];
        if (tip.size() != 0) {
            std::string anim = page != MEMO_PAGE_QUEST ? "MainMenu_Log_Memo_Quest_Tips_Out" : "MainMenu_Log_Memo_Quest_Tips_In";
            g_WinModel.m_LogMemo.playAnim(anim.c_str(), 3, false, false, false);
        }
    }
    switch (page) {
    case MEMO_PAGE_QUEST:
        g_WinModel.m_LogMemo.setAnimFrame(9, 0.0f);
        break;
    case MEMO_PAGE_NEXT:
        g_WinModel.m_LogMemo.setAnimFrame(10, 0.0f);
        break;
    case MEMO_PAGE_STARPIECE:
        if (wp->memoStarPieces.size() >= 9) {
            winMemoScrollBar(wp, "Lct_Scroll_Starpiece_Select", wp->memoStarPieceTop,
                             static_cast<s32>(wp->memoStarPieces.size()), 8);
        }
        break;
    case MEMO_PAGE_SHINE:
        if (wp->memoShines.size() >= 9) {
            winMemoScrollBar(wp, "Lct_Scroll_Shine_Select", wp->memoShineTop, static_cast<s32>(wp->memoShines.size()),
                             8);
        }
        break;
    default:
        break;
    }
}

/** The channel of the scroll arrows on memo page `page`. */
static inline s32 MemoScrollAnim(s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return 9;
    case MEMO_PAGE_NEXT:
        return 10;
    case MEMO_PAGE_STARPIECE:
        return 11;
    case MEMO_PAGE_SHINE:
        return 12;
    default:
        return 0;
    }
}

/** Whether memo page `page` is the quest's. */
static inline bool MemoPageIsQuest(s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return true;
    default:
        return false;
    }
}

/** How far the text of page `page` scrolls. */
static inline f32 MemoScrollMax(const WinWork* wp, s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return wp->memoScrollMax[0];
    case MEMO_PAGE_NEXT:
        return wp->memoScrollMax[1];
    }
    return 0.01f;
}

/**
 * The frames of a text's scroll bar: `move` where it stands and `ratio` its length, both in percent. They keep
 * the caller's values when the text is scrolled past its end.
 */
static inline void MemoScrollBarFrames(s32 scrollTo, s32 pageHeight, s32 height, s32& move, f32& ratio) {
    if (height != 0 && scrollTo < height) {
        move = std::fmin(std::fmax(scrollTo * 100.0f / height, 0.0f), 100.0f);
        s32 ratioInt = std::fmin(std::fmax(pageHeight * 100.0f / height, 0.0f), 100.0f);
        if (move + ratioInt > 100 || scrollTo + pageHeight == height) {
            ratioInt = 100 - move;
        }
        ratio = ratioInt;
    }
}

/** The text style of the body text on memo page `page`. */
static inline const char* MemoBodyStyle(s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return "MainMenuLog_Memo_Quest_Body";
    case MEMO_PAGE_NEXT:
        return "MainMenuLog_Memo_Next_Body";
    case MEMO_PAGE_STARPIECE:
        return "MainMenuLog_Memo_Starpiece_Body";
    case MEMO_PAGE_SHINE:
        return "MainMenuLog_Memo_Shine_Body";
    default:
        return "";
    }
}

/** Whether the text of page `page` (the request's or the next goal's) is longer than its window. */
static inline bool MemoTextScrolls(const WinWork* wp, s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return wp->memoScrollMax[0] > 0.0f;
    case MEMO_PAGE_NEXT:
        return wp->memoScrollMax[1] > 0.0f;
    }
    return false;
}

/** The height in pixels of memo page `page`'s text window. */
static inline s32 MemoPageHeight(s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return 490;
    case MEMO_PAGE_NEXT:
        return 630;
    case MEMO_PAGE_STARPIECE:
        return 420;
    case MEMO_PAGE_SHINE:
        return 420;
    default:
        return 0;
    }
}

/** The scroll bar's locator on memo page `page`. */
static inline std::string MemoScrollBarPart(s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return "Lct_Scroll_Quest";
    case MEMO_PAGE_NEXT:
        return "Lct_Scroll_Next";
    case MEMO_PAGE_STARPIECE:
        return "Lct_Scroll_Starpiece";
    case MEMO_PAGE_SHINE:
        return "Lct_Scroll_Shine";
    default:
        return "";
    }
}

/** The body text's node on memo page `page`. */
static inline std::string MemoBodyNode(s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return "Txt_Body_Quest";
    case MEMO_PAGE_NEXT:
        return "Txt_Body_Next";
    case MEMO_PAGE_STARPIECE:
        return "Txt_Body_Starpiece";
    case MEMO_PAGE_SHINE:
        return "Txt_Body_Shine";
    default:
        return "";
    }
}

/** The label of the body text on memo page `page`. */
static inline std::string MemoMessage(WinWork* wp, s32 page) {
    switch (page) {
    case MEMO_PAGE_QUEST:
        return wp->logMessage0;
    case MEMO_PAGE_NEXT:
        return wp->logMessage1;
    case MEMO_PAGE_STARPIECE:
        return wp->logMessage2;
    case MEMO_PAGE_SHINE:
        return wp->logMessage3;
    default:
        return "";
    }
}

/**
 * The memo's update while no list has the cursor: the page turns, the text scrolls, the request
 * tip's pages turn and B closes the log's page (-2).
 */
s32 winMemoMain(WinWork* wp) {
    bool hasRequests = pouch::g_Switch->getGswf("GSWF_IRI_1ST");
    bool fortunesOnly = !hasRequests;
    bool hasFortunes = pouch::g_Switch->getGswf("GSWF_EVT_URANAISI_FIRST");
    s32 pages = (hasRequests && hasFortunes) ? MEMO_PAGES_ALL : fortunesOnly;
    f32 prevScroll = wp->memoScroll;
    s32 page = wp->memoPage;
    s32 newPage = page;

    if (wp->trigger & WIN_KEY_B) {
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->logState = WIN_LOG_STATE_CLOSING;
        if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        }
        Explain* explain = ui::g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_HeldByMenu = true;
        explain->m_Shown = true;
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
    } else if (wp->trigger & WIN_KEY_CLOSE) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        }
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
        return -2;
    } else if (wp->stickRepeat & WIN_KEY_STICK_UP) {
        bool wrap = (wp->repeat & WIN_KEY_STICK_UP) != 0;
        s32 topPage = MEMO_PAGE_QUEST;
        switch (pages) {
        case MEMO_PAGES_REQUESTS:
            newPage = MEMO_PAGE_QUEST;
            break;
        case MEMO_PAGES_FORTUNES:
            topPage = MEMO_PAGE_NEXT;
            if (page <= MEMO_PAGE_NEXT) {
                if (wrap) {
                    newPage = MEMO_PAGE_SHINE;
                }
            } else {
                newPage = page - 1;
            }
            break;
        case MEMO_PAGES_ALL:
            if (page <= MEMO_PAGE_QUEST) {
                if (wrap) {
                    newPage = MEMO_PAGE_SHINE;
                }
            } else {
                newPage = page - 1;
            }
            break;
        }
        std::string se = newPage == topPage ? "SE_SYS_Menu_Memo_Slide_UpStop" : "SE_SYS_Menu_Memo_Slide_Up";
        if (page != newPage) {
            snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
    } else if (wp->stickRepeat & WIN_KEY_STICK_DOWN) {
        bool wrap = (wp->repeat & WIN_KEY_STICK_DOWN) != 0;
        switch (pages) {
        case MEMO_PAGES_REQUESTS:
            newPage = MEMO_PAGE_QUEST;
            break;
        case MEMO_PAGES_FORTUNES:
            if (page >= MEMO_PAGE_SHINE) {
                if (wrap) {
                    newPage = MEMO_PAGE_NEXT;
                }
            } else {
                newPage = page + 1;
            }
            break;
        case MEMO_PAGES_ALL:
            if (page >= MEMO_PAGE_SHINE) {
                if (wrap) {
                    newPage = MEMO_PAGE_QUEST;
                }
            } else {
                newPage = page + 1;
            }
            break;
        }
        std::string se = newPage == MEMO_PAGE_SHINE ? "SE_SYS_Menu_Memo_Slide_DownStop" : "SE_SYS_Menu_Memo_Slide_Down";
        if (page != newPage) {
            snd::se::Play("", se.c_str(), snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
    } else if (wp->repeat & WIN_KEY_STICK_RIGHT) {
        if (!MemoListEmpty(wp, page)) {
            wp->memoState = WIN_MEMO_STATE_LIST;
            g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_KeyAssign_Enable", 13, false, false, false);
            if (page == MEMO_PAGE_STARPIECE) {
                winMemoStarPieceSelect(wp, wp->memoStarPieceIndex - wp->memoStarPieceRow + 1);
                snd::se::Play("", "SE_SYS_Menu_Memo_Cursor_StarPiece", snd::Fade(0.0f), 0.0f, 1.0f);
            } else {
                winMemoShineSelect(wp, wp->memoShineIndex - wp->memoShineRow + 1);
                snd::se::Play("", "SE_SYS_Menu_Memo_Cursor_Shine", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            return 0;
        }
    } else if (wp->stickHold & WIN_KEY_SUBSTICK_UP) {
        if ((page == MEMO_PAGE_QUEST || page == MEMO_PAGE_NEXT) && winMemoCanScroll(wp, page)) {
            wp->memoScrollTo = std::fmaxf(wp->memoScrollTo - 30.0f, 0.0f);
        }
    } else if (wp->stickHold & WIN_KEY_SUBSTICK_DOWN) {
        if ((page == MEMO_PAGE_QUEST || page == MEMO_PAGE_NEXT) && winMemoCanScroll(wp, page)) {
            f32 max = MemoScrollMax(wp, page);
            wp->memoScrollTo = std::fminf(wp->memoScrollTo + 30.0f, max);
        }
    } else if ((wp->trigger & WIN_KEY_Y) && page == MEMO_PAGE_QUEST) {
        if (pouch::g_Switch->getGsw("GSW_IRI_NUM") >= 1) {
            std::string tip = gor_Irai::GetHintMsg();
            if (!tip.empty()) {
                s32 pages = msg::GetPageNum(tip.c_str());
                if (pages >= 2) {
                    wp->memoTipsPage = (wp->memoTipsPage + 1 < pages) ? wp->memoTipsPage + 1 : 0;
                    g_WinModel.m_LogMemo.setPartAnimFrame("Lct_Tips", 0, static_cast<f32>(wp->memoTipsPage));
                    g_WinModel.m_LogMemo.setPartText("Lct_Tips", "Txt_Body_Tips", tip.c_str(), wp->memoTipsPage);
                }
            }
        }
    }

    if ((newPage == MEMO_PAGE_QUEST || newPage == MEMO_PAGE_NEXT) && MemoTextScrolls(wp, newPage)) {
        bool quest = MemoPageIsQuest(newPage);
        s32 anim = MemoScrollAnim(newPage);
        wp->memoScroll += (wp->memoScrollTo - wp->memoScroll) * 0.6f;
        f32 scroll = wp->memoScroll;
        if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
            g_WinModel.m_LogMemo.setAnimFrame(anim, static_cast<f32>(static_cast<s32>(scroll) % 70));
        }

        s32 lines = quest ? 0 : (sys::g_Language == nn::settings::Language_German ? 2 : 1);
        f32 max = quest ? wp->memoScrollMax[0] : wp->memoScrollMax[1];
        if (max > 0.0f) {
            s32 pageHeight = quest ? 490 : 630;
            s32 height = static_cast<s32>(max + pageHeight);
            s32 move = 0;
            f32 ratio = 100.0f;
            MemoScrollBarFrames(static_cast<s32>(wp->memoScrollTo), pageHeight, height, move, ratio);

            g_WinModel.m_LogMemo.setPartAnimFrame(MemoScrollBarPart(newPage).c_str(), 3, move);
            g_WinModel.m_LogMemo.setPartAnimFrame(MemoScrollBarPart(newPage).c_str(), 2, ratio);
            s32 line = static_cast<s32>(scroll / 70.0f) + MemoPageHeight(newPage) / 70 + 1;
            math::Vec3 pos(0.0f, scroll - 70.0f, 0.0f);
            winMemoPrintText(wp, MemoBodyNode(newPage), MemoMessage(wp, newPage), pos, lines, line,
                             MemoBodyStyle(newPage), true);

            if (fabsf(wp->memoScroll - prevScroll) < 18.0f) {
                if (wp->logVoice.isValid()) {
                    snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
                }
            } else if (!wp->logVoice.isValid()) {
                wp->logVoice = snd::se::Play("", "SE_SYS_Menu_Memo_Scroll_lp", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
    }

    if (page != newPage) {
        std::string anim = "MainMenu_Log_Memo_Select_" + std::to_string(page + 1) + "to" + std::to_string(newPage + 1);
        g_WinModel.m_LogMemo.playAnim(anim.c_str(), 0, false, false, false);
        if (newPage > page) {
            winMemoPagesIn(wp, newPage);
        } else {
            winMemoPagesOut(wp, newPage);
        }
        winMemoPageSet(wp, newPage);
        page = newPage;
    }
    wp->memoPage = page;

    gfx::lct::Locator* lct = g_WinModel.m_LogMemo.findLocator("Lct_C_Category");
    nn::util::Vector3f pos = lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero;
    winCursorPosSet(wp, pos);
    return 0;
}

/** Where the title of a star piece or shine sprite goes in its text box. */
inline const math::Vec3& MemoTitlePos() {
    static const math::Vec3 s_TitlePos(nn::util::Vector3f::ConstantZero);
    return s_TitlePos;
}

/** The height of the memo locator `name` (0 without one). */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) inline f32 MemoLocatorY(const char* name) {
    gfx::lct::Locator* lct = g_WinModel.m_LogMemo.findLocator(name);
    return (lct != nullptr ? lct->m_WorldPos : nn::util::Vector3f::ConstantZero).GetY();
}

/** The push animation of the button under the cursor, if the list has scrolled to it. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) inline void MemoButtonPush(WinWork* wp, bool starPiece) {
    s32 top = starPiece ? wp->memoStarPieceTop : wp->memoShineTop;
    s32 row = starPiece ? wp->memoStarPieceRow : wp->memoShineRow;
    if (std::abs(top - row) <= 1) {
        Layer* buttons = starPiece ? g_WinModel.m_MemoStarPieceButtons : g_WinModel.m_MemoShineButtons;
        Layer& button = buttons[(starPiece ? wp->memoStarPieceIndex : wp->memoShineIndex) - top + 1];
        if (!button.m_Parts.empty()) {
            if (button.m_Model->m_SoundSignal.GetPtr() != nullptr) {
                snd::SoundSignal::StartAnime(button.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                                             button.m_Model->m_SignalTarget, "Btn_Select_Log_Memo_Push", 0);
            }
            button.m_Model->m_Obj->m_AnimSet->play("Btn_Select_Log_Memo_Push", 0, 0);
        }
    }
}

/**
 * Fills the window of the star piece or shine sprite under the cursor: its title, its text and how far that scrolls.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) inline void MemoDetailText(WinWork* wp, bool starPiece) {
    {
        std::vector<std::string>& list = starPiece ? wp->memoStarPieces : wp->memoShines;
        std::string id = list.at(starPiece ? wp->memoStarPieceIndex : wp->memoShineIndex);
        std::string label = (starPiece ? "un_starpiece_00" : "un_supercoin_00") + id;
        winMemoTextBox(wp, starPiece ? "Txt_SubTitle_Starpiece" : "Txt_SubTitle_Shine", label, MemoTitlePos(), 1, 1,
                       "MainMenuLog_Memo_List_Title");
        std::string& detailMsg = starPiece ? wp->logMessage2 : wp->logMessage3;
        detailMsg = label;
        winMemoPrintText(wp, starPiece ? "Txt_Body_Starpiece" : "Txt_Body_Shine", detailMsg,
                         math::Vec3(0.0f, -70.0f, 0.0f), 1, 6,
                         starPiece ? "MainMenuLog_Memo_Starpiece_Body" : "MainMenuLog_Memo_Shine_Body", true);
        f32 height = winMemoTextHeight(wp, starPiece ? "Txt_Body_Starpiece" : "Txt_Body_Shine", label) - 420.0f - 70.0f;
        wp->memoDetailScrollMax[starPiece ? 0 : 1] = std::fmax(height, 0.0f);
    }
}

/** As winMemoStarPieceSelect and winMemoShineSelect. */
// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) inline void MemoStarPieceSelect(s32 index) {
    s32 prev = g_WinWork.memoStarPieceCursor;
    if (index < 0 || index >= WIN_MEMO_BUTTON_COUNT) {
        if (!(prev < 0 || prev >= WIN_MEMO_BUTTON_COUNT)) {
            g_WinModel.m_MemoStarPieceButtons[prev].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
    } else {
        if (prev >= 0 && prev < WIN_MEMO_BUTTON_COUNT) {
            g_WinModel.m_MemoStarPieceButtons[prev].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
        g_WinModel.m_MemoStarPieceButtons[index].playAnim("Btn_Select_Log_Memo_Select", 0, false, false, false);
    }
    g_WinWork.memoStarPieceCursor = index;
}

// FAKE: always_inline, so that it is inlined at every use, as in the game.
__attribute__((always_inline)) inline void MemoShineSelect(s32 index) {
    s32 prev = g_WinWork.memoShineCursor;
    if (index < 0 || index >= WIN_MEMO_BUTTON_COUNT) {
        if (!(prev < 0 || prev >= WIN_MEMO_BUTTON_COUNT)) {
            g_WinModel.m_MemoShineButtons[prev].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
    } else {
        if (prev >= 0 && prev < WIN_MEMO_BUTTON_COUNT) {
            g_WinModel.m_MemoShineButtons[prev].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
        g_WinModel.m_MemoShineButtons[index].playAnim("Btn_Select_Log_Memo_Select", 0, false, false, false);
    }
    g_WinWork.memoShineCursor = index;
}

/**
 * The memo's star piece and shine sprite lists while one has the cursor: the cursor's moves, A
 * opening the window of the piece or sprite chosen, B giving the cursor back.
 */
s32 winMemoListMain(WinWork* wp) {
    bool starPiece = wp->memoPage == MEMO_PAGE_STARPIECE;
    f32 scrollV;
    s32 index;
    s32 row;
    const char* row2Name;
    const char* row1Name0;
    if (starPiece) {
        index = wp->memoStarPieceIndex;
        row = wp->memoStarPieceRow;
        scrollV = wp->memoStarPieceScroll;
        row2Name = "Lct_Btn_Starpiece_2";
        row1Name0 = "Lct_Btn_Starpiece_1";
    } else {
        index = wp->memoShineIndex;
        row = wp->memoShineRow;
        scrollV = wp->memoShineScroll;
        row2Name = "Lct_Btn_Shine_2";
        row1Name0 = "Lct_Btn_Shine_1";
    }
    f32 row2Y = MemoLocatorY(row2Name);
    f32 row1Y = MemoLocatorY(row1Name0);

    // Whether the list has come to rest at its row.
    bool settled = fabsf(scrollV - static_cast<f32>(row) * roundf(row2Y - row1Y)) < 25.0f;
    s32 number;  // the row under the cursor, counted from 1
    s32 nextIndex;
    s32 top;
    if (wp->trigger & WIN_KEY_B) {
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->logState = WIN_LOG_STATE_CLOSING;
        if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        }
        Explain* explain = ui::g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_HeldByMenu = true;
        explain->m_Shown = true;
        goto keep;
    } else if (wp->trigger & WIN_KEY_CLOSE) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        }
        // FAKE: keeps this return one block.
        FAKE_BARRIER();
        return -2;
    } else if (settled && (wp->trigger & WIN_KEY_A)) {
        wp->memoState = WIN_MEMO_STATE_DETAIL;
        if (starPiece) {
            MemoButtonPush(wp, true);
            MemoDetailText(wp, true);
            g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Starpiece_In", 7, false, false, false);
            if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
                g_WinModel.m_LogMemo.setAnimFrame(11, 0.0f);
            }
            std::string anim = (wp->memoDetailScrollMax[0] > 0.0f) ? "Scroll_Log_Memo_On" : "Scroll_Log_Memo_Off";
            g_WinModel.m_LogMemo.playPartAnim(std::string("Lct_Scroll_Starpiece").c_str(), anim.c_str(), 1, false, false, false);
            g_WinModel.m_LogMemo.findLocator("Lct_C_Starpiece");
            snd::se::Play("", "SE_SYS_Menu_Memo_StarPiece_Window_Open", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            MemoButtonPush(wp, false);
            MemoDetailText(wp, false);
            g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Shine_In", 8, false, false, false);
            if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
                g_WinModel.m_LogMemo.setAnimFrame(12, 0.0f);
            }
            std::string anim = (wp->memoDetailScrollMax[1] > 0.0f) ? "Scroll_Log_Memo_On" : "Scroll_Log_Memo_Off";
            g_WinModel.m_LogMemo.playPartAnim(std::string("Lct_Scroll_Shine").c_str(), anim.c_str(), 1, false, false, false);
            g_WinModel.m_LogMemo.findLocator("Lct_C_Shine");
            snd::se::Play("", "SE_SYS_Menu_Memo_Shine_Window_Open", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        return 0;
    } else if (wp->stickRepeat & WIN_KEY_STICK_LEFT) {
        wp->memoState = WIN_MEMO_STATE_PAGE;
        g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_KeyAssign_Disable", 13, false, false, false);
        if (starPiece) {
            MemoStarPieceSelect(-1);
        } else {
            MemoShineSelect(-1);
        }
        snd::se::Play("", "SE_SYS_Menu_Memo_Cursor_Out", snd::Fade(0.0f), 0.0f, 1.0f);
        return 0;
    } else {
        if (wp->stickRepeat & WIN_KEY_STICK_UP) {
            s32 count = static_cast<s32>(starPiece ? wp->memoStarPieces.size() : wp->memoShines.size());
            bool step = (wp->repeat & WIN_KEY_STICK_UP) || index > 0;
            nextIndex = index - step;
            if (nextIndex < 0) {
                nextIndex = count - 1;
            }
        } else if (wp->stickRepeat & WIN_KEY_STICK_DOWN) {
            s32 count = static_cast<s32>(starPiece ? wp->memoStarPieces.size() : wp->memoShines.size());
            bool step = (wp->repeat & WIN_KEY_STICK_DOWN) || index < count - 1;
            nextIndex = index + step;
            if (nextIndex >= count) {
                nextIndex = 0;
            }
        } else if (wp->stickRepeat & WIN_KEY_PAD_RIGHT) {
            s32 count = static_cast<s32>(starPiece ? wp->memoStarPieces.size() : wp->memoShines.size());
            nextIndex = index + 5;
            if ((wp->repeat & WIN_KEY_PAD_RIGHT) && index == count - 1) {
                nextIndex = 0;
            } else if (nextIndex >= count) {
                nextIndex = count - 1;
            }
        } else {
            goto keep;
        }
        // FAKE: keeps `index` apart from an equal `nextIndex` below.
        FAKE_VALUE(index);
        top = starPiece ? wp->memoStarPieceTop : wp->memoShineTop;
        if (nextIndex != index) {
            snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
            number = nextIndex + 1;
            s32 selected = std::abs(top - row) > 1 ? -1 : number - top;
            if (starPiece) {
                MemoStarPieceSelect(selected);
            } else {
                MemoShineSelect(selected);
            }
            index = nextIndex;
        } else {
            index = nextIndex;
        keep:
            number = index + 1;
        }
    }

    s32 newRow = row;
    if (index < row) {
        newRow = index;
    } else if (index > row + 7) {
        newRow = index - 7;
    }
    s32 btnRow = number - newRow;
    Layer& button = !starPiece ? g_WinModel.m_MemoShineButtons[btnRow] : g_WinModel.m_MemoStarPieceButtons[btnRow];
    gfx::lct::Locator* btnLct = button.findLocator("Lct_C_");
    f32 cx = (btnLct != nullptr ? btnLct->m_WorldPos : nn::util::Vector3f::ConstantZero).GetX();
    const char* row2Name1 = starPiece ? "Lct_Btn_Starpiece_2" : "Lct_Btn_Shine_2";
    const char* row1Name = starPiece ? "Lct_Btn_Starpiece_1" : "Lct_Btn_Shine_1";
    f32 height = roundf(MemoLocatorY(row2Name1) - MemoLocatorY(row1Name));
    f32 cy = height * static_cast<f32>(btnRow) - height;
    // FAKE: keeps `cy` first in the sum.
    FAKE_VALUE_FP(cy);
    cy += MemoLocatorY(row1Name);
    winCursorPosSet(wp, math::Vec3(cx, cy, 0.0f));
    if (starPiece) {
        wp->memoStarPieceIndex = index;
        wp->memoStarPieceRow = newRow;
    } else {
        wp->memoShineIndex = index;
        wp->memoShineRow = newRow;
    }
    return 0;
}

/**
 * The window of a star piece or shine sprite: the sticks scroll its text, B closes it, + or - the pause
 * menu (-2).
 */
s32 winMemoDetailMain(WinWork* wp) {
    s32 page = wp->memoPage;
    bool starPiece = page == MEMO_PAGE_STARPIECE;
    f32 max = starPiece ? wp->memoDetailScrollMax[0] : wp->memoDetailScrollMax[1];
    if (wp->trigger & WIN_KEY_B) {
        wp->memoState = WIN_MEMO_STATE_LIST;
        g_WinWork.flags &= static_cast<u16>(~WIN_CURSOR_HIDDEN);
        wp->memoScroll = 0.0f;
        wp->memoScrollTo = 0.0f;
        wp->memoDetailScrollMax[0] = 0.0f;
        wp->memoDetailScrollMax[1] = 0.0f;
        if (starPiece) {
            g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Starpiece_Out", 7, false, false, false);
            snd::se::Play("", "SE_SYS_Menu_Memo_StarPiece_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            g_WinModel.m_LogMemo.playAnim("MainMenu_Log_Memo_Shine_Out", 8, false, false, false);
            snd::se::Play("", "SE_SYS_Menu_Memo_Shine_Window_Close", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
        return 0;
    }
    if (wp->trigger & WIN_KEY_CLOSE) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
            g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
            PlayMenuSe("SE_SYS_Menu_Record_Window_Out");
        }
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
        return -2;
    }
    if (wp->stickHold & (WIN_KEY_SUBSTICK_UP | WIN_KEY_STICK_UP | WIN_KEY_PAD_UP)) {
        wp->memoScrollTo = std::fmaxf(wp->memoScrollTo - 30.0f, 0.0f);
    } else if (wp->stickHold & (WIN_KEY_SUBSTICK_DOWN | WIN_KEY_STICK_DOWN | WIN_KEY_PAD_DOWN)) {
        wp->memoScrollTo = std::fminf(wp->memoScrollTo + 30.0f, max);
    }
    if (!(max > 0.0f)) {
        return 0;
    }
    f32 prevScroll = wp->memoScroll;
    f32 scroll = prevScroll + (wp->memoScrollTo - prevScroll) * 0.6f;
    wp->memoScroll = scroll;
    if (!g_WinModel.m_LogMemo.m_Parts.empty()) {
        g_WinModel.m_LogMemo.setAnimFrame(starPiece ? 11 : 12, static_cast<f32>(static_cast<s32>(scroll) % 70));
    }

    s32 pageHeight = MemoPageHeight(page);
    s32 scrollTo = static_cast<s32>(wp->memoScrollTo);
    s32 height = static_cast<s32>(max + pageHeight);
    f32 move = 0.0f;
    f32 ratio = 100.0f;
    if (height != 0 && scrollTo < height) {
        s32 moveInt = std::fmin(std::fmax(scrollTo * 100.0f / height, 0.0f), 100.0f);
        s32 ratioInt = std::fmin(std::fmax(pageHeight * 100.0f / height, 0.0f), 100.0f);
        if (moveInt + ratioInt > 100 || scrollTo + pageHeight == height) {
            ratioInt = 100 - moveInt;
        }
        move = moveInt;
        ratio = ratioInt;
    }

    g_WinModel.m_LogMemo.setPartAnimFrame(MemoScrollBarPart(page).c_str(), 3, move);
    g_WinModel.m_LogMemo.setPartAnimFrame(MemoScrollBarPart(page).c_str(), 2, ratio);
    s32 lines = static_cast<s32>(scroll / 70.0f) + MemoPageHeight(page) / 70 + 1;
    math::Vec3 pos(0.0f, scroll - 70.0f, 0.0f);
    const char* style = page == MEMO_PAGE_SHINE ? "MainMenuLog_Memo_Shine_Body" : "MainMenuLog_Memo_Starpiece_Body";
    winMemoPrintText(wp, MemoBodyNode(page), MemoMessage(wp, page), pos, 1, lines,
                     style, true);

    if (fabsf(wp->memoScroll - prevScroll) < 18.0f) {
        if (wp->logVoice.isValid()) {
            snd::se::Stop(wp->logVoice, snd::Fade(0.0f));
        }
    } else if (!wp->logVoice.isValid()) {
        wp->logVoice = snd::se::Play("", "SE_SYS_Menu_Memo_Scroll_lp", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    return 0;
}

/** Gives the fortunes loaded by uranaisi::DataAlloc back (the script function DataFree). */
static void FreeFortuneData() {
    uranaisi::Data& data = uranaisi::g_Data;
    if (data.m_Entries != nullptr) {
        g_ScriptAllocator.Free(data.m_Entries);
        data.m_Entries = nullptr;
        data.m_Count = 0;
        data.m_Prefix = nullptr;
        data.m_Label = nullptr;
        data.m_Index = 0;
    }
}

/**
 * How many fortunes of the collection `prefix` ("un_starpiece" or "un_supercoin") the fortune
 * teller has told, from the loaded data.
 */
static s32 CountFortunesRead(const char* prefix) {
    s32 count = 0;
    for (s32 i = 0; i < uranaisi::g_Data.m_Count; i++) {
        char label[0x40];
        std::sprintf(label, "%s_%04d", prefix, uranaisi::g_Data.m_Entries[i].m_No);
        count += msg::GetReadFlag(label) ? 1 : 0;
    }
    return count;
}

/**
 * The label of the next goal's fortune ("%s_%04d" by uranaisi's data prefix) when `number` is the
 * loaded fortune's, else "".
 */
static as::string NextFortuneLabel(s32 number) {
    if (number == uranaisi::g_Data.m_Entries[0].m_No) {
        char label[0x80];
        std::sprintf(label, "%s_%04d", uranaisi::g_Data.m_Prefix, number);
        return as::string(label);
    }
    return as::string("");
}

/**
 * Sets the memo page up: the request's texts and tip, the fortune teller's next goal, the lists
 * of the star pieces and shine sprites told about and not found yet, and the pages' scroll bars;
 * then shows page memoPage (the fortunes alone before the first request, the requests alone before
 * the first fortune).
 */
void winMemoSetup(WinWork* wp) {
    bool hasRequests = pouch::g_Switch->getGswf("GSWF_IRI_1ST");
    // As one of MEMO_PAGES_*, when not both are open.
    bool fortunesOnly = !hasRequests;
    bool hasFortunes = pouch::g_Switch->getGswf("GSWF_EVT_URANAISI_FIRST");
    s32 pages = (hasRequests && hasFortunes) ? MEMO_PAGES_ALL : fortunesOnly;
    wp->memoState = WIN_MEMO_STATE_PAGE;
    wp->memoPage = MEMO_PAGE_QUEST;
    Layer* layer = &g_WinModel.m_LogMemo;
    wp->memoScroll = 0.0f;
    wp->memoScrollTo = 0.0f;
    wp->memoScrollMax[0] = 0.0f;
    wp->memoScrollMax[1] = 0.0f;
    wp->memoDetailScrollMax[0] = 0.0f;
    wp->memoDetailScrollMax[1] = 0.0f;
    wp->memoStarPieces.clear();
    wp->memoStarPieceIndex = 0;
    wp->memoStarPieceCursor = 0;
    wp->memoStarPieceTop = 0;
    wp->memoStarPieceRow = 0;
    wp->memoStarPieceScroll = 0.0f;
    wp->memoShines.clear();
    wp->memoShineIndex = 0;
    wp->memoShineCursor = 0;
    wp->memoShineTop = 0;
    wp->memoShineRow = 0;
    wp->memoShineScroll = 0.0f;
    wp->memoTipsPage = 0;
    wp->logMessage0 = "";
    wp->logMessage1 = "";
    wp->logMessage2 = "";
    wp->logMessage3 = "";
    wp->memoPage = pages == MEMO_PAGES_FORTUNES ? MEMO_PAGE_NEXT : MEMO_PAGE_QUEST;

    std::string anim = "MainMenu_Log_Memo_Select_" + std::to_string(wp->memoPage + 1);
    layer->playAnim(anim.c_str(), 0, false, false, false);
    layer->playAnim("MainMenu_Log_Memo_KeyAssign_Disable", 13, false, false, false);
    winMemoPagesIn(wp, wp->memoPage);
    winMemoPagesOut(wp, wp->memoPage);
    anim = pages == MEMO_PAGES_REQUESTS   ? "MainMenu_Log_Memo_Open_QuestOnly"
           : pages == MEMO_PAGES_FORTUNES ? "MainMenu_Log_Memo_Open_FortuneOnly"
                                          : "MainMenu_Log_Memo_Open_All";
    layer->playAnim(anim.c_str(), 1, false, false, false);

    // The request: its contents, client and help ("irai_contents_%02d", "irai_client_%02d",
    // "irai_help_%02d" by GSW_IRI_NUM).
    s32 request = pouch::g_Switch->getGsw("GSW_IRI_NUM");
    if (request >= 1) {
        char label[0x40];
        std::sprintf(label, "irai_contents_%02d", request);
        setLayerText(&g_WinModel.m_LogMemo, "Txt_SubTitle_Quest", label);
        std::sprintf(label, "irai_client_%02d", request);
        setLayerText(&g_WinModel.m_LogMemo, "Txt_Client_Quest", label);
        std::string node = "Txt_Body_Quest";
        std::sprintf(label, "irai_help_%02d", request);
        wp->logMessage0 = label;
        winMemoPrintText(wp, node, wp->logMessage0, math::Vec3(0.0f, -70.0f, 0.0f), 0, 7,
                         "MainMenuLog_Memo_Quest_Body", true);
        f32 height = winMemoTextHeight(wp, node, label) - 490.0f;
        wp->memoScrollMax[0] = std::fmax(height, 0.0f);
    }

    // The tip of the request's hint level, sliding in on the requests' page; with its page count,
    // the page shown and a check mark when the hint is the latest.
    {
        gor_Irai::PrepareHintLevel();
        s32 tipRequest = pouch::g_Switch->getGsw("GSW_IRI_NUM");
        s32 level = pouch::g_Switch->getGsw("GSW_IRI_HINT_LEVEL");
        std::string tip = level < 1 ? "" : gor_Irai::g_HintTips[tipRequest][level - 1];
        anim = request >= 1 && tip.size() != 0 && wp->memoPage == MEMO_PAGE_QUEST ? "MainMenu_Log_Memo_Quest_Tips_In"
                                                                                  : "MainMenu_Log_Memo_Quest_Tips_Out";
        layer->playAnim(anim.c_str(), 3, false, false, false);
        if (tip.size() != 0) {
            s32 tipPages = msg::GetPageNum(tip.c_str());
            layer->playPartAnim("Lct_Tips", "Unit_Memo_Tips_PageMax", 1, false, false, false);
            layer->setPartAnimSpeed("Lct_Tips", 1, 0.0f);
            layer->setPartAnimFrame("Lct_Tips", 1, static_cast<f32>(tipPages));
            layer->playPartAnim("Lct_Tips", "Unit_Memo_Tips_PageProgress", 0, false, false, false);
            layer->setPartAnimSpeed("Lct_Tips", 0, 0.0f);
            layer->setPartAnimFrame("Lct_Tips", 0, static_cast<f32>(wp->memoTipsPage));
            layer->setPartText("Lct_Tips", "Txt_Body_Tips", tip.c_str(), wp->memoTipsPage);
            gor_Irai::PrepareHintLevel();
            s32 current = pouch::g_Switch->getGsw("GSW_IRI_HINT_LEVEL");
            layer->playPartAnim("Lct_Tips",
                                current == gor_Irai::GetProgressHintLevel() ? "Unit_Memo_Tips_Check_Off"
                                                                            : "Unit_Memo_Tips_Check_On",
                                2, false, false, false);
        }
    }

    // The next goal: the fortune of uranaisi's data for GSW_URANAI_NEXT_NUM ("%s_%04d"), unless
    // the story is past STG8_END; printed as "MainMenuLog_Memo_Next_Body".
    bool hasNext = false;
    // FAKE: CompareNo works on the global pouch and never reads its object.
    const pouch::GswEvent* progress;
    if (progress->CompareNo(as::string("STG8_END").c_str()) == -1) {
        as::string prefix("un_next");
        uranaisi::DataAlloc(MODE_NEXT, prefix);
        std::string next = "";
        if (uranaisi::g_Data.m_Count == 1) {
            next = NextFortuneLabel(pouch::g_Switch->getGsw("GSW_URANAI_NEXT_NUM")).c_str();
        }
        if (next.size() != 0) {
            std::string node = "Txt_Body_Next";
            wp->logMessage1 = next;
            // German needs two lines more.
            winMemoPrintText(wp, node, wp->logMessage1, math::Vec3(0.0f, -70.0f, 0.0f),
                             sys::g_Language == nn::settings::Language_German ? 2 : 1, 9, "MainMenuLog_Memo_Next_Body",
                             true);
            f32 offset = static_cast<f32>(sys::g_Language == nn::settings::Language_German ? 2 : 1) * -70.0f;
            wp->memoScrollMax[1] = std::fmax(winMemoTextHeight(wp, node, next) - 630.0f + offset, 0.0f);
            hasNext = true;
        }
        FreeFortuneData();
    }

    // The star pieces and shine sprites the fortune teller told about and the player has not
    // found: the numbers (the last two characters of the fortune's read label) whose flag
    // ("GSWF_STARPIECE_" or "GSWF_SHINE_" + number) is not set.
    bool anyStarPiece = false;
    {
        as::string prefix("un_starpiece");
        uranaisi::DataAlloc(MODE_STARPIECE, prefix);
        s32 told = CountFortunesRead("un_starpiece");
        for (s32 i = 0; i < told; i++) {
            std::string label = uranaisi::GetStarpieceReadLabel(i).c_str();
            if (label != "") {
                std::string number = label.substr(label.size() - 2, 2);
                std::string flag = "GSWF_STARPIECE_" + number;
                if (!pouch::g_Switch->getGswf(flag.c_str())) {
                    wp->memoStarPieces.emplace_back(number);
                    anyStarPiece = true;
                }
            }
        }
        FreeFortuneData();
    }
    bool anyShine = false;
    {
        as::string prefix("un_supercoin");
        uranaisi::DataAlloc(MODE_SUPERCOIN, prefix);
        s32 told = CountFortunesRead("un_supercoin");
        for (s32 i = 0; i < told; i++) {
            std::string label = uranaisi::GetSupercoinReadLabel(i).c_str();
            if (label != "") {
                std::string number = label.substr(label.size() - 2, 2);
                std::string flag = "GSWF_SHINE_" + number;
                if (!pouch::g_Switch->getGswf(flag.c_str())) {
                    wp->memoShines.emplace_back(number);
                    anyShine = true;
                }
            }
        }
        FreeFortuneData();
    }

    // Which of the request, goal, star piece and shine sprite windows have something to show.
    anim = "MainMenu_Log_Memo_Category_";
    anim += request > 0 ? "1" : "0";
    anim += hasNext ? "1" : "0";
    anim += anyStarPiece ? "1" : "0";
    anim += anyShine ? "1" : "0";
    layer->playAnim(anim.c_str(), 2, false, false, false);
    layer->playAnim("MainMenu_Log_Memo_Starpiece_Out", 7, true, true, false);
    layer->playAnim("MainMenu_Log_Memo_Shine_Out", 8, true, true, false);

    // The scroll bars of the pages and lists put back (the lists' only when they have more than
    // the 8 rows shown).
    auto winMemoScrollBarReset = [&](const std::string& part, const std::string& anim, bool on) {
        layer->playPartAnim(part.c_str(), anim.c_str(), 0, false, false, false);
        layer->playPartAnim(part.c_str(), on ? "Scroll_Log_Memo_On" : "Scroll_Log_Memo_Off", 1, false, false, false);
        layer->playPartAnim(part.c_str(), "Scroll_Log_Memo_Move", 3, false, false, false);
        layer->setPartAnimSpeed(part.c_str(), 3, 0.0f);
        layer->setPartAnimFrame(part.c_str(), 3, 0.0f);
        layer->playPartAnim(part.c_str(), "Scroll_Log_Memo_Ratio", 2, false, false, false);
        layer->setPartAnimSpeed(part.c_str(), 2, 0.0f);
    };
    winMemoScrollBarReset("Lct_Scroll_Quest", "Scroll_Log_Memo_Size_M", wp->memoScrollMax[0] > 0.0f);
    winMemoScrollBarReset("Lct_Scroll_Next", "Scroll_Log_Memo_Size_L", wp->memoScrollMax[1] > 0.0f);
    layer->playPartAnim("Lct_Scroll_Starpiece_Select",
                        wp->memoStarPieces.size() > 8 ? "Scroll_L_Type_Log_Memo" : "Scroll_L_Off", 0, false, false,
                        false);
    layer->playPartAnim("Lct_Scroll_Shine_Select", wp->memoShines.size() > 8 ? "Scroll_L_Type_Log_Memo" : "Scroll_L_Off",
                        0, false, false, false);
    winMemoScrollBarReset("Lct_Scroll_Starpiece", "Scroll_Log_Memo_Size_S", false);
    winMemoScrollBarReset("Lct_Scroll_Shine", "Scroll_Log_Memo_Size_S", false);
    winMemoPageSet(wp, wp->memoPage);
}

/**
 * Opens the memo page: the lists' buttons from their first rows shown, the selected button of
 * the list that has the cursor, the line animations and the explanation's window out.
 */
void winMemoOpen(WinWork* wp) {
    wp->logState = WIN_LOG_STATE_MEMO;
    winLogMemoOpen(wp);
    if (!wp->memoStarPieces.empty()) {
        winMemoStarPieceButtonsUpdate(wp, wp->memoStarPieceTop);
    }
    if (!wp->memoShines.empty()) {
        winMemoShineButtonsUpdate(wp, wp->memoShineTop);
    }
    if (wp->memoState == WIN_MEMO_STATE_LIST) {
        if (wp->memoPage == MEMO_PAGE_STARPIECE) {
            u32 selected = wp->memoStarPieceIndex - wp->memoStarPieceRow + 1;
            s32 cursor = g_WinWork.memoStarPieceCursor;
            if (selected >= WIN_MEMO_BUTTON_COUNT) {
                if (cursor < 0 || cursor >= WIN_MEMO_BUTTON_COUNT) {
                } else {
                    g_WinModel.m_MemoStarPieceButtons[cursor].playAnim("Btn_Select_Log_Memo_Default", 0, false, false,
                                                                       false);
                }
            } else {
                if (cursor >= 0 && cursor < WIN_MEMO_BUTTON_COUNT) {
                    g_WinModel.m_MemoStarPieceButtons[cursor].playAnim("Btn_Select_Log_Memo_Default", 0, false, false,
                                                                       false);
                }
                g_WinModel.m_MemoStarPieceButtons[selected].playAnim("Btn_Select_Log_Memo_Select", 0, false, false,
                                                                     false);
            }
            g_WinWork.memoStarPieceCursor = selected;
        } else {
            u32 selected = wp->memoShineIndex - wp->memoShineRow + 1;
            s32 cursor = g_WinWork.memoShineCursor;
            if (selected >= WIN_MEMO_BUTTON_COUNT) {
                if (cursor < 0 || cursor >= WIN_MEMO_BUTTON_COUNT) {
                } else {
                    g_WinModel.m_MemoShineButtons[cursor].playAnim("Btn_Select_Log_Memo_Default", 0, false, false,
                                                                   false);
                }
            } else {
                if (cursor >= 0 && cursor < WIN_MEMO_BUTTON_COUNT) {
                    g_WinModel.m_MemoShineButtons[cursor].playAnim("Btn_Select_Log_Memo_Default", 0, false, false,
                                                                   false);
                }
                g_WinModel.m_MemoShineButtons[selected].playAnim("Btn_Select_Log_Memo_Select", 0, false, false, false);
            }
            g_WinWork.memoShineCursor = selected;
        }
    }
    wp->memoScroll = 0.0f;
    wp->memoScrollTo = 0.0f;
    // The pages' line animations, each stopped at its start.
    ResetAnim(g_WinModel.m_LogMemo, "MainMenu_Log_Memo_Quest_Line_Loop", 9);
    ResetAnim(g_WinModel.m_LogMemo, "MainMenu_Log_Memo_Next_Line_Loop", 10);
    ResetAnim(g_WinModel.m_LogMemo, "MainMenu_Log_Memo_Starpiece_Line_Loop", 11);
    ResetAnim(g_WinModel.m_LogMemo, "MainMenu_Log_Memo_Shine_Line_Loop", 12);
    ui::g_Manager->m_Explain->out(1);
}

/**
 * Puts the art gallery's picture viewer away: the dummy picture back on the units and the
 * viewer, and the art file released.
 */
// FAKE: weak: it never reads its WinWork, and its callers would leave the argument out otherwise.
__attribute__((weak)) void winArtViewExit(WinWork*) {
    Layer* unit = g_WinModel.m_ArtUnits;
    for (size_t i = 0; i < WIN_ART_UNIT_COUNT; i++, unit++) {
        if (!unit->m_Parts.empty()) {
            ui::g_Manager->bindTexture(unit->m_Model->m_Obj->getG3dModel(), "Cmn_Dummy_AM", "1",
                                       nn::gfx::ResTextureFile::ResCast(ui::g_Manager->m_Files[1]->getData()));
        }
    }
    ui::g_Manager->bindTexture(g_WinModel.m_LogGallery.getPartModel("Lct_Artview")->m_Obj->getG3dModel(),
                               "Cmn_Dummy_AM", "1",
                               nn::gfx::ResTextureFile::ResCast(ui::g_Manager->m_Files[1]->getData()));
    ui::hud::Manager* manager = ui::g_Manager;
    if (fs::File* art = manager->m_Files[2]) {
        art->m_Manager->release(art);
        manager->m_Files[2] = nullptr;
    }
}

/** Whether picture `slot` of the art gallery is open. */
// FAKE: the seen flag read through a PouchStatus reference parameter.
static inline bool ArtOpen(const pouch::PouchStatus& status, s64 slot) {
    return status.galleryArtOpen[slot];
}

/**
 * Shows the art units of row `row` of the open chapter (four to a row, from the row before):
 * each with its picture and its new mark, those past the chapter's pictures hidden.
 */
void winArtUnitsSet(WinWork* wp, s32 row) {
    if (ui::g_Manager->m_Files[2] == nullptr) {
        return;
    }
    s32 chapter = wp->artChapter;
    s32 count = wp->galleryCount;
    s64 base = row * 4 - 4;
    for (s64 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        Layer& unit = g_WinModel.m_ArtUnits[i];
        if (unit.m_Parts.empty()) {
            continue;
        }
        s64 index = i + base;
        if (index < 0 || index >= count) {
            unit.hide();
            continue;
        }
        ShowLayer(unit);
        bool seen = ArtOpen(*pouch::g_PouchData, chapter * pouch::GALLERY_GROUP_SIZE + index);
        unit.playPartAnim("Lct_New", seen ? "Info_New_Off" : "Info_New_On", 0, false, false, false);
        if (const wld::fld::data::UIGalleryArtData* art = wld::fld::data::GetGalleryArt(wp->artChapter, index)) {
            ui::g_Manager->bindTexture(unit.m_Model->m_Obj->getG3dModel(), "Cmn_Dummy_AM", art->texture,
                                       GetArtTextures());
        }
    }
}

/**
 * Opens the art list of the chosen chapter: its title, its units from the first row with the
 * cursor's selected, its scroll bar, and the chapter's art file loaded (the viewer put away
 * first when another chapter's file is loaded).
 */
void winArtListOpen(WinWork* wp) {
    wp->galleryState = WIN_ART_STATE_LOAD;
    s32 chapter = wp->artChapter;
    ui::g_Manager->m_Explain->out(1);
    char button[0x40];
    std::sprintf(button, "MainMenuLog_Gallery_Btn_%02d", chapter);
    g_WinModel.m_LogGallery.setText("Txt_Art_Stage_title", "MainMenuLog_Gallery_Art_Stage", button, nullptr, nullptr, nullptr);
    wp->galleryCount = wld::fld::data::GetGalleryArtCount(chapter);
    WinGalleryList& list = wp->artLists[wp->artChapter];
    s32 cursor = list.cursor;
    s32 top = list.top;
    s32 row = list.row;
    for (s32 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        if (!g_WinModel.m_ArtUnits[i].m_Parts.empty()) {
            g_WinModel.m_ArtUnits[i].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
        }
    }
    u32 selected = cursor - row * 4 + 4;
    u32 previous = wp->artLists[wp->artChapter].selected;
    if (selected >= WIN_ART_UNIT_COUNT) {
        if (!(previous >= WIN_ART_UNIT_COUNT)) {
            g_WinModel.m_ArtUnits[previous].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
        }
    } else {
        if (previous < WIN_ART_UNIT_COUNT) {
            g_WinModel.m_ArtUnits[previous].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
        }
        g_WinModel.m_ArtUnits[selected].playAnim("Unit_ArtGallery_Select", 0, false, false, false);
    }
    wp->artLists[wp->artChapter].selected = selected;
    s32 rows = (wp->galleryCount - 1) / 4 + 1;
    winScrollBar(g_WinModel.m_LogGallery.findPartModel("Lct_Scroll_Art"), top, rows, 1, "Scroll_L");
    if (ui::g_Manager->m_Files[2] != nullptr) {
        if (wp->artSelected != chapter) {
            winArtViewExit(wp);
            ui::g_Manager->loadIconFile(chapter);
        }
    } else {
        ui::g_Manager->loadIconFile(chapter);
    }
    wp->artSelected = chapter;
}

/**
 * Moves the cursor of the gallery's chapter buttons (two columns) by `dx` and `dy`; only the
 * chapters the story has reached take it, wrapping around when `trigger` is true.
 * "SE_SYS_Menu_Cursor" when it moved, "SE_SYS_Menu_Cursor_NG" when it could not (and `trigger`).
 */
s32 winGalleryCursorMove(WinWork* wp, s32 dx, s32 dy, bool trigger) {
    s32 cursor = wp->artChapter;
    s32 row = cursor / 2;
    s32 col = cursor % 2;
    s32 chapters = winGetChapter();
    s32 maxCol = chapters > 1 ? 1 : 0;
    s32 maxRow = (chapters - col - 1) / 2;
    s32 next = cursor;
    s32 prev = cursor;
    do {
        if (dx != 0) {
            s32 to = col + dx;
            col = to < 0 ? (trigger ? maxCol : 0) : (to > maxCol ? (trigger ? 0 : maxCol) : to);
        }
        if (dy != 0) {
            s32 to = row + dy;
            row = to < 0 ? (trigger ? maxRow : 0) : (to > maxRow ? (trigger ? 0 : maxRow) : to);
        }
        next = col + row * 2;
        if (next == prev) {
            next = cursor;
            break;
        }
        prev = next;
    } while (next >= chapters);
    if (cursor != next) {
        snd::se::Play("", "SE_SYS_Menu_Cursor", snd::Fade(0.0f), 0.0f, 1.0f);
        return next;
    }
    if (trigger) {
        snd::se::Play("", "SE_SYS_Menu_Cursor_NG", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    return cursor;
}

/**
 * The art gallery's chapter choice: the stick moves the chapter, A opens an open chapter's list,
 * B closes the log's page, + or - the pause menu (-2). The chapter buttons show which chapters are open and new.
 */
s32 winArtChapterMain(WinWork* wp) {
    s32 chapter = wp->artChapter;
    s32 next;
    Layer* button;
    if (wp->trigger & WIN_KEY_B) {
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        snd::se::Play("", "SE_SYS_Menu_Cancel", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->logState = WIN_LOG_STATE_CLOSING;
        winLogWindowSlideOut();
        bool isNew;
        isNew = false;
        for (s32 i = 0; i < WIN_GALLERY_BUTTON_COUNT; i++) {
            if (IsArtChapterOpen(i) && !IsArtAllSeen(i)) {
                isNew = true;
                break;
            }
        }
        g_WinModel.m_LogButtons[6].playPartAnim("Lct_New", isNew ? "Info_New_On" : "Info_New_Off", 0, false, false,
                                                false);
        // FAKE: reached by goto when the choice did not move, which puts it before the moves.
    stay:
        button = &g_WinModel.m_GalleryButtons[chapter];
    } else if (wp->trigger & WIN_KEY_CLOSE) {
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        winLogWindowSlideOut();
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
        button = &g_WinModel.m_GalleryButtons[next];
        if (chapter != next) {
            button->playAnim(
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
        g_WinModel.m_GalleryButtons[chapter].playAnim(
            open ? "Btn_Common_Gallery_Push" : "Btn_Common_Gallery_Disable_Push", 1, true, false, false);
        if (open) {
            winArtListOpen(wp);
            snd::se::Play("", "SE_SYS_Menu_ArtGallery_In", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            snd::se::Play("", "SE_SYS_Menu_NG", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        return 0;
    } else {
        goto stay;
    }
    // The cursor finger on the chosen chapter.
    gfx::lct::Locator* lct = button->findLocator("Lct_C_");
    winCursorPosSet(wp, lct == nullptr ? nn::util::Vector3f::ConstantZero
                                       : lct->m_WorldPos);
    wp->artChapter = chapter;
    return 0;
}

/**
 * Opens the art gallery's page: the chapter buttons, or the list of the open chapter once its
 * art file has loaded.
 */
s32 winArtGalleryOpen(WinWork* wp) {
    fs::File* art = ui::g_Manager->m_Files[2];
    if (art == nullptr) {
        wp->galleryState = WIN_ART_STATE_CHAPTER;
        g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
        Explain* explain = ui::g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_HeldByMenu = true;
        explain->m_Shown = true;
    } else if (art->isFlag(fs::File::FLAG_READY)) {
        wp->galleryState = WIN_ART_STATE_LIST;
        g_WinModel.m_LogGallery.playAnim("MainMenu_Log_Gallery_Art_In", 1, false, false, false);
        winArtUnitsSet(wp, wp->artLists[wp->artChapter].top);
        PlayMenuSe("SE_SYS_Menu_ArtGallery_In_Board");
    }
    return 0;
}

/**
 * Marks the picture under the cursor as seen: its unit's new mark off, and the chapter button's
 * off once every picture of the chapter is seen.
 */
void winArtSeenSet(WinWork* wp) {
    s32 chapter = wp->artChapter;
    s32 cursor = wp->artLists[chapter].cursor;
    // FAKE: `seen` is galleryArtOpen[index], reached through the pouch's address moved by the index.
    FAKE_BARRIER();
    u8* data = reinterpret_cast<u8*>(pouch::g_PouchData) + (chapter * pouch::GALLERY_GROUP_SIZE + cursor);
    FAKE_VALUE(data);
    bool& seen = reinterpret_cast<pouch::PouchData*>(data)->galleryArtOpen[0];
    if (seen) {
        return;
    }
    seen = true;
    g_WinModel.m_ArtUnits[cursor - wp->artLists[chapter].row * 4 + 4].playPartAnim("Lct_New", "Info_New_Off", 0,
                                                                                   false, false, false);
    chapter = wp->artChapter;
    auto& button = g_WinModel.m_GalleryButtons[chapter];
    button.playPartAnim("Lct_New", pouch::g_PouchData->isGalleryArtAllOpen(chapter) ? "Info_New_Off" : "Info_New_On", 0,
                        false, false, false);
}

/** Puts the menu's cursor finger on the unit under the art list's cursor. */
// FAKE: weak, so that the row stored just before is read again.
__attribute__((weak)) void winArtCursorSet(WinWork* wp) {
    const WinGalleryList& list = wp->artLists[wp->artChapter];
    s32 curUnit = list.cursor - list.row * 4 + 4;
    Layer& shown = g_WinModel.m_ArtUnits[curUnit];
    if (shown.m_Model != nullptr && !shown.m_Model->m_Obj->isHidden()) {
        gfx::lct::Locator* center = shown.findLocator("Lct_C_");
        f32 x = (center != nullptr ? center->m_WorldPos : nn::util::Vector3f::ConstantZero).GetX();
        gfx::lct::Locator* first = g_WinModel.m_LogGallery.findLocator("Lct_ArtTmb_1");
        f32 firstY = (first != nullptr ? first->m_WorldPos : nn::util::Vector3f::ConstantZero).GetY();
        gfx::lct::Locator* third = g_WinModel.m_LogGallery.findLocator("Lct_ArtTmb_3");
        f32 rowHeight = (third != nullptr ? third->m_WorldPos : nn::util::Vector3f::ConstantZero).GetY() - firstY;
        f32 y = firstY + (rowHeight * static_cast<f32>(curUnit / 4) - rowHeight);
        nn::util::Vector3f pos;
        pos._v = float32x4_t{x, y, 0.0f, 0.0f};
        winCursorPosSet(wp, pos);
    }
}

/**
 * Selects the unit under the cursor after a move (none while the list is more than a row off its place) and puts the
 * old one back.
 */
inline void winArtCursorSelect(WinWork* wp) {
    // FAKE: the old unit's reset is written out in every branch, and two of the tests are turned round.
    const WinGalleryList& moved = wp->artLists[wp->artChapter];
    u32 unit;
    if (std::abs(moved.top - moved.row) >= 2) {
        unit = -1;
        u32 prev = wp->artLists[wp->artChapter].selected;
        if (!(prev >= WIN_ART_UNIT_COUNT)) {
            g_WinModel.m_ArtUnits[prev].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
        }
    } else {
        unit = wp->artLists[wp->artChapter].cursor - moved.top * 4 + 4;
        u32 prev = wp->artLists[wp->artChapter].selected;
        if (unit >= WIN_ART_UNIT_COUNT) {
            if (!(prev >= WIN_ART_UNIT_COUNT)) {
                g_WinModel.m_ArtUnits[prev].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
            }
        } else {
            if (prev < WIN_ART_UNIT_COUNT) {
                g_WinModel.m_ArtUnits[prev].playAnim("Unit_ArtGallery_Default", 0, false, false, false);
            }
            g_WinModel.m_ArtUnits[unit].playAnim("Unit_ArtGallery_Select", 0, false, false, false);
        }
    }
    wp->artLists[wp->artChapter].selected = unit;
}

/**
 * The art list: the stick moves the cursor over the units (four to a row), A shows the picture
 * in the viewer, B goes back to the chapters and + or - closes the pause menu (-2).
 */
s32 winArtListMain(WinWork* wp) {
    if (wp->trigger & WIN_KEY_B) {
        winArtSeenSet(wp);
        snd::se::Play("", "SE_SYS_Menu_ArtGallery_Out", snd::Fade(0.0f), 0.0f, 1.0f);
        snd::se::Play("", "SE_SYS_Menu_ArtGallery_Out_Board", snd::Fade(0.0f), 0.0f, 1.0f);
        wp->galleryState = WIN_ART_STATE_CHAPTER;
        Explain* explain = ui::g_Manager->m_Explain;
        explain->m_InRequested = true;
        explain->m_Layer.playAnim("Wdw_Explain_In", 2, false, false, false);
        explain->m_HeldByMenu = true;
        explain->m_Shown = true;
        g_WinModel.m_LogGallery.playAnim("MainMenu_Log_Gallery_Art_Out", 1, false, false, false);
        return 0;
    }
    if (wp->trigger & WIN_KEY_CLOSE) {
        winArtSeenSet(wp);
        if (!g_WinModel.m_Fade.m_Parts.empty()) {
            g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
        }
        winLogWindowSlideOut();
        return -2;
    }
    if (wp->trigger & WIN_KEY_A) {
        g_WinWork.flags |= WIN_CURSOR_HIDDEN;
        wp->galleryState = WIN_ART_STATE_VIEW;
        wp->artZoomed = false;
        static const nn::util::Vector3f s_Zero = nn::util::Vector3f::ConstantZero;
        wp->logPos = s_Zero;
        g_WinModel.m_LogGallery.playAnim("MainMenu_Log_Gallery_Artview_In", 2, false, false, false);
        g_WinModel.m_LogGallery.playPartAnim("Lct_Artview", "Unit_Artview_In", 0, false, false, false);
        wp->artView = wld::fld::data::GetGalleryArt(wp->artChapter, wp->artLists[wp->artChapter].cursor);
        if (wp->artView != nullptr) {
            ui::g_Manager->bindTexture(g_WinModel.m_LogGallery.getPartModel("Lct_Artview")->m_Obj->getG3dModel(),
                                       "Cmn_Dummy_AM", wp->artView->picture, GetArtTextures());
            const nn::gfx::TextureInfo* texture = static_cast<const nn::gfx::TextureInfo*>(
                ui::g_Manager->findTexture(GetArtTextures(), wp->artView->picture));
            s32 texWidth = texture->GetWidth();
            s32 texHeight = texture->GetHeight();
            f32 width = static_cast<f32>(texWidth);
            f32 fit;
            if (!(texWidth > 1920)) {
                fit = 1.0f;
                // FAKE: keeps the two cases apart, this one first.
                FAKE_BARRIER();
            } else {
                fit = 1920.0f / width;
            }
            f32 height = static_cast<f32>(texHeight);
            if (texHeight > 1080) {
                f32 fitHeight = 1080.0f / height;
                if (fit > fitHeight) {
                    fit = fitHeight;
                }
            }
            gfx::lct::Locator* lct = g_WinModel.m_LogGallery.findLocator("Lct_Artview");
            lct->m_Scale->setX(fit * width);
            lct->m_Scale->setY(fit * height);
            if (gfx::lct::Locator* viewLct = g_WinModel.m_LogGallery.findLocator("Lct_Artview")) {
                viewLct->m_Translate->set(wp->logPos);
            }
        }
        if (g_WinModel.m_SystemKey.m_Model == nullptr || g_WinModel.m_SystemKey.m_Model->m_Obj->isHidden()) {
            ShowLayer(g_WinModel.m_SystemKey);
            if (g_WinModel.m_SystemKey.m_Model != nullptr) {
                g_WinModel.m_SystemKey.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 131.0f, 0.0f};
            }
        }
        g_WinModel.m_SystemKey.playAnim("Info_System_Key_TypeL", 1, false, false, false);
        g_WinModel.m_SystemKey.playAnim("Info_System_Key_In", 0, false, false, false);
        snd::se::Play("", "SE_SYS_Menu_ArtGallery_Art_In", snd::Fade(0.0f), 0.0f, 1.0f);
        winArtSeenSet(wp);
        return 0;
    }
    s32 count = wp->galleryCount;
    s32 cursor = wp->artLists[wp->artChapter].cursor;
    s32 next = cursor;
    if (wp->stickRepeat & WIN_KEY_STICK_UP) {
        u32 repeat = wp->repeat;
        if (repeat & WIN_KEY_STICK_UP) {
            winArtSeenSet(wp);
        }
        if (cursor <= 3) {
            s32 last = (count - 1) / 4 * 4 + cursor;
            next = last < count ? last : count - 1;
        } else {
            next = cursor - 4;
        }
        if (next > cursor && !(repeat & WIN_KEY_STICK_UP)) {
            next = cursor;
        }
        if (cursor != next) {
            snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if (wp->stickRepeat & WIN_KEY_STICK_DOWN) {
        u32 repeat = wp->repeat;
        if (repeat & WIN_KEY_STICK_DOWN) {
            winArtSeenSet(wp);
        }
        next = cursor + 4;
        if (next >= count) {
            s32 lastRow = (count - 1) / 4 * 4;
            if (cursor >= lastRow) {
                next %= lastRow + 4;
            } else {
                next = count - 1;
            }
        }
        if (next < cursor && !(repeat & WIN_KEY_STICK_DOWN)) {
            next = cursor;
        }
        if (cursor != next) {
            snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if (wp->stickRepeat & WIN_KEY_STICK_LEFT) {
        u32 repeat = wp->repeat;
        if (repeat & WIN_KEY_STICK_LEFT) {
            winArtSeenSet(wp);
        }
        s32 column = cursor - 1;
        next = cursor / 4 * 4 + (column < 0 ? 3 : column % 4);
        if (next >= count) {
            next = count - 1;
        }
        if (next > cursor && !(repeat & WIN_KEY_STICK_LEFT)) {
            next = cursor;
        }
        if (cursor != next) {
            snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    } else if (wp->stickRepeat & WIN_KEY_STICK_RIGHT) {
        u32 repeat = wp->repeat;
        if (repeat & WIN_KEY_STICK_RIGHT) {
            winArtSeenSet(wp);
        }
        s32 row = cursor / 4;
        s32 column = cursor + 1 < count ? (cursor + 1) % 4 : 0;
        next = row * 4 + column;
        if (next < cursor && !(repeat & WIN_KEY_STICK_RIGHT)) {
            next = cursor;
        }
        if (cursor != next) {
            snd::se::Play("", "SE_SYS_Menu_Cursor_S", snd::Fade(0.0f), 0.0f, 1.0f);
        }
    }
    wp->artLists[wp->artChapter].cursor = next;
    if (cursor != next) {
        winArtCursorSelect(wp);
    }
    // The list follows: its row keeps the picture in sight.
    WinGalleryList& now = wp->artLists[wp->artChapter];
    s32 row = now.row;
    s32 current = now.cursor;
    if (current < row * 4) {
        do {
            row--;
        } while (current < row * 4);
    } else if (current > (row * 4 | 3)) {
        do {
            row++;
        } while (current > (row * 4 | 3));
    }
    now.row = row;
    winArtCursorSet(wp);
    return 0;
}

}  // namespace hud
}  // namespace ui
