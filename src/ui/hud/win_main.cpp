// The pause menu ("win" after the GameCube release's win_main): its layouts and the callbacks that
// set each one up once it has loaded.

#include "fake.h"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>

#include "gfx/anim/anim_set.h"
#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"
#include "gfx/scene_obj.h"
#include "gfx/model_obj.h"
#include "gfx/shapes/text_pane.h"
#include "gfx/ui_gray_scale_component.h"
#include "math/bezier.h"
#include "math/matrix.h"
#include "msg/manager.h"
#include "msg/message.h"
#include "msg/pm2.h"
#include "util/split.h"
#include "msg/text_writer.h"
#include "nn/gfx/gfx_ResTexture.h"
#include "pouch/switch.h"
#include "snd/sound_signal.h"
#include "wld/fld/data/ui_data.h"
#include "wld/fld/data/ui_mail_data.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "ui/hud/hud.h"
#include "ui/hud/win_root.h"
#include "ui/hud/win_model.h"
#include "as/manager.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "fade/fade.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "ui/hud/items.h"
#include "wld/btl/data/unit_data.h"
#include "ui/manager.h"
#include "wld/chr/pera_calculator.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/gmap/manager.h"
#include "wld/fld/manager.h"
#include "wld/fld/party/party.h"
#include "wld/fld/player/manager.h"
#include "wld/res/res.h"
#include "wld/system.h"

// Kept (possibly original): the original has this handle's deleting destructor among this file's code, and
// msg/message.h only declares the class as defined elsewhere.
template class msg::Handle<msg::Message>;

namespace ui {
namespace hud {

// In the order in which they are constructed.
WinWork g_WinWork;
WinModel g_WinModel;

// The HUD's 2D scene and the node the menu's layouts hang under. winModelInit and winOpen both look them up; a
// macro, because each has a lambda of its own in the original.
#define WIN_FIND_SCENE(scene, root)                                                                 \
    std::vector<gfx::Renderer::Entry>& scenes_ = gfx::g_Manager->m_Renderer->m_Entries;             \
    const char* sceneName_ = "fldScene2d";                                                          \
    std::vector<gfx::Renderer::Entry>::iterator it_ = std::find_if(                                 \
        scenes_.begin(), scenes_.end(),                                                             \
        [sceneName_](const gfx::Renderer::Entry& s) { return strcmp(s.m_Name, sceneName_) == 0; }); \
    gfx::SceneObj* scene = nullptr;                                                                 \
    if (it_ != scenes_.end() && it_->m_Obj != nullptr) {                                            \
        scene = dynamic_cast<gfx::SceneObj*>(it_->m_Obj.get());                                     \
    }                                                                                               \
    SceneNode* root = g_SceneNodes->m_First;                                                        \
    while (root != nullptr && strcmp(root->m_Name, "root") != 0) {                                  \
        root = root->m_Next;                                                                        \
    }

namespace {

/** Sets an animation of the model to `frame`. */
inline void SetAnimFrame(gfx::ModelAnim* anim, f32 frame) {
    gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
    ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
    anim->m_IsEnded = false;
    anim->m_IsLooped = false;
}

/** Sets the speed of the layout's animation on channel `channel`. */
inline void SetAnimSpeed(Layer& layer, s32 channel, f32 speed) {
    if (!layer.m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel].get()) {
            anim->m_Speed = speed;
        }
    }
}

/** Plays the window's closing animation and puts it at its last frame, so that it starts closed. */
inline void CloseWindow(Layer& window) {
    window.playAnim("Wdw_Common_Out", 0, false, false, false);
    if (!window.m_Parts.empty()) {
        gfx::ModelAnim* anim = window.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            SetAnimFrame(anim, anim->m_FrameCtrl->m_EndFrame);
        }
    }
}

}  // namespace

/** Loads the pause menu's layouts, and the character and crystal-star models of an opening menu. */
void winModelInit() {
    WIN_FIND_SCENE(scene, root);
    WinModel& model = g_WinModel;

    model.m_Common.setup("MainMenu_Common", root, scene);

    static const char* const s_MenuNames[WIN_MENU_COUNT] = {
        "MainMenu_Mario",
        "MainMenu_Party",
        "MainMenu_Item",
        "MainMenu_Badge",
        "MainMenu_Log",
        "MainMenu_Setting",
    };
    for (s32 i = 0; i < WIN_MENU_COUNT; i++) {
        model.m_Menus[i].setup(s_MenuNames[i], root, scene);
        model.m_Menus[i].setOnLoaded([i] {
            if (g_WinModel.m_Menus[i].m_Model != nullptr) {
                g_WinModel.m_Menus[i].m_Model->m_Translate = vdupq_n_f32(0.0f);
            }
            if (i == WIN_MENU_MARIO) {
                for (s32 n = 1; n < 9; n++) {
                    std::string part = "Lct_Sp_Skill" + std::to_string(n);
                    g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Default", 0,
                                                                    false, false, false);
                    g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Type_MAR", 1,
                                                                    false, false, false);
                }
            }
            if (i == WIN_MENU_PARTY) {
                Layer& party = g_WinModel.m_Menus[WIN_MENU_PARTY];
                party.m_Model->m_Obj->m_Locators->find("Lct_Kuris")->m_IsEnabled = true;
                party.m_Model->m_Obj->m_Locators->find("Lct_Noko")->m_IsEnabled = true;
                party.m_Model->m_Obj->m_Locators->find("Lct_Burrel")->m_IsEnabled = true;
                party.m_Model->m_Obj->m_Locators->find("Lct_Yossi")->m_IsEnabled = true;
                party.m_Model->m_Obj->m_Locators->find("Lct_Clouda")->m_IsEnabled = true;
                party.m_Model->m_Obj->m_Locators->find("Lct_Vivi")->m_IsEnabled = true;
                party.m_Model->m_Obj->m_Locators->find("Lct_Chuchu")->m_IsEnabled = true;
                for (s32 n = 1; n < 5; n++) {
                    std::string part = "Lct_Skill" + std::to_string(n);
                    party.playPartAnim(part.c_str(), "Btn_Select_Skill_Default", 0, false, false, false);
                    party.playPartAnim(part.c_str(), "Btn_Select_Skill_Type_Party", 1, false, false, false);
                }
                Layer& menu = g_WinModel.m_Menus[i];
                menu.findLocator("Lct_Kuris");
                menu.findLocator("Lct_Noko");
                menu.findLocator("Lct_Burrel");
                menu.findLocator("Lct_Yossi");
                menu.findLocator("Lct_Clouda");
                menu.findLocator("Lct_Vivi");
                menu.findLocator("Lct_Chuchu");
            }
            if (i == WIN_MENU_BADGE) {
                g_WinModel.m_Menus[WIN_MENU_BADGE].setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
            }
            if (i == WIN_MENU_ITEM) {
                g_WinModel.m_Menus[WIN_MENU_ITEM].setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
            }
            g_WinModel.m_Menus[i].hide();
        });
    }

    model.m_CursorFinger.setup("Cursor_Finger", root, scene);
    model.m_CursorFinger.setOnLoaded([] {
        Layer& cursor = g_WinModel.m_CursorFinger;
        cursor.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
        cursor.hide();
    });

    for (s32 list = 0; list < 2; list++) {
        Layer* units = model.m_ItemUnits[list];
        for (s32 i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
            Layer& unit = units[i];
            unit.setup("MainMenu_Item_Unit", root, scene);
            unit.setOnLoaded([&unit] {
                unit.playAnim("Btn_Select_Item_Default", 0, false, false, false);
                unit.hide();
            });
            model.m_Menus[WIN_MENU_ITEM].attach(list == 0 ? "Lct_Item00" : "Lct_KeyItem00", &unit);
        }
    }

    model.m_ItemWindow.setup("Wdw_Common", root, scene);
    model.m_ItemWindow.setOnLoaded([] { CloseWindow(g_WinModel.m_ItemWindow); });

    model.m_LugBook.setup("Wdw_LUGbook", root, scene);
    model.m_LugBook.setOnLoaded([] { g_WinModel.m_LugBook.hide(); });
    model.m_ItemWindow.attach("Lct_IO", &model.m_LugBook);

    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        Layer& unit = model.m_MailUnits[i];
        unit.setup("Unit_Mail", root, scene);
        unit.setOnLoaded([&unit] { unit.hide(); });
        model.m_Menus[WIN_MENU_ITEM].attach("Lct_Mail00", &unit);
    }

    model.m_MailOpenWindow.setup("MainMenu_Mail_OpenWdw", root, scene);
    model.m_MailOpenWindow.setOnLoaded([] {
        Layer& window = g_WinModel.m_MailOpenWindow;
        window.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        window.hide();
        window.findLocator("Temp_Image")->m_IsEnabled = true;
    });
    model.m_ItemWindow.attach("Lct_IO", &model.m_MailOpenWindow);

    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT; i++) {
        Layer& unit = model.m_BadgeUnits[i];
        unit.setup("MainMenu_Badge_Unit", root, scene);
        unit.setOnLoaded([&unit] { unit.hide(); });
        model.m_Menus[WIN_MENU_BADGE].attach("Lct_Badge00", &unit);
    }

    Layer* badgeWindow = g_Manager->addBind("Wdw_Badge");
    badgeWindow->setup("Wdw_Badge", root, scene);
    badgeWindow->setOnLoaded([badgeWindow] {
        badgeWindow->setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        badgeWindow->hide();
    });
    model.m_ItemWindow.attach("Lct_IO", badgeWindow);

    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT; i++) {
        Layer& unit = model.m_BadgeWindowUnits[i];
        unit.setup("MainMenu_Badge_Unit", root, scene);
        badgeWindow->attach("Lct_Badge00", &unit);
        unit.setOnLoaded([&unit] { unit.hide(); });
    }

    Layer* logWindow = &model.m_LogWindow;
    logWindow->setup("Wdw_Common", root, scene);
    logWindow->setOnLoaded([logWindow] {
        logWindow->playAnim("Wdw_Common_L_Out", 0, true, true, false);
    });

    for (s32 i = 0; i < WIN_LOG_BUTTON_COUNT; i++) {
        Layer& button = model.m_LogButtons[i];
        button.setup("Btn_Common_Log", root, scene);
        std::string locator;
        switch (i) {
        case WIN_LOG_PAGE_MAP:
            locator = "Lct_Btn_Map";
            break;
        case WIN_LOG_PAGE_ENEMY:
            locator = "Lct_Btn_ListEnemy";
            break;
        case WIN_LOG_PAGE_STONE:
            locator = "Lct_Btn_StarStone";
            break;
        case WIN_LOG_PAGE_BADGE:
            locator = "Lct_Btn_ListBadge";
            break;
        case WIN_LOG_PAGE_MEMO:
            locator = "Lct_Btn_Memo";
            break;
        case WIN_LOG_PAGE_FOOD:
            locator = "Lct_Btn_ListCook";
            break;
        case WIN_LOG_PAGE_ART:
            locator = "Lct_Btn_ArtGallery";
            break;
        case WIN_LOG_PAGE_SOUND:
            locator = "Lct_Btn_SoundGallery";
            break;
        }
        if (!locator.empty()) {
            model.m_Menus[WIN_MENU_LOG].attach(locator.c_str(), &button);
            button.setOnLoaded([&button] { button.hide(); });
        }
    }

    model.m_LogMap.setup("MainMenu_Log_Map", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogMap);
    model.m_LogMap.setOnLoaded([] {
        Layer& map = g_WinModel.m_LogMap;
        map.hide();
        map.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
    });

    model.m_LogMapWorld.setup("MainMenu_Log_Map_World", root, scene);
    model.m_LogMap.attach("Lct_Map", &model.m_LogMapWorld);
    model.m_LogMapWorld.setOnLoaded([] { g_WinModel.m_LogMapWorld.hide(); });

    model.m_LogStarStone.setup("MainMenu_Log_StarStone", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogStarStone);
    model.m_LogStarStone.setOnLoaded([] { g_WinModel.m_LogStarStone.hide(); });

    model.m_LogListEnemy.setup("MainMenu_Log_List_Enemy", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogListEnemy);
    model.m_LogListEnemy.setOnLoaded([] { g_WinModel.m_LogListEnemy.hide(); });

    model.m_LogList.setup("MainMenu_Log_List", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogList);
    model.m_LogList.setOnLoaded([] {
        Layer& list = g_WinModel.m_LogList;
        list.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        list.hide();
    });

    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        Layer& unit = model.m_LogListUnits[i];
        unit.setup("MainMenu_Log_List_Unit", root, scene);
        model.m_LogList.attach("Lct_Unit_List1", &unit);
        unit.setOnLoaded([&unit] { unit.hide(); });
    }

    model.m_LogMemo.setup("MainMenu_Log_Memo", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogMemo);
    model.m_LogMemo.setOnLoaded([] {
        Layer& memo = g_WinModel.m_LogMemo;
        memo.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        memo.hide();
    });

    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = model.m_MemoStarPieceButtons[i];
        button.setup("MainMenu_Log_Memo_Btn", root, scene);
        model.m_LogMemo.attach("Lct_Btn_Starpiece_1", &button);
        button.setOnLoaded([&button] { button.hide(); });
    }
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = model.m_MemoShineButtons[i];
        button.setup("MainMenu_Log_Memo_Btn", root, scene);
        model.m_LogMemo.attach("Lct_Btn_Shine_1", &button);
        button.setOnLoaded([&button] { button.hide(); });
    }

    model.m_LogGallery.setup("MainMenu_Log_Gallery", root, scene);
    model.m_LogGallery.setOnLoaded([] {
        Layer& gallery = g_WinModel.m_LogGallery;
        gallery.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        gallery.hide();
    });
    logWindow->attach("Lct_IO", &model.m_LogGallery);

    for (s32 i = 0; i < WIN_GALLERY_BUTTON_COUNT; i++) {
        Layer& button = model.m_GalleryButtons[i];
        button.setup("Btn_Common_Gallery", root, scene);
        std::string locator = "Lct_Btn_0" + std::to_string(i);
        model.m_LogGallery.attach(locator.c_str(), &button);
        button.setOnLoaded([&button] { button.hide(); });
    }

    for (s32 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        Layer& unit = model.m_ArtUnits[i];
        unit.setup("Unit_ArtGallery", root, scene);
        model.m_LogGallery.attach("Lct_ArtTmb_1", &unit);
        unit.setOnLoaded([&unit] { unit.hide(); });
    }

    Layer* systemKey = &model.m_SystemKey;
    systemKey->setup("Info_System_Key", root, scene);
    systemKey->setOnLoaded([systemKey] { systemKey->hide(); });

    for (s32 i = 0; i < WIN_SOUND_BUTTON_COUNT; i++) {
        Layer& button = model.m_SoundButtons[i];
        button.setup("Btn_Select_SoundGallery", root, scene);
        button.setOnLoaded([&button] { button.hide(); });
    }

    model.m_SettingWindow.setup("Wdw_Common", root, scene);
    model.m_SettingWindow.setOnLoaded([] { CloseWindow(g_WinModel.m_SettingWindow); });

    model.m_SettingVibe.setup("Wdw_Setting_Vibe", root, scene);
    model.m_SettingVibe.setOnLoaded([] { g_WinModel.m_SettingVibe.hide(); });
    model.m_SettingWindow.attach("Lct_IO", &model.m_SettingVibe);

    model.m_SettingBright.setup("Wdw_Setting_Bright", root, scene);
    model.m_SettingBright.setOnLoaded([] { g_WinModel.m_SettingBright.hide(); });
    model.m_SettingWindow.attach("Lct_IO", &model.m_SettingBright);

    model.m_Fade.setup("Fade", root, scene);
    model.m_Fade.setOnLoaded([] { g_WinModel.m_Fade.hide(); });

    model.m_FrontFade.setup("Fade", root, scene);
    model.m_FrontFade.setOnLoaded([] {
        Layer& fade = g_WinModel.m_FrontFade;
        if (fade.m_Model != nullptr) {
            fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, -200.0f, 0.0f};
        }
        fade.hide();
    });

    Layer* sortWindow = g_Manager->addBind("Wdw_Sort");
    sortWindow->setup("Wdw_Sort", root, scene);
}

/** Hides the menu's frame, fades, pages and item units. */
void winModelHide(WinWork* wp) {
    WinModel& model = g_WinModel;
    model.m_Common.hide();
    model.m_FrontFade.hide();
    if (!model.m_Fade.m_Parts.empty()) {
        model.m_Fade.hide();
    }
    for (s32 i = 0; i < WIN_MENU_COUNT; i++) {
        model.m_Menus[i].hide();
    }
    for (s32 i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
        model.m_ItemUnits[0][i].hide();
        model.m_ItemUnits[1][i].hide();
    }
}

/** Hides the mail units that are shown. */
void winMailUnitsHide(WinWork* wp) {
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        Layer& unit = g_WinModel.m_MailUnits[i];
        if (unit.isShown()) {
            unit.hideOutOfLine();
        }
    }
}

/**
 * Shows the cursor finger once sheet `sheet` is in place; it stays hidden on a badge menu without badges.
 */
void winSheetIn(s32 sheet) {
    if (g_WinWork.sheets[sheet].menu == WIN_MENU_BADGE) {
        s32 count = 0;
        const std::string* badges = pouch::g_PouchData->haveBadges;
        for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
            if (badges[i] != "ITEM_NULL") {
                count++;
            }
        }
        // FAKE: the two assumptions, true of all flags in use, keep the choice between two values; otherwise the
        // compiler only replaces the one bit.
        u16 flags = g_WinWork.flags;
        u16 hidden = flags | WIN_CURSOR_HIDDEN;
        u16 shown = flags & ~WIN_CURSOR_HIDDEN;
        __builtin_assume(static_cast<s16>(hidden) < -5);
        __builtin_assume(shown != 0x7fff);
        g_WinWork.flags = count < 1 ? hidden : shown;
    } else if (g_WinWork.itemState - static_cast<u32>(WIN_ITEM_STATE_LETTER) >= 2) {
        g_WinWork.flags &= ~WIN_CURSOR_HIDDEN;
    }
}

/** Opens the item window with the Luigi book over a thin black fade. */
void winLugBookOpen(WinWork* wp) {
    WinModel& model = g_WinModel;
    math::Vec3 zero = math::Vec3Static::Zero();
    model.m_MailOpenWindow.hide();
    model.m_LugBook.hide();
    math::Vec3 pos = zero;
    if (Layer* badgeWindow = g_Manager->findBind("Wdw_Badge")) {
        badgeWindow->hide();
    }
    model.m_ItemWindow.playAnim("Wdw_Common_In", 0, false, false, false);
    if (model.m_ItemWindow.m_Model != nullptr) {
        model.m_ItemWindow.m_Model->m_Translate = pos._v;
    }
    if (model.m_LugBook.m_Parts.empty()) {
        return;
    }
    if (!model.m_Fade.m_Parts.empty()) {
        auto begin = model.m_Fade.m_Parts.begin().base();
        auto end = model.m_Fade.m_Parts.end().base();
        // FAKE: an empty asm hides `begin`, so that show's loop is not joined with the empty test above.
        FAKE_VALUE_VOLATILE(begin);
        if (!model.m_Fade.isShown()) {
            while (begin != end) {
                (*begin)->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
                ++begin;
            }
            if (model.m_Fade.m_ScissorTop != nullptr) {
                model.m_Fade.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            if (model.m_Fade.m_ScissorBottom != nullptr) {
                model.m_Fade.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
        }
        if (model.m_Fade.m_Model != nullptr) {
            model.m_Fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 140.0f, 0.0f};
        }
        model.m_Fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
    }
    model.m_LugBook.show();
    if (model.m_LugBook.m_Model != nullptr) {
        model.m_LugBook.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 141.0f, 0.0f};
    }
}

namespace {

/** How many badges the pouch holds. */
inline s32 CountBadges() {
    pouch::PouchData* pouch = pouch::g_PouchData;
    s32 count = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->haveBadges[i] != "ITEM_NULL") {
            count++;
        }
    }
    return count;
}

}  // namespace

/**
 * Shows the menu's frame and tabs with their opening animations; the party and badge tabs are off until the
 * story or the pouch opens them.
 */
void winMenuIn(WinWork* wp) {
    WinModel& model = g_WinModel;
    model.m_Common.show();
    model.m_FrontFade.show();
    model.m_FrontFade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
    model.m_Common.show();
    model.m_Common.playAnim("MainMenu_Common_In", 0, false, false, false);
    g_Manager->m_Explain->m_Layer.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 130.0f, 0.0f};

    bool partyOpen = pouch::GswEvent().CompareLE("STG0_07") || pouch::g_PouchData->party[1].joined;
    const char* badgeState =
        pouch::GswEvent().CompareLE("STG0_17") || CountBadges() > 0 ? "Tab_Stt_Default" : "Tab_Off";
    const char* partyState = pouch::g_PouchData->getPartyCount() > 0 ? "Tab_Stt_Default" : "Tab_Stt_Disable";
    if (!partyOpen) {
        partyState = "Tab_Off";
    }

    model.m_Common.playPartAnim("Lct_Tab_MAR", "Tab_In", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Party", "Tab_In", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Item", "Tab_In", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Badge", "Tab_In", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Log", "Tab_In", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Setting", "Tab_In", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_MAR", "Tab_View_MAR", 1, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Party", "Tab_View_Party", 1, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Item", "Tab_View_Item", 1, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Badge", "Tab_View_Badge", 1, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Log", "Tab_View_Log", 1, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Setting", "Tab_View_Setting", 1, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_MAR", "Tab_Stt_Default", 2, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Party", partyState, 2, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Item", "Tab_Stt_Default", 2, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Badge", badgeState, 2, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Log", "Tab_Stt_Default", 2, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Setting", "Tab_Stt_Default", 2, false, false, false);
    model.m_Common.setPartText("Lct_Tab_MAR", "Txt_", "MainMenuCommon_Tab_01");
    model.m_Common.setPartText("Lct_Tab_Party", "Txt_", "MainMenuCommon_Tab_02");
    model.m_Common.setPartText("Lct_Tab_Item", "Txt_", "MainMenuCommon_Tab_03");
    model.m_Common.setPartText("Lct_Tab_Badge", "Txt_", "MainMenuCommon_Tab_04");
    model.m_Common.setPartText("Lct_Tab_Log", "Txt_", "MainMenuCommon_Tab_05");
    model.m_CursorFinger.show();
}

/** Starts the menu's closing animations and hides the page on screen. */
void winMenuOut(WinWork* wp) {
    WinModel& model = g_WinModel;
    model.m_FrontFade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    model.m_Common.playAnim("MainMenu_Common_Out", 0, false, false, false);
    g_Manager->m_Explain->out(1);
    model.m_Common.playPartAnim("Lct_Tab_MAR", "Tab_Out", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Party", "Tab_Out", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Item", "Tab_Out", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Badge", "Tab_Out", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Log", "Tab_Out", 0, false, false, false);
    model.m_Common.playPartAnim("Lct_Tab_Setting", "Tab_Out", 0, false, false, false);
    if (wp->shownMenus[1] != -1) {
        model.m_Menus[wp->shownMenus[1]].hide();
    }
    wp->shownMenus[0] = -1;
    wp->shownMenus[1] = -1;
    g_WinWork.flags |= WIN_CURSOR_HIDDEN;
}

/**
 * Shows the menu of tab `tab` (a WinMenu) and its button as selected; the menu shown before stays until it has
 * moved out.
 */
void winTabSelect(WinWork* wp, s32 tab) {
    WinModel& model = g_WinModel;
    if (wp->shownMenus[0] != tab) {
        wp->shownMenus[1] = wp->shownMenus[0];
    } else {
        wp->shownMenus[1] = -1;
    }
    wp->shownMenus[0] = tab;

    if (tab == WIN_MENU_MARIO) {
        model.m_Menus[WIN_MENU_MARIO].show();
        model.m_Common.playPartAnim("Lct_Tab_MAR", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_MARIO) {
            model.m_Menus[WIN_MENU_MARIO].hideOutOfLine();
        }
        model.m_Common.playPartAnim("Lct_Tab_MAR", "Tab_Stt_Default", 3, false, false, false);
    }

    if (tab == WIN_MENU_PARTY) {
        model.m_Menus[WIN_MENU_PARTY].show();
        model.m_Common.playPartAnim("Lct_Tab_Party", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_PARTY) {
            model.m_Menus[WIN_MENU_PARTY].hideOutOfLine();
        }
        model.m_Common.playPartAnim(
            "Lct_Tab_Party", pouch::g_PouchData->getPartyCount() > 0 ? "Tab_Stt_Default" : "Tab_Stt_Disable", 3, false, false,
            false);
    }

    if (tab == WIN_MENU_ITEM) {
        model.m_Menus[WIN_MENU_ITEM].show();
        model.m_Common.playPartAnim("Lct_Tab_Item", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_ITEM) {
            model.m_Menus[WIN_MENU_ITEM].hideOutOfLine();
        }
        model.m_Common.playPartAnim("Lct_Tab_Item", "Tab_Stt_Default", 3, false, false, false);
    }

    if (tab == WIN_MENU_BADGE) {
        model.m_Menus[WIN_MENU_BADGE].show();
        model.m_Common.playPartAnim("Lct_Tab_Badge", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_BADGE) {
            model.m_Menus[WIN_MENU_BADGE].hideOutOfLine();
        }
        model.m_Common.playPartAnim("Lct_Tab_Badge", "Tab_Stt_Default", 3, false, false, false);
    }

    if (tab == WIN_MENU_LOG) {
        model.m_Menus[WIN_MENU_LOG].show();
        model.m_Common.playPartAnim("Lct_Tab_Log", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_LOG) {
            model.m_Menus[WIN_MENU_LOG].hideOutOfLine();
        }
        model.m_Common.playPartAnim("Lct_Tab_Log", "Tab_Stt_Default", 3, false, false, false);
    }

    if (tab == WIN_MENU_SETTING) {
        model.m_Menus[WIN_MENU_SETTING].show();
        model.m_Common.playPartAnim("Lct_Tab_Setting", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_SETTING) {
            model.m_Menus[WIN_MENU_SETTING].hideOutOfLine();
        }
        model.m_Common.playPartAnim("Lct_Tab_Setting", "Tab_Stt_Default", 3, false, false, false);
    }
}

/** Shows `sp` of `maxSp` star power on Mario's page, both in hundredths of a star. */
void winMarioSpAnim(WinWork* wp, s32 sp, s32 maxSp) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_MARIO];
    menu.playAnim("MainMenu_MAR_SpOpen", 0, false, false, false);
    SetAnimSpeed(menu, 0, 0.0f);
    menu.setAnimFrame(0, static_cast<f32>(maxSp) * 0.01f);
    menu.playAnim("MainMenu_MAR_SpUse", 1, false, false, false);
    SetAnimSpeed(menu, 1, 0.0f);
    menu.setAnimFrame(1, static_cast<f32>(8 - static_cast<s32>(static_cast<f32>(sp) * 0.01f)));
}

/**
 * Opens the item window at `pos` with nothing in it.
 */
void winItemWindowOpen(WinWork* wp, math::Vec3 pos) {
    WinModel& model = g_WinModel;
    model.m_MailOpenWindow.hide();
    model.m_LugBook.hide();
    if (Layer* badgeWindow = g_Manager->findBind("Wdw_Badge")) {
        badgeWindow->hide();
    }
    model.m_ItemWindow.playAnim("Wdw_Common_In", 0, false, false, false);
    if (model.m_ItemWindow.m_Model != nullptr) {
        // FAKE: the translation is assigned as a Vector3f, not through its float32x4_t: another way of copying the
        // same 16 bytes.
        reinterpret_cast<nn::util::Vector3f&>(model.m_ItemWindow.m_Model->m_Translate) = pos;
    }
}

/** Hides what the item window shows once its closing animation has ended, or at once when `now`. */
void winItemWindowClose(WinWork* wp, bool now) {
    if (!wp->itemWindowOpen) {
        return;
    }
    WinModel& model = g_WinModel;
    if (!now && !model.m_ItemWindow.m_Parts.empty()) {
        gfx::ModelAnim* anim = model.m_ItemWindow.m_Model->m_Obj->m_AnimSet->m_Anims[0].get();
        if (anim != nullptr && !anim->isEnd()) {
            return;
        }
    }
    if (Layer* badgeWindow = g_Manager->findBind("Wdw_Badge")) {
        badgeWindow->hide();
    }
    model.m_MailOpenWindow.hide();
    model.m_LugBook.hide();
    wp->itemWindowOpen = false;
}

/** Stops the sounds of the crystal star page. */
void winLogVoicesStop(WinWork* wp) {
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        if (wp->stoneVoices[i].isValid()) {
            snd::se::Stop(wp->stoneVoices[i], snd::Fade(0.0f));
        }
    }
    if (wp->stoneDecideVoice.isValid()) {
        snd::se::Stop(wp->stoneDecideVoice, snd::Fade(0.0f));
    }
}

/** Closes the log's window, fades the crystal stars' sparkles and stops their sounds. */
void winLogWindowOut(WinWork* wp) {
    WinModel& model = g_WinModel;
    g_WinWork.cursorPosZ = 160.0f;
    if (!model.m_LogStarStone.m_Parts.empty()) {
        model.m_LogWindow.playAnim("Wdw_Common_L_Out", 0, false, false, false);
        snd::se::Play("", "SE_SYS_Menu_Record_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
    }
    for (s32 i = 0; i < 7; i++) {
        if (model.m_Slots[i].isValid()) {
            eft::g_Manager->fadeEffect(model.m_Slots[i].ptr);
        }
    }
    winLogVoicesStop(&g_WinWork);
}

/**
 * The locators of the party menu the partners stand on, by party id. The party menu's code reads the table
 * too.
 */
const char* const g_WinPartyLocators[1 + WIN_PARTY_CHR_COUNT] = {
    "None",
    "Lct_Kuris",
    "Lct_Noko",
    "Lct_Burrel",
    "Lct_Yossi",
    "Lct_Clouda",
    "Lct_Vivi",
    "Lct_Chuchu",
};

namespace {

/** The partners' models in the party menu, by party id less one. */
const char* const s_PartyChrNames[WIN_PARTY_CHR_COUNT] = {
    "Menu_Chr_Party_Christine",
    "Menu_Chr_Party_Nokotaro",
    "Menu_Chr_Party_Barrel",
    "Menu_Chr_Party_Yoshi",
    "Menu_Chr_Party_Cloud",
    "Menu_Chr_Party_Vivian",
    "Menu_Chr_Party_Chuchulina",
};
/** The partners' models in the party menu while Mario is the 8-bit one, by party id (0 is none). */
const char* const s_PartyChrDotNames[1 + WIN_PARTY_CHR_COUNT] = {
    "None",
    "Menu_Chr_Party_Christine_Dot",
    "Menu_Chr_Party_Nokotaro_Dot",
    "Menu_Chr_Party_Barrel_Dot",
    "Menu_Chr_Party_Yoshi_Dot",
    "Menu_Chr_Party_Cloud_Dot",
    "Menu_Chr_Party_Vivian_Dot",
    "Menu_Chr_Party_Chuchulina_Dot",
};
/** Yoshi's models by his colour, while Mario is the 8-bit one and otherwise. */
const char* const s_YoshiChrDotNames[7] = {
    "Menu_Chr_Party_Yoshi_Dot",
    "Menu_Chr_Party_YoshiR_Dot",
    "Menu_Chr_Party_YoshiB_Dot",
    "Menu_Chr_Party_YoshiO_Dot",
    "Menu_Chr_Party_YoshiP_Dot",
    "Menu_Chr_Party_YoshiBL_Dot",
    "Menu_Chr_Party_YoshiW_Dot",
};
const char* const s_YoshiChrNames[7] = {
    "Menu_Chr_Party_Yoshi",
    "Menu_Chr_Party_YoshiR",
    "Menu_Chr_Party_YoshiB",
    "Menu_Chr_Party_YoshiO",
    "Menu_Chr_Party_YoshiP",
    "Menu_Chr_Party_YoshiBL",
    "Menu_Chr_Party_YoshiW",
};

/** Yoshi's party id. */
const s32 PARTY_YOSHI = 4;

/** Whether Mario is the 8-bit one. */
inline bool IsMarioDot() {
    return wld::fld::player::GetMario()->m_Pera->m_Type == wld::chr::PERA_DOT;
}

}  // namespace

/** Sets up the layouts of the pause menu as it opens. */
void winOpen() {
    WIN_FIND_SCENE(scene, root);
    WinModel& model = g_WinModel;

    model.m_MarioChr.setup(IsMarioDot() ? "Menu_Chr_Mario_Dot" : "Menu_Chr_Mario", root, scene);
    model.m_Menus[WIN_MENU_MARIO].attach("Lct_MAR", &model.m_MarioChr);
    model.m_MarioChr.setOnLoaded([] {
        Layer& chr = g_WinModel.m_MarioChr;
        chr.hide();
        chr.playAnim("N_WaitA1", 0, false, false, false);
        chr.m_Model->m_Obj->m_MenuDrawMode = gfx::models::DefaultObj::MENU_DRAW_MODE;
    });

    for (s32 id = 1; id <= WIN_PARTY_CHR_COUNT; id++) {
        if (IsMarioDot()) {
            if (id == PARTY_YOSHI) {
                model.m_PartyChrs[PARTY_YOSHI].setup(
                    s_YoshiChrDotNames[pouch::g_PouchData->party[PARTY_YOSHI].color], root, scene);
            } else {
                model.m_PartyChrs[id].setup(s_PartyChrDotNames[id], root, scene);
            }
        } else {
            if (id == PARTY_YOSHI) {
                model.m_PartyChrs[PARTY_YOSHI].setup(
                    s_YoshiChrNames[pouch::g_PouchData->party[PARTY_YOSHI].color], root, scene);
            } else {
                model.m_PartyChrs[id].setup(s_PartyChrNames[id - 1], root, scene);
            }
        }
        const char* locator = g_WinPartyLocators[id];
        const math::Vec3& offset = math::Vec3Static::Zero();
        Layer& chr = model.m_PartyChrs[id];
        model.m_Menus[WIN_MENU_PARTY].attach(locator, &chr, offset);
        chr.setOnLoaded([&chr] {
            chr.hide();
            chr.m_Model->m_Obj->m_MenuDrawMode = gfx::models::DefaultObj::MENU_DRAW_MODE;
        });
    }

    model.m_LogMapMarioChr.setup(IsMarioDot() ? "Menu_Chr_Mario_Dot" : "Menu_Chr_Mario", root, scene);
    Layer* mapChr = &model.m_LogMapMarioChr;
    mapChr->setOnLoaded([mapChr] {
        mapChr->playAnim("N_WalkA1", 0, false, false, false);
        if (mapChr->m_Model != nullptr) {
            mapChr->m_Model->m_Scale = float32x4_t{20.0f, 20.0f, 20.0f, 0.0f};
        }
        mapChr->hide();
    });

    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        Layer& stone = model.m_Stones[i];
        stone.setup("Menu_Model_Stone", root, scene);
        std::string locator = "Lct_StarStone_" + std::to_string(i + 1);
        model.m_LogStarStone.attach(locator.c_str(), &stone);
        stone.setOnLoaded([&stone] {
            if (BindModel* stoneModel = stone.m_Model) {
                stoneModel->m_Scale = float32x4_t{90.0f, 90.0f, 90.0f, 0.0f};
                stoneModel->m_Obj->m_DisplayType = gfx::models::DefaultObj::DISPLAY_TYPE_MENU_STONE;
                stoneModel->m_Obj->m_MenuDrawMode = gfx::models::DefaultObj::MENU_DRAW_MODE;
            }
            stone.hide();
        });
    }
}

namespace {

/** Lets go of what the emitters of the slot's effect follow, then kills the effect. */
inline void KillSlot(WinSlot& slot) {
    if (slot.isValid()) {
        // FAKE: winEffectUnbind is in another file, so that the compiler inlines it late, as in the original.
        winEffectUnbind(slot.ptr);
        if (slot.isValid()) {
            eft::g_Manager->killEffect(slot.ptr);
        }
        slot.ptr = nullptr;
    }
}

/** Releases the process called `name`, if it runs. */
inline void ReleaseProc(const char* name) {
    if (sys::proc::Proc* proc = sys::proc::g_Manager->find(name)) {
        sys::proc::g_Manager->release(proc);
    }
}

}  // namespace

/** Releases the character and crystal-star models winOpen loaded and kills the stars' effects. */
void winOpenFinalize() {
    WinModel& model = g_WinModel;
    for (s32 id = 1; id <= WIN_PARTY_CHR_COUNT; id++) {
        model.m_PartyChrs[id].finalize();
    }
    model.m_MarioChr.finalize();
    model.m_LogMapMarioChr.finalize();
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        model.m_Stones[i].finalize();
    }
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        KillSlot(model.m_Slots[i]);
    }
}

/**
 * Releases every layout of the menu, the HUD manager's binds, the shop and item-locator processes, the
 * keyboard and the Tou ranking window.
 */
void winModelFinalize() {
    WinModel& model = g_WinModel;
    winOpenFinalize();
    model.m_Common.finalize();
    for (s32 i = 0; i < WIN_MENU_COUNT; i++) {
        model.m_Menus[i].finalize();
    }
    model.m_LogWindow.finalize();
    for (s32 i = 0; i < WIN_LOG_BUTTON_COUNT; i++) {
        model.m_LogButtons[i].finalize();
    }
    model.m_LogMap.finalize();
    model.m_LogMapWorld.finalize();
    model.m_LogStarStone.finalize();
    model.m_LogListEnemy.finalize();
    model.m_LogList.finalize();
    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        model.m_LogListUnits[i].finalize();
    }
    model.m_LogMemo.finalize();
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        model.m_MemoStarPieceButtons[i].finalize();
    }
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        model.m_MemoShineButtons[i].finalize();
    }
    model.m_LogGallery.finalize();
    for (s32 i = 0; i < WIN_GALLERY_BUTTON_COUNT; i++) {
        model.m_GalleryButtons[i].finalize();
    }
    for (s32 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        model.m_ArtUnits[i].finalize();
    }
    model.m_SystemKey.finalize();
    for (s32 i = 0; i < WIN_SOUND_BUTTON_COUNT; i++) {
        model.m_SoundButtons[i].finalize();
    }
    model.m_SettingVibe.finalize();
    model.m_SettingBright.finalize();
    model.m_SettingWindow.finalize();
    model.m_Fade.finalize();
    model.m_FrontFade.finalize();
    model.m_CursorFinger.finalize();
    for (s32 list = 0; list < 2; list++) {
        for (s32 i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
            model.m_ItemUnits[list][i].finalize();
        }
    }
    model.m_LugBook.finalize();
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        model.m_MailUnits[i].finalize();
    }
    model.m_MailOpenWindow.finalize();
    model.m_ItemWindow.finalize();
    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT; i++) {
        model.m_BadgeUnits[i].finalize();
    }
    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT; i++) {
        model.m_BadgeWindowUnits[i].finalize();
    }
    g_Manager->clearBinds();
    ReleaseProc("ShopMain");
    ReleaseProc("ItemLctMain");
    Manager* manager = g_Manager;
    if (manager->m_Keyboard != nullptr) {
        manager->m_Keyboard->close();
        manager->m_Keyboard = nullptr;
    }
    manager = g_Manager;
    if (manager->m_TouRanking != nullptr) {
        manager->m_TouRanking->close();
        manager->m_TouRanking = nullptr;
    }
}

/** Whether every layout of the menu has loaded. */
bool winModelIsLoaded() {
    WinModel& model = g_WinModel;
    if (!model.m_Common.isLoaded()) {
        return false;
    }
    for (Layer& menu : model.m_Menus) {
        if (!menu.isLoaded()) {
            return false;
        }
    }
    if (!model.m_LogWindow.isLoaded()) {
        return false;
    }
    for (Layer& button : model.m_LogButtons) {
        if (!button.isLoaded()) {
            return false;
        }
    }
    if (!model.m_LogMap.isLoaded() || !model.m_LogMapWorld.isLoaded() || !model.m_LogStarStone.isLoaded() ||
        !model.m_LogListEnemy.isLoaded() || !model.m_LogList.isLoaded()) {
        return false;
    }
    for (Layer& unit : model.m_LogListUnits) {
        if (!unit.isLoaded()) {
            return false;
        }
    }
    if (!model.m_LogMemo.isLoaded()) {
        return false;
    }
    for (Layer& button : model.m_MemoStarPieceButtons) {
        if (!button.isLoaded()) {
            return false;
        }
    }
    for (Layer& button : model.m_MemoShineButtons) {
        if (!button.isLoaded()) {
            return false;
        }
    }
    if (!model.m_LogGallery.isLoaded()) {
        return false;
    }
    for (Layer& button : model.m_GalleryButtons) {
        if (!button.isLoaded()) {
            return false;
        }
    }
    for (Layer& unit : model.m_ArtUnits) {
        if (!unit.isLoaded()) {
            return false;
        }
    }
    if (!model.m_SystemKey.isLoaded()) {
        return false;
    }
    for (Layer& button : model.m_SoundButtons) {
        if (!button.isLoaded()) {
            return false;
        }
    }
    if (!model.m_SettingWindow.isLoaded() || !model.m_SettingVibe.isLoaded() || !model.m_SettingBright.isLoaded() ||
        !model.m_Fade.isLoaded() || !model.m_FrontFade.isLoaded() || !model.m_CursorFinger.isLoaded()) {
        return false;
    }
    for (s32 list = 0; list < 2; list++) {
        for (s32 i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
            if (!model.m_ItemUnits[list][i].isLoaded()) {
                return false;
            }
        }
    }
    if (!model.m_LugBook.isLoaded()) {
        return false;
    }
    for (Layer& unit : model.m_MailUnits) {
        if (!unit.isLoaded()) {
            return false;
        }
    }
    if (!model.m_MailOpenWindow.isLoaded() || !model.m_ItemWindow.isLoaded()) {
        return false;
    }
    for (Layer& unit : model.m_BadgeUnits) {
        if (!unit.isLoaded()) {
            return false;
        }
    }
    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT - 1; i++) {
        if (!model.m_BadgeWindowUnits[i].isLoaded()) {
            return false;
        }
    }
    return model.m_BadgeWindowUnits[WIN_BADGE_UNIT_COUNT - 1].isLoaded();
}

/** Hides the log's pages and kills the star stones' effects. */
void winLogPagesHide(WinWork*) {
    WinModel& model = g_WinModel;
    model.m_LogMap.hide();
    model.m_LogStarStone.hide();
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        model.m_Stones[i].hideOutOfLine();
        KillSlot(model.m_Slots[i]);
    }
    model.m_LogList.hide();
    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        if (!model.m_LogListUnits[i].m_Parts.empty()) {
            model.m_LogListUnits[i].hide();
        }
    }
    model.m_LogListEnemy.hide();
    model.m_LogMemo.hide();
    for (Layer& button : model.m_MemoStarPieceButtons) {
        if (!button.m_Parts.empty()) {
            button.hideOutOfLine();
        }
    }
    for (Layer& button : model.m_MemoShineButtons) {
        if (!button.m_Parts.empty()) {
            button.hideOutOfLine();
        }
    }
    model.m_LogGallery.hide();
    for (Layer& button : model.m_GalleryButtons) {
        if (!button.m_Parts.empty()) {
            button.hideOutOfLine();
        }
    }
    for (Layer& unit : model.m_ArtUnits) {
        if (!unit.m_Parts.empty()) {
            unit.hideOutOfLine();
        }
    }
    model.m_SystemKey.hide();
    for (Layer& button : model.m_SoundButtons) {
        if (!button.m_Parts.empty()) {
            button.hideOutOfLine();
        }
    }
}

/** Shows the log's enemy list in its window. */
void winLogEnemyListOpen(WinWork* wp) {
    WinModel& model = g_WinModel;
    winLogPagesHide(wp);
    if (!model.m_LogListEnemy.m_Parts.empty() && !model.m_LogWindow.m_Parts.empty()) {
        model.m_LogWindow.playAnim("Wdw_Common_L_In", 0, false, false, false);
        snd::se::Play("", "SE_SYS_Menu_Record_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
        model.m_LogListEnemy.show();
    }
}

namespace {

/** The crystal stars' sparkles, in the order in which the stars are found. */
const char* const s_StoneEffects[WIN_STONE_COUNT] = {
    "Eff_CMN_FLD_Starstone_Kirakira_01_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_02_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_03_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_04_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_05_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_06_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_07_2D",
};
/** The animations that give the crystal stars' model each star's look. */
const char* const s_StoneAnims[WIN_STONE_COUNT] = {
    "StarStone_Diamond",
    "StarStone_Emerald",
    "StarStone_Gold",
    "StarStone_Ruby",
    "StarStone_Sapphire",
    "StarStone_Garnet",
    "StarStone_Crystal",
};

}  // namespace

/**
 * Copies an effect's handle into `slot`. Only the 0x14 bytes that hold its values are copied, and the handle
 * itself is a temporary that ends right after.
 */
static void CopyHandle(WinSlot& slot, const eft::Handle& handle) {
    std::memcpy(&slot, &handle, 0x14);
}

/** Fixes the sparkle `effect` to the locator "Lct_Eff" of the stone's model. */
// FAKE: a helper that takes the model's handle by value, so that the temporary handles of the caller share
// their stack places as in the original.
static void BindStoneEffect(WinSlot& slot, eft::Effect* effect, gfx::Handle<gfx::models::DefaultObj> stoneModel) {
    for (u32 j = 0; j < static_cast<u32>(effect->m_EmitterCount); j++) {
        if (eft::Emitter* emitter = effect->m_Emitters[j]) {
            emitter->bind(stoneModel, "Lct_Eff", 7);
        }
    }
    effect = slot.ptr;
    effect->m_PauseFlags = 0x20;
    for (s32 j = 0; j < eft::Effect::EMITTER_MAX; j++) {
        if (eft::Emitter* emitter = effect->m_Emitters[j]) {
            emitter->m_PauseFlags = effect->m_PauseFlags;
        }
    }
}

/** Opens the log's crystal star page with the stars found sparkling. */
void winLogStarStoneOpen(WinWork* wp) {
    WinModel& model = g_WinModel;
    winLogPagesHide(wp);
    if (model.m_LogStarStone.m_Parts.empty()) {
        return;
    }
    model.m_LogWindow.playAnim("Wdw_Common_L_In", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Menu_Record_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
    model.m_LogStarStone.show();
    if (model.m_LogStarStone.m_Model != nullptr) {
        model.m_LogStarStone.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 121.0f, 0.0f};
    }
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        Layer& stone = model.m_Stones[i];
        stone.show();
        g_WinWork.stoneScales[i] = 1.0f;
        WinSlot& slot = model.m_Slots[i];
        KillSlot(slot);
        if (i < g_WinWork.stoneCount) {
            CopyHandle(slot, eft::g_Manager->entry(s_StoneEffects[i]));
            auto* bindModel = stone.m_Model;
            BindStoneEffect(slot, slot.ptr, gfx::Handle<gfx::models::DefaultObj>(bindModel->m_Obj));
            stone.playAnim(s_StoneAnims[i], 0, false, false, false);
            stone.m_Model->m_Obj->setFakeHighlightAnisoSpin("Mt_StarStone", 1.0f);
        } else {
            stone.playAnim("StarStone_Gray", 0, false, false, false);
        }
    }
}

namespace {

/** The sounds of the crystal stars turning, in the order they are found. */
// FAKE: `used` keeps it a table of pointers.
__attribute__((used)) const char* const s_StoneVoices[WIN_STONE_COUNT] = {
    "SE_SYS_Menu_StarStone_Turn_DiamondStar",
    "SE_SYS_Menu_StarStone_Turn_EmeraldStar",
    "SE_SYS_Menu_StarStone_Turn_GoldStar",
    "SE_SYS_Menu_StarStone_Turn_RubyStar",
    "SE_SYS_Menu_StarStone_Turn_SapphireStar",
    "SE_SYS_Menu_StarStone_Turn_GarnetStar",
    "SE_SYS_Menu_StarStone_Turn_CrystalStar",
};

}  // namespace

/** Plays the turning sound of crystal star `stone` and the star page's choice sound. */
void winLogStarStoneVoice(WinWork* wp, s32 stone) {
    wp->stoneVoices[stone] = snd::se::Play("", s_StoneVoices[stone], snd::Fade(0.0f), 0.0f, 1.0f);
    wp->stoneDecideVoice = snd::se::Play("", "SE_SYS_Menu_StarStone_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
}

/** Moves the selection of the tattle log's enemy numbers from `prev` to `next`, -1 for none. */
void winLogEnemyCursorAnim(WinWork* wp, s32 prev, s32 next) {
    if (prev == next) {
        return;
    }
    char locator[0x40];
    if (prev >= 0) {
        std::sprintf(locator, "Lct_EnemyNum%02d", prev + 1);
        g_WinModel.m_LogListEnemy.playPartAnim(locator, "Unit_List_Enemy_Default", 0, false, false, false);
    }
    if (next >= 0) {
        std::sprintf(locator, "Lct_EnemyNum%02d", next + 1);
        g_WinModel.m_LogListEnemy.playPartAnim(locator, "Unit_List_Enemy_Select", 0, false, false, false);
    }
}

/** Moves the selected unit of the badge (`list` 0) or recipe (1) log list to `row`. */
void winLogListCursorAnim(WinWork* wp, s32 list, s32 row) {
    s32 prev;
    if (list == 0) {
        prev = g_WinWork.logBadgeView.selected;
    } else if (list == 1) {
        prev = g_WinWork.logFoodView.selected;
    } else {
        return;
    }
    WinModel& model = g_WinModel;
    if (row < 0 || row >= WIN_LOG_LIST_UNIT_COUNT) {
        if (!(prev < 0 || prev >= WIN_LOG_LIST_UNIT_COUNT)) {
            model.m_LogListUnits[prev].playAnim("Unit_List_Icon_Default", 2, false, false, false);
        }
    } else {
        if (prev >= 0 && prev < WIN_LOG_LIST_UNIT_COUNT) {
            model.m_LogListUnits[prev].playAnim("Unit_List_Icon_Default", 2, false, false, false);
        }
        model.m_LogListUnits[row].playAnim("Unit_List_Icon_Select", 2, false, false, false);
    }
    // FAKE: winLogListSelect is in another file, so that the compiler inlines it late, as in the original.
    winLogListSelect(list, row);
}

/** Shows button `index` of the memo's star piece list as chosen, and the one before as not; -1 for none. */
void winMemoStarPieceSelect(WinWork* wp, s32 index) {
    WinModel& model = g_WinModel;
    s32 prev = g_WinWork.memoStarPieceCursor;
    if (index < 0 || index >= WIN_MEMO_BUTTON_COUNT) {
        if (!(prev < 0 || prev >= WIN_MEMO_BUTTON_COUNT)) {
            model.m_MemoStarPieceButtons[prev].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
    } else {
        if (prev >= 0 && prev < WIN_MEMO_BUTTON_COUNT) {
            model.m_MemoStarPieceButtons[prev].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
        model.m_MemoStarPieceButtons[index].playAnim("Btn_Select_Log_Memo_Select", 0, false, false, false);
    }
    g_WinWork.memoStarPieceCursor = index;
}

/** Shows button `index` of the memo's shine sprite list as chosen, and the one before as not; -1 for none. */
void winMemoShineSelect(WinWork* wp, s32 index) {
    WinModel& model = g_WinModel;
    s32 prev = g_WinWork.memoShineCursor;
    if (index < 0 || index >= WIN_MEMO_BUTTON_COUNT) {
        if (!(prev < 0 || prev >= WIN_MEMO_BUTTON_COUNT)) {
            model.m_MemoShineButtons[prev].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
    } else {
        if (prev >= 0 && prev < WIN_MEMO_BUTTON_COUNT) {
            model.m_MemoShineButtons[prev].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        }
        model.m_MemoShineButtons[index].playAnim("Btn_Select_Log_Memo_Select", 0, false, false, false);
    }
    g_WinWork.memoShineCursor = index;
}

/**
 * Sends the menu's cursor finger to `pos` on the screen, unless `pos` is not a number; a place far off the screen
 * is clamped.
 */
void winCursorPosSet(WinWork* wp, const nn::util::Vector3f& pos) {
    float32x4_t v = pos._v;
    f32 x = vgetq_lane_f32(v, 0);
    f32 y = vgetq_lane_f32(v, 1);
    if (wp->cursorX != x || wp->cursorY != y) {
        if (__builtin_isnan(x) || __builtin_isnan(y)) {
            return;
        }
        if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
            x = std::fmax(std::min(x, 1920.0f), -1920.0f);
            y = std::fmax(std::min(x, 1080.0f), -1080.0f);  // BUG: from x, not y
        }
        wp->cursorX = x;
        wp->cursorY = y;
    }
}

/** Sends the cursor finger to the crystal star page's locator for it. */
// FAKE: noinline: the original calls it as a function from winLogStarStoneMain.
__attribute__((noinline)) void winLogStarStoneCursorUpdate(WinWork* wp) {
    Layer& page = g_WinModel.m_LogStarStone;
    if (page.m_Parts.empty() || !page.isShown()) {
        return;
    }
    gfx::lct::Locator* locator = page.findLocator("Lct_C_");
    winCursorPosSet(&g_WinWork, locator == nullptr ? nn::util::Vector3f::ConstantZero
                                                   : static_cast<const nn::util::Vector3f&>(locator->m_WorldPos));
}

/** Shows the units that have a letter when the mail list starts at letter `top`, and hides the others. */
void winMailUnitsUpdate(WinWork* wp, s32 top) {
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        Layer& unit = g_WinModel.m_MailUnits[i];
        s32 row = top + i - 1;
        bool hidden = row < 0 || row >= g_WinWork.mailCount;
        bool shown = unit.isShown();
        if (hidden) {
            if (shown) {
                unit.hideOutOfLine();
            }
        } else if (!shown) {
            unit.show();
        }
    }
}

/** Moves the selected mail unit to `index`. */
void winMailUnitSelect(WinWork* wp, s32 index) {
    WinModel& model = g_WinModel;
    s32 prev = g_WinWork.mailSelected;
    if (index < 0 || index >= WIN_MAIL_UNIT_COUNT) {
        if (!(prev < 0 || prev >= WIN_MAIL_UNIT_COUNT)) {
            model.m_MailUnits[prev].playAnim("Btn_Select_Mail_Default", 4, false, false, false);
        }
    } else {
        if (prev >= 0 && prev < WIN_MAIL_UNIT_COUNT) {
            model.m_MailUnits[prev].playAnim("Btn_Select_Mail_Default", 4, false, false, false);
        }
        model.m_MailUnits[index].playAnim("Btn_Select_Mail_Select", 4, false, false, false);
    }
    g_WinWork.mailSelected = index;
}

/**
 * Puts the scroll bar of the log's badge or recipe list at row `top` of `count`, `visible` rows shown.
 */
void winLogListScrollBar(WinWork* wp, s32 top, s32 count, s32 visible) {
    winScrollBar(g_WinModel.m_LogList.findPartModel("Lct_Scroll"), top, count, visible, "Scroll_L");
}

/** Puts the scroll bar on locator `part` of the memo page at row `top` of `count`, `visible` rows shown. */
void winMemoScrollBar(WinWork* wp, const std::string& part, s32 top, s32 count, s32 visible) {
    winScrollBar(g_WinModel.m_LogMemo.findPartModel(part.c_str()), top, count, visible, "Scroll_L");
}

namespace {

/** The height of locator `name` of the layout, 0 when there is none. */
inline f32 LocatorY(Layer& layer, const char* name) {
    gfx::lct::Locator* locator = layer.findLocator(name);
    const nn::util::Vector3f& pos =
        locator == nullptr ? nn::util::Vector3f::ConstantZero : locator->m_WorldPos;
    return pos.GetY();
}

}  // namespace

/**
 * Scrolls the mail list a quarter of the way towards row `row` and places the mail units; when the first row
 * shown changes, refreshes the list and selects `cursor`.
 */
void winMailListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor) {
    WinModel& model = g_WinModel;
    Layer& menu = model.m_Menus[WIN_MENU_ITEM];
    f32 second = LocatorY(menu, "Lct_Mail01");
    f32 step = std::round(second - LocatorY(menu, "Lct_Mail00"));
    if (std::fabs(step) < 1.0f) {
        return;
    }
    f32 target = step * static_cast<f32>(row);
    f32 prev = *scroll;
    f32 delta = (target - prev) * 0.25f;
    *scroll = std::fabs(delta) > 1.0f ? prev + delta : target;
    f32 now = *scroll;
    f32 size = std::fabs(step);
    f32 rest = std::fabs(now);
    while (rest > size) {
        rest -= size;
    }
    f32 offset = now < 0.0f ? -rest : rest;
    f32 margin = step * 0.5f + 10.0f;
    f32 base = LocatorY(menu, "Lct_Mail00") - step;
    f32 limit = base - margin;
    f32 y = base - offset;
    f32 back = step > 0.0f ? -step : step;
    while (y >= limit) {
        y += back;
    }
    s32 prevTop = static_cast<s32>((step + (prev - margin)) / step);
    s32 newTop = static_cast<s32>((step + (*scroll - margin)) / step);
    if (prevTop != newTop) {
        // FAKE: winMailListUpdate never reads its WinWork, and the original passes none.
        WinWork* unset;
        winMailListUpdate(unset, newTop);
        s32 distance = newTop - row;
        if (static_cast<s32>(distance < 0 ? 0u - static_cast<u32>(distance) : static_cast<u32>(distance)) <= 1 &&
            g_WinWork.itemState != WIN_ITEM_STATE_TABS &&
            g_WinWork.itemState != WIN_ITEM_STATE_SORT) {
            winMailUnitSelect(wp, cursor - newTop + 1);
        }
    }
    *top = newTop;
    f32 first = y - base - step;
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        Layer& unit = model.m_MailUnits[i];
        if (!unit.m_Parts.empty()) {
            menu.attach("Lct_Mail00", &unit, math::Vec3(0.0f, step * static_cast<f32>(i) + first, 0.0f));
        }
    }
}

namespace {

/** Where the story stands against the event called `name` (pouch::GswEvent::CompareNo). */
inline s32 CompareEvent(const char* name) {
    // FAKE: CompareNo works on the global pouch and never reads its object, and the original passes none.
    const pouch::GswEvent* event;
    return event->CompareNo(as::string(name).c_str());
}

}  // namespace

/**
 * The chapter the story is in: 1 to 9, and 10 once the last one has ended. winGetGalleryChapter counts the
 * same by the events that open each chapter's gallery entries.
 */
s32 winGetChapter() {
    if (CompareEvent("STG0_END") == -1) {
        return 1;
    }
    if (CompareEvent("STG1_END") == -1) {
        return 2;
    }
    if (CompareEvent("STG2_END") == -1) {
        return 3;
    }
    if (CompareEvent("STG3_END") == -1) {
        return 4;
    }
    if (CompareEvent("STG4_END") == -1) {
        return 5;
    }
    if (CompareEvent("STG5_END") == -1) {
        return 6;
    }
    if (CompareEvent("STG6_END") == -1) {
        return 7;
    }
    if (CompareEvent("STG7_END") == -1) {
        return 8;
    }
    if (CompareEvent("STG8_END") == -1) {
        return 9;
    }
    return 10;
}

/** How far the story has come for the galleries: one more than the last chapter finished. */
s32 winGetGalleryChapter() {
    if (CompareEvent("STG0_END") == -1) {
        return 1;
    }
    if (CompareEvent("STG1_30") == -1) {
        return 2;
    }
    if (CompareEvent("STG2_40") == -1) {
        return 3;
    }
    if (CompareEvent("STG3_50") == -1) {
        return 4;
    }
    if (CompareEvent("STG4_30") == -1) {
        return 5;
    }
    if (CompareEvent("STG5_60") == -1) {
        return 6;
    }
    if (CompareEvent("STG6_70") == -1) {
        return 7;
    }
    if (CompareEvent("STG7_52") == -1) {
        return 8;
    }
    if (CompareEvent("STG8_END") == -1) {
        return 9;
    }
    return 10;
}

/**
 * Clears the `count` lists of a gallery (the art's or the sound's), one for each chapter.
 */
inline void winGalleryListClear(WinGalleryList* lists, s32 count) {
    for (s32 i = 0; i < count; i++) {
        lists[i].cursor = 0;
        lists[i].selected = 0;
        lists[i].top = 0;
        lists[i].row = 0;
        lists[i].scroll = 0.0f;
        lists[i].settled = false;
    }
}

/** WinWork::sortUsed as winReInit leaves it: the last four kinds count as sorted already. */
static const bool s_SortUsedReset[8] = {false, false, false, false, true, true, true, true};

/**
 * Clears the menu's work for a new map: the work's members and the lists it holds (the mail, the log's
 * lists). Called on map setup and release.
 */
void winReInit(WinWork* wp) {
    // FAKE: the address is taken here, and the eight flags are copied as one value below, so that they are
    // stored at once as in the original.
    bool* used = wp->sortUsed;
    wp->flags = 0;
    wp->hold = 0;
    wp->trigger = 0;
    wp->triggerRepeat = 0;
    wp->stickHold = 0;
    wp->repeat = 0;
    wp->stickRepeat = 0;
    wp->lectureStep = WIN_LECTURE_STEP_R1;
    wp->openPage = 0;
    wp->openRequested = false;
    wp->openStep = WIN_OPEN_STEP_CLOSED;
    wp->state = WIN_STATE_OPEN;
    wp->lockCount = 0;
    wp->workBlock = nullptr;
    wp->rootStarted = false;
    wp->tab = 0;
    wp->tabCount = 0;
    for (s32 i = 0; i < 6; i++) {
        WinTab& tab = wp->tabs[i];
        tab.menu = 0;
        tab.x = 0.0f;
        tab.y = 0.0f;
        tab.state = WIN_TAB_STATE_OPEN;
        tab.timer = 0;
        tab.msg = nullptr;
    }
    for (s32 i = 0; i < 6; i++) {
        WinSheet& sheet = wp->sheets[i];
        sheet.menu = 0;
        sheet.x = 0.0f;
        sheet.y = 0.0f;
        sheet.state = WIN_SHEET_STATE_OPEN;
        sheet.timer = 0;
    }
    wp->sortReturnState = 0;
    wp->rootTextX = 0.0f;
    wp->rootTextY = 0.0f;
    wp->rootTextState = 0;
    wp->rootTextTimer = 0;
    wp->menuTextMenu = 0;
    wp->menuText.clear();
    wp->menuTextLine = 0;
    wp->menuTextLines = 0;
    wp->cursorPosX = 0.0f;
    wp->cursorPosY = 0.0f;
    wp->cursorPosZ = 160.0f;
    wp->cursorX = 0.0f;
    wp->cursorY = 0.0f;
    wp->marioCursor = 0;
    wp->sortX = 0.0f;
    wp->sortY = 0.0f;
    wp->sortToX = 0.0f;
    wp->sortToY = 0.0f;
    wp->sortCursor = 0;
    wp->sortCount = 0;
    wp->sortState = WIN_SORT_STATE_CLOSED;
    wp->sortDescending = 0;
    wp->sortKind = 0;
    // FAKE: the last four kinds before the flags and the first four after them: the original's store order.
    for (s32 i = 4; i < 8; i++) {
        wp->sortTypes[i] = 0;
    }
    std::memcpy(used, s_SortUsedReset, sizeof(s_SortUsedReset));
    for (s32 i = 0; i < 4; i++) {
        wp->sortTypes[i] = 0;
    }
    wp->reserved_22c = 0;
    wp->reserved_230 = 0;
    wp->marioState = 0;
    wp->reserved_238 = 0;
    wp->marioSkillCount = 0;
    wp->partyChanged = 0;
    for (s32 i = 0; i < 7; i++) {
        wp->partyIds[i] = 0;
    }
    wp->partyEntry = 0;
    wp->partyCursor = 0;
    wp->partyCount = 0;
    wp->partyAngle = 0.0f;
    wp->partyAngleTo = 0.0f;
    for (s32 i = 0; i < 4; i++) {
        wp->reserved_28c[i] = 0;
    }
    wp->partyFront = 0;
    wp->partyTimer = 0.0f;
    wp->partyState = WIN_PARTY_STATE_WHEEL;
    wp->partySkillCount = 0;
    wp->partySkill = 0;
    wp->itemState = 0;
    wp->itemList = 0;
    wp->itemCursor[0] = 0;
    wp->itemCursor[1] = 0;
    wp->itemTop[0] = 0;
    wp->itemTop[1] = 0;
    wp->itemScroll[0] = 0.0f;
    wp->itemScroll[1] = 0.0f;
    wp->itemScrollTo[0] = 0.0f;
    wp->itemScrollTo[1] = 0.0f;
    wp->lugBook = 0;
    wp->lugBookPages = 0;
    wp->lugBookPage = 0;
    wp->mailScroll = 0.0f;
    wp->mailCount = 0;
    wp->mailSelect = 0;
    wp->mailSelected = 0;
    wp->mailCursor = 0;
    wp->mailTop = 0;
    wp->mails.clear();
    wp->mailOpenScroll = 0.0f;
    wp->mailOpenScrollTo = 0.0f;
    wp->mailOpenScrollMax = 0.0f;
    wp->mailOpenId.clear();
    wp->mailVoice = snd::Handle();
    wp->badgeState = 0;
    wp->badgeList = 0;
    wp->badgeCursor[0] = 0;
    wp->badgeCursor[1] = 0;
    wp->badgeTop[0] = 0;
    wp->badgeTop[1] = 0;
    wp->badgeScroll[0] = 0.0f;
    wp->badgeScroll[1] = 0.0f;
    wp->badgeScrollTo[0] = 0.0f;
    wp->badgeScrollTo[1] = 0.0f;
    std::memset(&wp->useItem, 0, offsetof(WinWork, pad_463) - offsetof(WinWork, useItem));
    for (s32 i = 0; i < 200; i++) {
        wp->badgeEntries[i].have = false;
        wp->badgeEntries[i].slot = 0;
        wp->badgeEntries[i].id = 0;
    }
    wp->badgeEntryCount = 0;
    wp->logState = 0;
    wp->logMenu = 0;
    wp->logCursor = 0;
    wp->logTextCount = 0;
    for (s32 i = 0; i < 8; i++) {
        wp->logTexts[i].page = 0;
        wp->logTexts[i].text.clear();
        wp->logTexts[i].enabled = false;
    }
    wp->logMapPlateState = WIN_LOG_MAP_PLATE_OUT;
    wp->logMapState = WIN_LOG_MAP_STATE_MOVE;
    wp->logMapOpen = false;
    wp->logEntries.clear();
    wp->logMapScroll = math::Vec3Static::Zero();
    wp->logMapZoomFrom = math::Vec3Static::Zero();
    wp->logMapZoomTo = math::Vec3Static::Zero();
    wp->logMapZoomed = false;
    wp->logMapZooming = false;
    wp->logMapZoomTime = 0.0f;
    wp->logMapCursor = -1;
    wp->stoneCount = 0;
    wp->stoneCursor = 0;
    wp->stoneAngle = 0.0f;
    wp->stonePhase = 0.0f;
    for (s32 i = 0; i < 7; i++) {
        wp->stoneScales[i] = 0.0f;
    }
    for (s32 i = 0; i < 6; i++) {
        wp->stoneVoices[i] = snd::Handle();
    }
    wp->stoneDecideVoice = snd::Handle();
    wp->stoneVoices[6] = snd::Handle();  // FAKE: apart from the loop, for the original's store order
    std::memset(&wp->logBadgeCount, 0, offsetof(WinWork, logEnemies) - offsetof(WinWork, logBadgeCount));
    wp->logEnemies.clear();
    wp->memoState = 0;
    wp->memoPage = 0;
    wp->memoScroll = 0.0f;
    wp->memoScrollTo = 0.0f;
    wp->memoScrollMax[0] = 0.0f;
    wp->memoScrollMax[1] = 0.0f;
    wp->memoDetailScrollMax[0] = 0.0f;
    wp->memoDetailScrollMax[1] = 0.0f;
    if (!wp->memoStarPieces.empty()) {
        for (size_t i = 0; i < wp->memoStarPieces.size(); i++) {
            wp->memoStarPieces[i].clear();
        }
    }
    wp->memoStarPieces.clear();
    wp->memoStarPieceIndex = 0;
    wp->memoStarPieceCursor = 0;
    wp->memoStarPieceTop = 0;
    wp->memoStarPieceRow = 0;
    wp->memoStarPieceScroll = 0.0f;
    if (!wp->memoShines.empty()) {
        for (size_t i = 0; i < wp->memoShines.size(); i++) {
            wp->memoShines[i].clear();
        }
    }
    wp->memoShines.clear();
    wp->memoShineIndex = 0;
    wp->memoShineCursor = 0;
    wp->memoShineTop = 0;
    wp->memoShineRow = 0;
    wp->memoShineScroll = 0.0f;
    wp->logMessage0.clear();
    wp->logMessage1.clear();
    wp->logMessage2.clear();
    wp->logMessage3.clear();
    wp->logVoice = snd::Handle();
    wp->galleryState = 0;
    wp->galleryCount = 0;
    wp->artChapter = 0;
    wp->artSelected = 0;
    winGalleryListClear(wp->artLists, 10);
    wp->artZoomed = false;
    wp->artZoomTime = 0.0f;
    wp->logPos = math::Vec3Static::Zero();
    wp->artView = nullptr;
    wp->soundChapter = 0;
    winGalleryListClear(wp->soundLists, 10);
    wp->soundNostalgic = false;
    wp->soundPaused = false;
    wp->soundPlayMode = 0;
    wp->soundTrack = nullptr;
    wp->soundTracks.clear();
    wp->soundTitleScroll = 0.0f;
    wp->settingCursor = 0;
    wp->settingState = WIN_SETTING_STATE_PAGE;
    wp->settingTitleBackStep = 0;
    wp->settingSelector = nullptr;
    wp->message.reset();
    wp->settingVibeOpen = 0;
    wp->settingBrightOpen = 0;
    wp->reserved_1828 = 0;
    wp->useWindows[0] = 0;
    wp->useWindows[1] = 0;
    wp->itemRowHeight = 0.0f;
    wp->shownMenus[0] = 0;
    wp->shownMenus[1] = 0;
}

/** Fades out the menu's thin black fade, if its layout is up. */
// FAKE: noinline: the original calls it as a function from winMarioMain.
__attribute__((noinline)) void winFadeThinOut() {
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
}

/**
 * The world matrix of the locator on bone `name` of `layer`, or null. When there is none yet, the model's
 * bones are calculated, the locator is made and looked up again.
 */
// FAKE: always_inline, so that the menu loop below holds a copy for each menu as in the original.
inline __attribute__((always_inline)) const nn::util::MatrixRowMajor4x3fType* GetLocatorWorldMtx(
    Layer& layer, const char* name) {
    BindModel* model = layer.m_Model;
    if (model != nullptr) {
        gfx::lct::Locator* locator = model->findLocator(name);
        if (locator != nullptr && locator->m_Skeleton->GetWorldMtxArray() != nullptr) {
            return &locator->m_Skeleton->GetWorldMtxArray()[locator->m_BoneIndex];
        }
        model = layer.m_Model;
    }
    // FAKE: an empty asm hides `model`, so that it is tested again after it was found to be null.
    FAKE_VALUE(model);
    if (model != nullptr) {
        static_cast<nn::g3d::ModelObj*>(model->m_Obj->getG3dModel())
            ->CalculateWorld(nn::util::MatrixRowMajor4x3f::ConstantIdentity);
        layer.m_Model->m_Obj->m_Locators->find(name);
        gfx::lct::Locator* locator = layer.m_Model != nullptr ? layer.m_Model->findLocator(name) : nullptr;
        if (locator != nullptr && locator->m_Skeleton->GetWorldMtxArray() != nullptr) {
            return &locator->m_Skeleton->GetWorldMtxArray()[locator->m_BoneIndex];
        }
    }
    return nullptr;
}

/**
 * Runs the menu's layouts for a frame: builds the frame once it has loaded, and moves the open menu's sheet
 * in or out.
 */
void winModelUpdate() {
    WinModel& model = g_WinModel;
    if (model.m_Common.isLoaded() && model.m_Common.m_Parts.empty()) {
        model.m_Common.build();
        if (model.m_Common.m_Model != nullptr) {
            model.m_Common.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 2.0f, 0.0f};
        }
        model.m_Common.hide();
    }
    model.m_Common.update();

// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < WIN_MENU_COUNT; i++) {
        const char* sheet = g_WinWork.shownMenus[1] == i ? "Lct_Sheet_Out" : "Lct_Sheet";
        if (const nn::util::MatrixRowMajor4x3fType* worldMtx = GetLocatorWorldMtx(model.m_Common, sheet)) {
            std::memmove(&model.m_Menus[i].m_Matrix, worldMtx, sizeof(model.m_Menus[i].m_Matrix));
        }
        model.m_Menus[i].update();
    }
    model.m_SystemKey.update();

// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < WIN_SOUND_BUTTON_COUNT; i++) {
        Layer& btn = model.m_SoundButtons[i];
        if (btn.m_Parts.empty() && btn.isLoaded()) {
            btn.build();
            btn.hide();
        }
    }

    model.m_LogWindow.update();
    model.m_SettingWindow.update();
    model.m_Fade.update();
    model.m_FrontFade.update();
    model.m_CursorFinger.update();
    model.m_ItemWindow.update();

    if (model.m_LogMapMarioChr.m_Parts.empty() && model.m_LogMapMarioChr.isLoaded()) {
        model.m_LogMapMarioChr.build();
        model.m_LogMapMarioChr.hide();
    }

    for (const auto& entry : g_Manager->m_Binds) {
        Layer* layer = entry.second;
        if (layer->m_Parts.empty() && layer->isLoaded()) {
            layer->build();
        }
        if (!layer->m_IsAttached) {
            layer->update();
        }
    }
}

/**
 * Whether the pause menu may open now: not while hidden, while Mario cannot act, while one of the two field
 * managers is busy, or while L is held.
 */
bool winCanOpen() {
    if (g_WinWork.flags & WIN_HIDDEN) {
        return false;
    }
    if (wld::fld::g_Manager != nullptr && wld::fld::g_Manager->m_PlayerManager != nullptr &&
        wld::fld::g_Manager->m_PlayerManager->find("mario") != nullptr) {
        if (wld::fld::g_Manager->m_PlayerManager->find("mario")->m_SystemCtrl->type !=
            wld::fld::player::SYSTEM_CTRL_NONE) {
            return false;
        }
        if (!wld::fld::g_Manager->m_PlayerManager->find("mario")->canAct()) {
            return false;
        }
    }
    if (fade::g_Manager->m_Fades[0] != nullptr && !fade::g_Manager->m_Fades[0]->isEnd()) {
        return false;
    }
    if (fade::g_Manager->m_Fades[1] != nullptr && !fade::g_Manager->m_Fades[1]->isEnd()) {
        return false;
    }
    return !(pouch::g_PouchData->buttonHold[0] & WIN_KEY_L_ONLY);
}

/**
 * The menu's frame: opens the menu on its buttons, runs it and closes it (GameCube TTYD's winMain). Called
 * every frame by the field manager.
 */
void winMain() {
    WinWork* wp = &g_WinWork;
    if ((wp->flags & WIN_OPEN_DISABLED) != 0 || wld::GetSeq() != wld::SEQ_GAME) {
        return;
    }
    if (wld::fld::g_Manager->m_NoMenu || wld::fld::g_Manager->m_BattleStarting ||
        wld::fld::g_Manager->m_RequestGameOver) {
        return;
    }
    pouch::PouchData* pouch = pouch::g_PouchData;
    wp->hold = pouch->buttonHold[0];
    wp->trigger = pouch->buttonTrigger;
    wp->triggerRepeat = pouch->buttonRepeat[0];
    wp->stickHold = pouch->stickHold[0];
    wp->repeat = pouch->stickTrigger;
    wp->stickRepeat = pouch->stickRepeat[0];
    // The direction buttons count as the stick's directions too, left and right also as themselves.
    wld::SetKeyDir(wp->stickHold, wp->hold, WIN_KEY_PAD_LEFT, WIN_KEY_STICK_LEFT);
    wld::SetKeyDir(wp->stickHold, wp->hold, WIN_KEY_PAD_RIGHT, WIN_KEY_STICK_RIGHT);
    wld::SetKeyDir(wp->stickHold, wp->hold, WIN_KEY_PAD_UP, WIN_KEY_STICK_UP);
    wld::SetKeyDir(wp->stickHold, wp->hold, WIN_KEY_PAD_DOWN, WIN_KEY_STICK_DOWN);
    wld::SetKeyDir(wp->repeat, wp->trigger, WIN_KEY_PAD_LEFT, WIN_KEY_STICK_LEFT);
    wld::SetKeyDir(wp->repeat, wp->trigger, WIN_KEY_PAD_RIGHT, WIN_KEY_STICK_RIGHT);
    wld::SetKeyDir(wp->repeat, wp->trigger, WIN_KEY_PAD_UP, WIN_KEY_STICK_UP);
    wld::SetKeyDir(wp->repeat, wp->trigger, WIN_KEY_PAD_DOWN, WIN_KEY_STICK_DOWN);
    wld::SetKeyDir(wp->stickRepeat, wp->triggerRepeat, WIN_KEY_PAD_LEFT, WIN_KEY_STICK_LEFT);
    wld::SetKeyDir(wp->stickRepeat, wp->triggerRepeat, WIN_KEY_PAD_RIGHT, WIN_KEY_STICK_RIGHT);
    wld::SetKeyDir(wp->stickRepeat, wp->triggerRepeat, WIN_KEY_PAD_UP, WIN_KEY_STICK_UP);
    wld::SetKeyDir(wp->stickRepeat, wp->triggerRepeat, WIN_KEY_PAD_DOWN, WIN_KEY_STICK_DOWN);
    wld::SetKeyDir(wp->stickHold, wp->hold, WIN_KEY_PAD_LEFT, WIN_KEY_PAD_LEFT);
    wld::SetKeyDir(wp->stickHold, wp->hold, WIN_KEY_PAD_RIGHT, WIN_KEY_PAD_RIGHT);
    wld::SetKeyDir(wp->repeat, wp->trigger, WIN_KEY_PAD_LEFT, WIN_KEY_PAD_LEFT);
    wld::SetKeyDir(wp->repeat, wp->trigger, WIN_KEY_PAD_RIGHT, WIN_KEY_PAD_RIGHT);
    wld::SetKeyDir(wp->stickRepeat, wp->triggerRepeat, WIN_KEY_PAD_LEFT, WIN_KEY_PAD_LEFT);
    wld::SetKeyDir(wp->stickRepeat, wp->triggerRepeat, WIN_KEY_PAD_RIGHT, WIN_KEY_PAD_RIGHT);
    if (wp->lockCount >= 1) {
        wp->hold = 0;
        wp->trigger = 0;
        wp->triggerRepeat = 0;
        wp->stickHold = 0;
        wp->repeat = 0;
        wp->stickRepeat = 0;
    }
    if (wp->flags & WIN_HIDDEN) {
        if (wp->flags & WIN_LECTURE_KEY_OFF) {
            wp->hold = 0;
            wp->trigger = 0;
            wp->triggerRepeat = 0;
            wp->stickHold = 0;
            wp->repeat = 0;
            wp->stickRepeat = 0;
        } else {
            // The lecture of the menu wants R three times, then A, and ends when the menu closes.
            switch (wp->lectureStep) {
            case WIN_LECTURE_STEP_R1:
            case WIN_LECTURE_STEP_R2:
            case WIN_LECTURE_STEP_R3:
                wp->hold = 0;
                wp->trigger &= WIN_KEY_R;
                wp->triggerRepeat = 0;
                wp->stickHold = 0;
                wp->repeat = 0;
                wp->stickRepeat = 0;
                if (wp->trigger != 0) {
                    wp->lectureStep++;
                }
                break;
            case WIN_LECTURE_STEP_A:
                wp->hold = 0;
                wp->trigger &= WIN_KEY_A;
                wp->triggerRepeat = 0;
                wp->stickHold = 0;
                wp->repeat = 0;
                wp->stickRepeat = 0;
                if (wp->trigger != 0) {
                    wp->lectureStep = WIN_LECTURE_STEP_CLOSE;
                }
                break;
            case WIN_LECTURE_STEP_CLOSE:
                if (wp->state >= WIN_STATE_CLOSE) {
                    wp->lectureStep = WIN_LECTURE_STEP_END;
                }
                break;
            }
        }
    }

    switch (wp->openStep) {
    case WIN_OPEN_STEP_CLOSED:
        if (wp->flags & WIN_HIDDEN) {
            wp->openPage = 0;
        } else {
            if (!wp->openRequested) {
                break;
            }
            wp->openRequested = false;
        }
        for (s32 i = 0; i < 4; i++) {
            pouch->cameraShake[i] = 2;
        }
        wp->state = WIN_STATE_OPEN;
        if (std::strncmp(pouch->mapName.c_str(), "yuu_", 4) == 0) {
            wp->openStep = WIN_OPEN_STEP_STOPPED;
        } else {
            wp->openStep = WIN_OPEN_STEP_LOAD;
            winOpen();
        }
        break;
    case WIN_OPEN_STEP_LOAD: {
        bool loaded = true;
        for (s32 i = 0; i < WIN_PARTY_CHR_COUNT; i++) {
            if (!g_WinModel.m_PartyChrs[1 + i].isLoaded()) {
                loaded = false;
                break;
            }
        }
        if (!loaded || !g_WinModel.m_MarioChr.isLoaded() || !g_WinModel.m_LogMapMarioChr.isLoaded()) {
            break;
        }
        for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
            if (!g_WinModel.m_Stones[i].isLoaded()) {
                loaded = false;
                break;
            }
        }
        if (loaded) {
            wp->openStep++;
        }
        break;
    }
    case WIN_OPEN_STEP_RUN:
        switch (winRootMain(wp)) {
        case -1:
            wp->openStep++;
            break;
        case -2:
            wp->openStep = WIN_OPEN_STEP_CHANGE_PARTY;
            break;
        case -3:
            if (wp->useItem == wld::fld::data::GetItemIndex("ITEM_KEY_GHOST_DIARY")) {
                wp->openStep = WIN_OPEN_STEP_DIARY;
            } else {
                wp->openStep = WIN_OPEN_STEP_USE_ITEM;
            }
            break;
        }
        break;
    case WIN_OPEN_STEP_END: {
        StatusValues values;
        GetStatusValues(&values);
        StatusValues& shown = g_StatusWork.shown;
        shown.hp = values.hp;
        shown.maxHp = values.maxHp;
        shown.fp = values.fp;
        shown.maxFp = values.maxFp;
        shown.apShown = shown.ap = values.ap;
        shown.maxAp = values.maxAp;
        shown.starPoint = values.starPoint;
        shown.coin = values.coin;
        shown.partyId = values.partyId;
        if (values.partyId != 0) {
            shown.partyHp = values.partyHp;
            shown.partyMaxHp = values.partyMaxHp;
        }
        winOpenFinalize();
        wp->flags = 0;
        wp->openStep = WIN_OPEN_STEP_CLOSED;
        return;
    }
    }

    switch (wp->openStep) {
    case WIN_OPEN_STEP_CHANGE_PARTY:
        wp->openStep = WIN_OPEN_STEP_CHANGE_PARTY_RUN;
        // fall through
    case WIN_OPEN_STEP_CHANGE_PARTY_RUN: {
        {
            as::ContextHandle ctx = as::g_Manager->createNamedContext(
                "ui_party_change", as::ScriptHandle(), "void party::ui_party_change()",
                0, wld::fld::RUN_CTRL_MENU, as::CONTEXT_MAIN_THREAD);
            u32 id = wp->partyIds[wp->partyCursor];
            as::string name(id > 7 ? "\xe4\xb8\x8d\xe6\x98\x8e" : wld::fld::party::g_PartyNames[id]);
            if (as::Context* c = ctx.get()) {
                c->m_LocalWork[0].refString() = name;
                as::g_Manager->executeContext(ctx);
            }
        }
        wp->openStep = WIN_OPEN_STEP_END;
        return;
    }
    case WIN_OPEN_STEP_USE_ITEM:
        wp->openStep = WIN_OPEN_STEP_USE_ITEM_END;
        pouch::g_PouchData->removeItemIndex(wld::fld::data::GetItemName(wp->useItem), wp->useItemSlot);
        break;
    case WIN_OPEN_STEP_USE_ITEM_END:
        wp->openStep = WIN_OPEN_STEP_END;
        return;
    case WIN_OPEN_STEP_DIARY: {
        as::ContextHandle ctx = as::g_Manager->createNamedContext(
            "evt_diary", wld::fld::g_Manager->m_GmapManager->getGmap()->getScript(), "void rsh::evt_diary()",
            0, wld::fld::RUN_CTRL_MENU,
            as::CONTEXT_MAIN_THREAD);
        wp->openStep++;
        break;
    }
    case WIN_OPEN_STEP_DIARY_END:
        wp->openStep = WIN_OPEN_STEP_END;
        return;
    case WIN_OPEN_STEP_STOP:
        wp->openStep = WIN_OPEN_STEP_STOPPED;
        return;
    }
    if (wp->openStep == WIN_OPEN_STEP_RUN) {
        winRootDisp(0, wp);
    }
}

/**
 * Where locator `lct` of the part `part` of menu `menu`'s layout is ("part/lct" in `part` works too); zero
 * while that layout is not built.
 */
math::Vec3 winGetLocatorPos(WinWork* wp, s32 menu, const char* part, const char* lct) {
    (void)wp;
    Layer& layer = g_WinModel.m_Menus[menu];
    if (layer.m_Parts.empty()) {
        static const math::Vec3 s_Zero(nn::util::Vector3f::Zero());
        return s_Zero;
    }
    std::string path = part;
    std::vector<std::string> names;
    util::Split(names, path, '/');
    if (names.size() == 2) {
        part = names[0].c_str();
        lct = names[1].c_str();
    }
    return layer.getLocatorPos(part, lct);
}

/**
 * The model on locator `part` of menu `menu`'s layout, the layout's own model for a null `part`; null while
 * that layout is not built.
 */
BindModel* winGetMenuModel(WinWork* wp, s32 menu, const char* part) {
    (void)wp;
    Layer& layer = g_WinModel.m_Menus[menu];
    if (layer.m_Parts.empty()) {
        return nullptr;
    }
    return part != nullptr ? layer.findPartModel(part) : layer.m_Model;
}

/** The width of `length` units of `text` printed by a copy of the writer. */
inline f32 MeasureMenuText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer(*writer);
    f32 width = printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    return width;
}

/**
 * Prints message `msgLabel` with `text` for its value on node `node` of `part` of `layer` and returns the width.
 * Without a message the node is emptied; that and a missing node return 0.
 */
s32 winCalcTextWidth(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                     const char* text) {
    (void)wp;
    UI* ui = layer->findUI(part, node);
    if (ui == nullptr) {
        return 0;
    }
    if (msgLabel == nullptr) {
        msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer.get();
        writer->StartPrint();
        writer->EndPrint();
        return 0;
    }
    msg::pm2::InsertValues values;
    values.values[0] = text;
    char16_t buf[0x80];
    size_t length = msg::pm2::ExpandText(values, buf, 0x100, msgLabel);
    msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer.get();
    msg::SetTextStyle(writer, msgLabel);
    writer->StartPrint();
    writer->resetCursor();
    s32 width = static_cast<s32>(MeasureMenuText(writer, buf, static_cast<s32>(length)));
    writer->EndPrint();
    return width;
}

/** The same with two values. */
s32 winCalcTextWidth(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                     s32 value0, s32 value1) {
    (void)wp;
    UI* ui = layer->findUI(part, node);
    if (ui == nullptr) {
        return 0;
    }
    if (msgLabel == nullptr) {
        msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer.get();
        writer->StartPrint();
        writer->EndPrint();
        return 0;
    }
    msg::pm2::InsertValues values;
    values.values[0] = value0;
    values.values[1] = value1;
    char16_t buf[0x80];
    size_t length = msg::pm2::ExpandText(values, buf, 0x100, msgLabel);
    msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer.get();
    msg::SetTextStyle(writer, msgLabel);
    writer->StartPrint();
    writer->resetCursor();
    s32 width = static_cast<s32>(MeasureMenuText(writer, buf, static_cast<s32>(length)));
    writer->EndPrint();
    return width;
}

/** Prints `length` units of `text` from the writer's cursor, through a copy of its base writer. */
inline void PrintMenuText(msg::TextWriter* writer, const char16_t* text, s32 length) {
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
}

/** Sets menu `menu`'s text `node` ("part/node" too) from message `msgLabel` with two values. */
// FAKE: noinline: the original calls it as a function, and clang would inline it.
__attribute__((noinline)) void winMenuSetText(WinWork* wp, s32 menu, const char* node, const char* msgLabel,
                                              s32 value0, s32 value1) {
    (void)wp;
    Layer& layer = g_WinModel.m_Menus[menu];
    if (layer.m_Parts.empty()) {
        return;
    }
    UI* ui = layer.findUI(node);
    if (ui == nullptr) {
        return;
    }
    msg::pm2::InsertValues values;
    values.values[0] = value0;
    values.values[1] = value1;
    char16_t buf[0x80];
    size_t length = msg::pm2::ExpandText(values, buf, sizeof(buf), msgLabel);
    msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer.get();
    msg::SetTextStyle(writer, msgLabel);
    writer->StartPrint();
    writer->resetCursor();
    PrintMenuText(writer, buf, static_cast<s32>(length));
    writer->EndPrint();
}

/**
 * Prints message `msgLabel` with `text` for its value on node `node` of part `part` of `layer` and returns the
 * width (winCalcTextWidth); nothing and 0 while the layer is not built.
 */
s32 winSetPartText(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                   const char* text) {
    if (layer->m_Parts.empty()) {
        return 0;
    }
    return winCalcTextWidth(wp, layer, part, node, msgLabel, text);
}

/** The same with two values. */
s32 winSetPartText(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                   s32 value0, s32 value1) {
    if (layer->m_Parts.empty()) {
        return 0;
    }
    return winCalcTextWidth(wp, layer, part, node, msgLabel, value0, value1);
}

/** Plays animation `anim` on the whole layout of menu `menu`. */
void winMenuPlayAnim(WinWork* wp, s32 menu, const char* anim, s32 channel, bool force, bool sync, bool stop) {
    g_WinModel.m_Menus[menu].playAnim(anim, channel, force, sync, stop);
}

/** Plays animation `anim` on part `part` of menu `menu`. */
void winMenuPlayPartAnim(WinWork* wp, s32 menu, const char* part, const char* anim, s32 channel, bool force,
                         bool sync, bool stop) {
    g_WinModel.m_Menus[menu].playPartAnim(part, anim, channel, force, sync, stop);
}

/** The weapon called `name`, null when there is none. */
const wld::btl::data::WEAPON* winGetWeapon(const char* name) {
    const snd::fnd::StringFind<wld::btl::data::WEAPON>& table = wld::btl::data::g_WeaponTable;
    u32 hash = snd::fnd::CalcCrc32(name, 0);
    snd::fnd::StringFind<wld::btl::data::WEAPON>::SearchData** found =
        table.Search(table.m_Sorted, table.m_Count, hash, name, 0);
    return found != nullptr ? (*found)->m_Data : nullptr;
}

const char* const g_WinStoneNames[WIN_STONE_COUNT] = {
    "in_diamond_star", "in_emerald_star", "in_gold_star", "in_ruby_star",
    "in_sapphire_star", "in_garnet_star", "in_crystal_star"};

/** Shows the name of crystal star `stone` on the star page, in the first or the second of its two messages. */
void winLogStarStoneNameSet(WinWork* wp, s32 stone, bool first) {
    (void)wp;
    if (g_WinModel.m_LogStarStone.m_Parts.empty()) {
        return;
    }
    std::string node = "Txt_StarStone_Name";
    std::string msgLabel = first ? "MainMenuLog_StarStone01" : "MainMenuLog_StarStone02";
    std::string name = g_WinStoneNames[stone];
    setLayerText(&g_WinModel.m_LogStarStone, node, msgLabel, name);
}

/** Prints message `msgLabel` with `text` for its value on node `node` ("part/node") of `layer`. */
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel, const std::string& text) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (layer->m_Model == nullptr || layer->m_Root == nullptr) {
            return;
        }
        ui = layer->findUI(layer->m_Model, node.c_str());
        // FAKE: an empty asm keeps the ends of the two branches from being merged.
        FAKE_BARRIER();
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        ui = layer->findUI(part.c_str(), name.c_str());
    }
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    msg::SetTextStyle(writer, msgLabel.c_str());
    writer->StartPrint();
    writer->SetCursor(writer->m_OriginX, writer->m_OriginY);
    msg::pm2::InsertValues values;
    values.values[0] = text.c_str();
    char16_t buf[0x200];
    size_t length = msg::pm2::ExpandText(values, buf, sizeof(buf), msgLabel.c_str());
    writer->Print(msg::AsU16(buf), static_cast<s32>(length));
    // FAKE: another use of the writer, so that the cursor is stored through it and not through its base class.
    FAKE_USE_VOLATILE(writer);
    writer->EndPrint();
}

/** Where a crystal star `deg` degrees round the star page's orbit sits (tilted 15 degrees). */
static math::Vec3 StoneOrbitPos(f32 deg) {
    math::Mtx43 rotX, rotY;
    rotX.SetRotateAxis('x', 15.0f);
    rotY.SetRotateAxis('y', deg);
    return rotX.Transform(rotY.Transform(math::Vec3(0.0f, 0.0f, 500.0f)));
}

/**
 * Turns the seven crystal stars of the star page around the page's centre, `angle` degrees from the first,
 * while the page is shown. The argument passed for the work is not used: it reads g_WinWork.
 */
void winLogStarStonePlace(WinWork*, f32 angle) {
    WinModel& model = g_WinModel;
    if (model.m_LogStarStone.m_Parts.empty() || !model.m_LogStarStone.isShown()) {
        return;
    }
    WinWork* wp = &g_WinWork;
    wp->stonePhase += pouch::g_PouchData->fieldTimeStep * 0.006f;
    if (wp->stonePhase > 1.0f) {
        wp->stonePhase -= 1.0f;
    }

    f32 frontZ = StoneOrbitPos(0.0f).get_z();
    f32 backZ = StoneOrbitPos(180.0f).get_z();
    f32 depth = frontZ - backZ;
    f32 maxScale = nn::util::FloatPi * 2.0f * 10.0f;

    static const f32 s_Offsets[7] = {0.0f, 0.3f, 0.9f, 0.5f, 0.1f, 0.8f, 0.6f};
    for (s32 i = 0; i < 7; i++) {
        Layer& stone = model.m_Stones[i];
        // FAKE: isVisible is isShown under a second name in another file: with isShown itself the compiler gives this
        // loop a second counter, which the original does not have.
        if (!stone.isVisible()) {
            continue;
        }
        std::string name = "Lct_StarStone_" + std::to_string(i + 1);
        gfx::lct::Locator* lct = model.m_LogStarStone.findLocator(name.c_str());
        if (lct == nullptr) {
            continue;
        }
        lct->m_IsEnabled = true;
        f32 deg = static_cast<f32>(i) * (360.0f / 7.0f) - angle;
        math::Vec3 pos = StoneOrbitPos(deg);
        f32 t = (pos.get_z() - backZ) / depth;
        if (depth != 0.0f) {
            f32 s = t * 0.5f + 0.5f;
            lct->m_Scale->set(math::Vec3(s, s, s));
        }
        pos.set_z(t * 149.9f + 0.1f);
        if (i < wp->stoneCount) {
            f32 p = wp->stonePhase + s_Offsets[i];
            if (p > 1.0f) {
                p -= 1.0f;
            }
            f32 bob = math::bezier::CurveLoop(p, 1.0f,
                                              math::bezier::EasingParam(math::bezier::CurveType_Sine,
                                                                        math::bezier::EaseType_EaseInOut));
            pos.set_y(pos.get_y() + bob * 15.0f);
            f32 scaleT = wp->stoneScales[i] + pouch::g_PouchData->fieldTimeStep * 0.004f;
            if (scaleT > 1.0f) {
                scaleT = 1.0f;
            }
            wp->stoneScales[i] = scaleT;
            f32 s2 = math::bezier::Evaluate<f32>(scaleT, 1.0f,
                                                 math::bezier::EasingParam(math::bezier::CurveType_Quadratic,
                                                                           math::bezier::EaseType_EaseOut));
            stone.m_Model->m_Rotate = float32x4_t{0.0f, maxScale * s2, 0.0f, 0.0f};
        }
        if (wp->stoneVoices[i].isValid()) {
            snd::se::SetPan(wp->stoneVoices[i], pos.get_x() / 960.0f, 0.0f);
        }
        lct->m_Translate->set(pos);
    }
}

/** Prints message `msgLabel` on node `node` ("part/node") of `layer`. */
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (layer->m_Model == nullptr || layer->m_Root == nullptr) {
            return;
        }
        ui = layer->findUI(layer->m_Model, node.c_str());
        // FAKE: an empty asm keeps the ends of the two branches from being merged.
        FAKE_BARRIER();
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        ui = layer->findUI(part.c_str(), name.c_str());
    }
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->StartPrint();
    writer->SetCursor(writer->m_OriginX, writer->m_OriginY);
    msg::PrintLabel(writer, msgLabel.c_str());
    writer->EndPrint();
}

/** Prints message `msgLabel` with the number `value` on node `node` ("part/node") of `layer`. */
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel, s32 value) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (layer->m_Model == nullptr || layer->m_Root == nullptr) {
            return;
        }
        ui = layer->findUI(layer->m_Model, node.c_str());
        // FAKE: an empty asm keeps the ends of the two branches from being merged.
        FAKE_BARRIER();
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        ui = layer->findUI(part.c_str(), name.c_str());
    }
    if (ui == nullptr) {
        return;
    }
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->StartPrint();
    writer->SetCursor(writer->m_OriginX, writer->m_OriginY);
    msg::pm2::InsertValues values;
    values.values[0] = value;
    char16_t buf[0x100];
    size_t length = msg::pm2::ExpandText(values, buf, sizeof(buf), msgLabel.c_str());
    writer->Print(msg::AsU16(buf), static_cast<s32>(length));
    writer->EndPrint();
}

/** Shows the picture of enemy `enemy` beside the tattle log's list, or the unknown one for -1. */
void winLogEnemyThumbSet(WinWork* wp, s32 enemy) {
    (void)wp;
    Layer& list = g_WinModel.m_LogListEnemy;
    const char* anim = "List_Enemy_Thumb_Unknown";
    if (enemy >= 0) {
        g_Manager->bindTexture(list.getPartModel("Lct_Thumb")->m_Obj->getG3dModel(), "Cmn_Dummy_AM",
                               std::to_string(enemy).c_str(),
                               nn::gfx::ResTextureFile::ResCast(g_Manager->m_Files[1]->getData()));
        anim = "List_Enemy_Thumb_Open";
    }
    list.playPartAnim("Lct_Thumb", anim, 0, false, false, false);
}

namespace {
inline const wld::fld::item::ItemData* WinItemData(s32 id);
inline void SetItemIcon(BindModel* model, const char* itemId);
inline bool IsItemCollected(const wld::fld::item::ItemData* item);
inline bool IsItemCollected(const as::string& id);
}  // namespace

/**
 * Opens the preview of the badge (`list` 0) or recipe (1) log list's row `row`: its icon, background, numbers
 * and window sound.
 */
void winLogListPreviewSet(WinWork* wp, s32 list, s32 row) {
    (void)wp;
    winLogPagesHide(wp);
    Layer& listLayer = g_WinModel.m_LogList;
    if (listLayer.m_Parts.empty()) {
        return;
    }
    g_WinModel.m_LogWindow.playAnim("Wdw_Common_L_In", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Menu_Record_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
    listLayer.show();
    listLayer.playPartAnim("Lct_Scroll", "Scroll_L_Type_Log", 0, false, false, false);
    std::string unit = "Unit_List_Frame_";
    s32 count;
    const s16* ids;
    switch (list) {
    case 0:
        listLayer.playAnim("MainMenu_Log_List_Preview_Background_Badge", 0, false, false, false);
        unit += "Badge";
        count = g_WinWork.logBadgeCount;
        ids = g_WinWork.logBadgeIds;
        break;
    case 1:
        listLayer.playAnim("MainMenu_Log_List_Preview_Background_Cook", 0, false, false, false);
        unit += "Cook";
        count = g_WinWork.logFoodCount;
        ids = g_WinWork.logFoodIds;
        break;
    default:
        count = 0;
        ids = nullptr;
        break;
    }
    if (listLayer.m_Model != nullptr) {
        listLayer.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 121.0f, 0.0f};
    }
    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        Layer& layer = g_WinModel.m_LogListUnits[i];
        if (layer.m_Parts.empty()) {
            continue;
        }
        s32 index = i - row;
        if (index < 0) {
            layer.hideOutOfLine();
            continue;
        }
        layer.show();
        std::string anim = (i & 1) == 0 ? unit + "1" : unit + "2";
        layer.playAnim(anim.c_str(), 0, false, false, false);
        const wld::fld::item::ItemData* item = WinItemData(ids[index]);
        // The frame for an unknown item is chosen before the flag is read.
        const char* unknown = list == 0 ? "Unit_List_Icon_Unkown_Badge" : "Unit_List_Icon_Unkown";
        bool collected = IsItemCollected(as::string(item->id));
        if (collected) {
            layer.playAnim("Unit_List_Icon_Open", 1, false, false, false);
            // The icon is set here, not by SetItemIcon: g_Manager is read before the unit's model.
            Manager* manager = g_Manager;
            void* g3dModel = layer.m_Model->m_Obj->getG3dModel();
            const char* texture = nullptr;
            Manager* icons = g_Manager;
            const wld::fld::item::ItemData* data = wld::fld::item::GetData(item->id);
            if (data != nullptr && data->icon != nullptr) {
                const char* icon = std::strcmp(data->icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0
                                       ? "ICON_ID_EVENT_ENGAEDGE_RING"
                                       : data->icon;
                s32 index = IconGetIndex(icon, false);
                texture = nn::gfx::ResTextureFile::ResCast(icons->m_Files[0]->getData())->GetTextureName(index);
            }
            manager->setIconTexture(g3dModel, "Cmn_Dummy_AM", texture);
        }
        if (!collected) {
            layer.playAnim(unknown, 1, false, false, false);
        }
        layer.playAnim("Unit_List_Icon_Default", 2, false, false, false);
    }
    s32 collected = 0;
    for (s32 i = 0; i < count; i++) {
        const wld::fld::item::ItemData* item = WinItemData(ids[i]);
        // FAKE: the id is destroyed in each branch, so that its destructor runs before the count goes up.
        alignas(as::string) u8 idStorage[sizeof(as::string)];
        as::string* id = new (idStorage) as::string(item->id);
        if (IsItemCollected(*id)) {
            id->~string();
            collected++;
        } else {
            id->~string();
        }
    }
    setLayerText(&listLayer, "Txt_Num1", "MainMenuLog_List03", collected);
    setLayerText(&listLayer, "Txt_Num1_Sdw", "MainMenuLog_List03", collected);
    setLayerText(&listLayer, "Txt_Num2", "MainMenuLog_List04", count);
    setLayerText(&listLayer, "Txt_Num2_Sdw", "MainMenuLog_List04", count);
}

/**
 * Scrolls the badge or recipe log list `list` towards row `row` as winMailListScroll does the mail, placing
 * the units on Lct_Unit_List1-3 and selecting `cursor`. `rows` is the scroll bar's page size (the callers
 * give 3).
 */
void winLogListScroll(WinWork* wp, s32 list, f32* scroll, s32* top, s32 row, s32 cursor, s32 count,
                      s32 visible, s32 rows) {
    WinModel& model = g_WinModel;
    Layer& layer = model.m_LogList;
    f32 y1 = LocatorY(layer, "Lct_Unit_List1");
    LocatorY(layer, "Lct_Unit_List2");
    f32 y3 = LocatorY(layer, "Lct_Unit_List3");
    f32 stepY = std::round(y3 - y1);
    if (std::fabs(stepY) < 1.0f) {
        return;
    }
    f32 target = stepY * static_cast<f32>(row);
    f32 prev = *scroll;
    f32 delta = (target - prev) * 0.25f;
    *scroll = std::fabs(delta) > 1.0f ? prev + delta : target;
    f32 now = *scroll;
    f32 size = std::fabs(stepY);
    f32 rest = std::fabs(now);
    while (rest > size) {
        rest -= size;
    }
    f32 offset = now < 0.0f ? -rest : rest;
    f32 margin = stepY * 0.5f + 10.0f;
    f32 base = LocatorY(layer, "Lct_Unit_List1") - stepY;
    f32 limit = base - margin;
    f32 y = base - offset;
    f32 back = stepY > 0.0f ? -stepY : stepY;
    while (y >= limit) {
        y += back;
    }
    s32 prevTop = static_cast<s32>((stepY + (prev - margin)) / stepY);
    s32 newTop = static_cast<s32>((stepY + (*scroll - margin)) / stepY);
    if (prevTop != newTop) {
        winLogListUnitsUpdate(wp, list, newTop, visible);
        s32 pages = (count - 1) / visible + 1;
        winScrollBar(layer.findPartModel("Lct_Scroll"), row, pages, rows, "Scroll_L");
        s32 distance = newTop - row;
        // FAKE: branch weights: they put the code in the original's order.
        bool near = (distance < 0 ? 0u - static_cast<u32>(distance) : static_cast<u32>(distance)) <= 1;
        if (__builtin_expect_with_probability(near, 1, 0.75) &&
            __builtin_expect_with_probability(
                static_cast<u32>(g_WinWork.logState) - WIN_LOG_STATE_LIST_SORT >= 2, 1, 0.667)) {
            winLogListCursorAnim(wp, list, cursor + visible - newTop * visible);
        }
    }
    *top = newTop;
    gfx::lct::Locator* lct1 = layer.findLocator("Lct_Unit_List1");
    f32 x1 = (lct1 == nullptr ? nn::util::Vector3f::ConstantZero : lct1->m_WorldPos).GetX();
    gfx::lct::Locator* lct2 = layer.findLocator("Lct_Unit_List2");
    f32 x2 = (lct2 == nullptr ? nn::util::Vector3f::ConstantZero : lct2->m_WorldPos).GetX();
    layer.findLocator("Lct_Unit_List3");
    f32 stepX = std::round(x2 - x1);
    f32 firstY = y - base - stepY;
    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        Layer& unit = model.m_LogListUnits[i];
        if (!unit.m_Parts.empty()) {
            s32 r = i / visible;
            s32 c = i % visible;
            layer.attach("Lct_Unit_List1", &unit,
                         math::Vec3(stepX * static_cast<f32>(c), firstY + stepY * static_cast<f32>(r), 0.0f));
        }
    }
}

// ---- The log's lists and memo, the badge and item units, the mail list and the open letter.

/**
 * The index of the icon called `name` in the HUD's icon archive, of its 3D set with `is3d` (src/ui/hud/status_bar.cpp).
 */
s32 IconGetIndex(const char* name, bool is3d);

namespace {

/** The item data of item `id` (an index into the item table), or null when the table is missing. */
inline const wld::fld::item::ItemData* WinItemData(s32 id) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return data != nullptr ? &data[id] : nullptr;
}

}  // namespace

/** The data of the letter called `name`, or null. */
// FAKE: `weak`, so that the compiler inlines it late: its callers then build their strings in the original's order.
__attribute__((weak)) const wld::fld::data::UIMailData* WinFindMailData(const std::string& text) {
    const char* name = text.c_str();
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

namespace {

/** Shows the icon of item `itemId` on the material "Cmn_Dummy_AM" of `model`. */
inline void SetItemIcon(BindModel* model, const char* itemId) {
    Manager* manager = g_Manager;
    void* g3dModel = model->m_Obj->getG3dModel();
    const char* texture = nullptr;
    const wld::fld::item::ItemData* item = wld::fld::item::GetData(itemId);
    if (item != nullptr && item->icon != nullptr) {
        // The engagement ring's small icon is shown as the big one.
        const char* icon =
            std::strcmp(item->icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0 ? "ICON_ID_EVENT_ENGAEDGE_RING" : item->icon;
        s32 index = IconGetIndex(icon, false);
        texture = nn::gfx::ResTextureFile::ResCast(g_Manager->m_Files[0]->getData())->GetTextureName(index);
    }
    manager->setIconTexture(g3dModel, "Cmn_Dummy_AM", texture);
}

/** Shows the icon of the item `entry` on the material "Cmn_Dummy_AM" of `layer`'s model. */
// g_Manager is read a second time for the icon archive, before the item is looked up.
inline void SetItemIcon(Layer& layer, const wld::fld::item::ItemData* entry) {
    Manager* manager = g_Manager;
    void* g3dModel = layer.m_Model->m_Obj->getG3dModel();
    const char* texture = nullptr;
    Manager* icons = g_Manager;
    const wld::fld::item::ItemData* item = wld::fld::item::GetData(entry->id);
    if (item != nullptr && item->icon != nullptr) {
        const char* icon =
            std::strcmp(item->icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0 ? "ICON_ID_EVENT_ENGAEDGE_RING" : item->icon;
        s32 index = IconGetIndex(icon, false);
        texture = nn::gfx::ResTextureFile::ResCast(icons->m_Files[0]->getData())->GetTextureName(index);
    }
    manager->setIconTexture(g3dModel, "Cmn_Dummy_AM", texture);
}

/** Whether the item called `id` was ever collected. */
inline bool IsItemCollected(const as::string& id) {
    const std::string& flag = wld::fld::item::GetCollectedFlag(id);
    return pouch::g_Switch->getGswf(flag.c_str());
}

/** Whether item `item` was ever collected (its "SysItem_<id>_Collected" save flag). */
inline bool IsItemCollected(const wld::fld::item::ItemData* item) {
    return pouch::g_Switch->getGswf(wld::fld::item::GetCollectedFlag(as::string(item->id)).c_str());
}

/** Whether the global save flag `name` is set (the switch is read before the name's text). */
inline bool SwitchGswf(const std::string& name) {
    return pouch::g_Switch->getGswf(name.c_str());
}

/** The text writer of the text locator `node` of `layer`'s own model, or null. */
inline msg::TextWriter* FindWriter(Layer& layer, const char* node) {
    if (layer.m_Model == nullptr || layer.m_Root == nullptr) {
        return nullptr;
    }
    UI* ui = layer.findUI(layer.m_Model, node);
    return ui != nullptr ? ui->m_TextPane.get()->m_Writer.get() : nullptr;
}

/** The text writer of node `node` of `layer`: "part/node", or a node of the layer's own model. Null for none. */
inline msg::TextWriter* FindWriter(Layer& layer, const std::string& node) {
    UI* ui;
    if (node.find("/") == std::string::npos) {
        if (layer.m_Model == nullptr || layer.m_Root == nullptr) {
            return nullptr;
        }
        ui = layer.findUI(layer.m_Model, node.c_str());
    } else {
        size_t slash = node.find("/");
        std::string part = node.substr(0, slash);
        std::string name = node.substr(slash + 1);
        ui = layer.findUI(part.c_str(), name.c_str());
    }
    return ui != nullptr ? ui->m_TextPane.get()->m_Writer.get() : nullptr;
}

/** Fills `rect` with the rectangle that the text with this label takes when `writer` prints it. */
inline void LabelRect(nn::font::Rectangle* rect, msg::TextWriter* writer, const char* label) {
    *rect = {0.0f, 0.0f, 0.0f, 0.0f};
    const u16* text = msg::g_Manager->getText(label);
    writer->CalcStringRect(rect, text, msg::g_Manager->getTextSize(label) / 2);
}

/** Sets the writer's base scale and its scale from the font size. */
inline void SetBaseScale(msg::TextWriter* writer, f32 x, f32 y) {
    writer->m_BaseScaleX = x;
    writer->m_BaseScaleY = y;
    writer->SetScale(writer->GetFontSize() * (x * writer->m_WidthRatio), writer->GetFontSize() * y);
}

/** Prints `length` units of `text` with `writer` from its origin, in `color`. */
inline void PrintExpanded(msg::TextWriter* writer, const char16_t* text, s32 length, const nn::util::Color4u8& color) {
    writer->StartPrint();
    writer->resetCursor();
    writer->SetTextColor(color);
    // The copy is destroyed before EndPrint.
    {
        nn::font::TextWriterBase<u16> printer(*writer);
        printer.PrintImpl(msg::AsU16(text), length, 0, nullptr, nullptr);
        writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    }
    writer->EndPrint();
}

/** Stops the animation on channel 0 of the model on locator `part` of `layer`. */
inline void StopPartAnim(Layer& layer, const char* part) {
    for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = layer.m_PartModels.begin();
         it != layer.m_PartModels.end(); ++it) {
        if (std::strcmp(part, it->first->m_Name) == 0) {
            if (it->second != nullptr) {
                if (gfx::ModelAnim* anim = it->second->m_Obj->m_AnimSet->m_Anims[0].get()) {
                    anim->m_Speed = 0.0f;
                }
            }
            break;
        }
    }
}

}  // namespace

/**
 * Shows the units of the badge (`list` 0) or recipe (1) log list from row `top` on, with `columns` in a row.
 */
void winLogListUnitsUpdate(WinWork* wp, s32 list, s32 top, s32 columns) {
    std::string unit = "Unit_List_Frame_";
    s32 count;
    const s16* ids;
    if (list == 0) {
        unit += "Badge";
        count = g_WinWork.logBadgeCount;
        ids = g_WinWork.logBadgeIds;
    } else if (list == 1) {
        unit += "Cook";
        count = g_WinWork.logFoodCount;
        ids = g_WinWork.logFoodIds;
    } else {
        ids = nullptr;
        count = 0;
    }
    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        Layer& layer = g_WinModel.m_LogListUnits[i];
        if (layer.m_Parts.empty()) {
            continue;
        }
        s32 row = columns * top - columns + i;
        if (row < 0 || row >= count) {
            layer.hide();
            continue;
        }
        layer.show();
        // The frames of the units alternate by row.
        std::string anim = (i & 1) == top % 2 ? unit + "1" : unit + "2";
        layer.playAnim(anim.c_str(), 0, false, false, false);
        const wld::fld::item::ItemData* item = WinItemData(ids[row]);
        // The frame for an unknown item is chosen before the flag is read.
        const char* unknown = list != 0 ? "Unit_List_Icon_Unkown" : "Unit_List_Icon_Unkown_Badge";
        bool collected = IsItemCollected(as::string(item->id));
        if (collected) {
            layer.playAnim("Unit_List_Icon_Open", 1, false, false, false);
            // The icon is set here, not by SetItemIcon: g_Manager is read before the unit's model.
            Manager* manager = g_Manager;
            void* g3dModel = layer.m_Model->m_Obj->getG3dModel();
            const char* texture = nullptr;
            Manager* icons = g_Manager;
            const wld::fld::item::ItemData* data = wld::fld::item::GetData(item->id);
            if (data != nullptr && data->icon != nullptr) {
                const char* icon = std::strcmp(data->icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0
                                       ? "ICON_ID_EVENT_ENGAEDGE_RING"
                                       : data->icon;
                s32 index = IconGetIndex(icon, false);
                texture = nn::gfx::ResTextureFile::ResCast(icons->m_Files[0]->getData())->GetTextureName(index);
            }
            manager->setIconTexture(g3dModel, "Cmn_Dummy_AM", texture);
        }
        if (!collected) {
            layer.playAnim(unknown, 1, false, false, false);
        }
    }
}

/** Shows the item with index `id` large beside the badge or recipe list, or as unknown when never collected. */
void winLogListPreviewShow(WinWork* wp, s32 id) {
    Layer& list = g_WinModel.m_LogList;
    if (list.m_Parts.empty()) {
        return;
    }
    const wld::fld::item::ItemData* table = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    if (table == nullptr) {
        return;
    }
    const wld::fld::item::ItemData* item = &table[id];
    bool collected = SwitchGswf(wld::fld::item::GetCollectedFlag(as::string(item->id)));
    s32 needBp = winLogBadgeIsListed(item) ? item->needBp : -1;
    if (!collected) {
        list.playAnim("MainMenu_Log_List_Preview_Icon_Unkown", 1, false, false, false);
        winExplainSet(&g_WinWork, -2, "msg_menu_none_explain", "", "", -1);
        setLayerText(&list, "Txt_Name", "MainMenuLog_List05", "MainMenuLog_List06");
        return;
    }
    list.playAnim("MainMenu_Log_List_Preview_Icon_Open", 1, false, false, false);
    winExplainSet(&g_WinWork, -2, item->monosiriLabel, item->labelName, "", needBp);
    setLayerText(&list, "Txt_Name", "MainMenuLog_List05", item->labelName);
    SetItemIcon(list, item);
}

namespace {

/** `v` with a z of 0. */
inline math::Vec3 Vec2ToVec3(const math::Vec2& v) {
    return math::Vec3(v.x, v.y, 0.0f);
}

}  // namespace

/** Opens the log's memo page with the first titles of its star piece and shine sprite lists. */
void winLogMemoOpen(WinWork* wp) {
    WinModel& model = g_WinModel;
    winLogPagesHide(wp);
    if (model.m_LogMemo.m_Parts.empty() || model.m_LogWindow.m_Parts.empty()) {
        return;
    }
    model.m_LogWindow.playAnim("Wdw_Common_L_In", 0, false, false, false);
    snd::se::Play("", "SE_SYS_Menu_Record_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
    model.m_LogMemo.show();
    if (model.m_LogMemo.m_Model != nullptr) {
        model.m_LogMemo.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 129.0f, 0.0f};
    }
    model.m_MemoStarPieceButtons[0].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
    for (u32 i = 0; i < WIN_MEMO_BUTTON_COUNT - 1; i++) {
        Layer& button = model.m_MemoStarPieceButtons[i + 1];
        button.playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        if (i < g_WinWork.memoStarPieces.size()) {
            std::string number = g_WinWork.memoStarPieces[i];
            std::string msg = "un_starpiece_00" + number;
            button.setTextBox("Txt_", msg, Vec2ToVec3(math::Vec2Static::Zero()), 1, 1, "MainMenuLog_Memo_List_Title");
        }
    }
    model.m_MemoShineButtons[0].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
    for (u32 i = 0; i < WIN_MEMO_BUTTON_COUNT - 1; i++) {
        Layer& button = model.m_MemoShineButtons[i + 1];
        button.playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        if (i < g_WinWork.memoShines.size()) {
            std::string number = g_WinWork.memoShines[i];
            std::string msg = "un_supercoin_00" + number;
            button.setTextBox("Txt_", msg, math::Vec3::Zero(), 1, 1, "MainMenuLog_Memo_List_Title");
        }
    }
}

/**
 * Prints message `label` at `pos` on node `node` of the memo page; with `fit`, a text wider than the memo is
 * squeezed to it.
 */
void winMemoPrintText(WinWork* wp, const std::string& node, const std::string& label, math::Vec3 pos,
                      s32 width, s32 height, const char* label2, bool fit) {
    Layer& memo = g_WinModel.m_LogMemo;
    if (UI* ui = memo.findUI(node.c_str())) {
        SetBaseScale(ui->m_TextPane.get()->m_Writer.get(), 1.0f, -1.0f);
        msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
        if (fit) {
            {
                // Texts wider than the memo are squeezed to 780 pixels.
                nn::font::TextWriterBase<u16>& base = *writer;
                const u16* text = msg::g_Manager->getText(label.c_str());
                s32 length = msg::g_Manager->getTextSize(label.c_str()) >> 1;
                nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
                base.CalcStringRect(&rect, text, length);
                if (rect.right - rect.left > 780.0f) {
                    SetBaseScale(ui->m_TextPane.get()->m_Writer.get(), 780.0f / (rect.right - rect.left), -1.0f);
                }
            }
            ui->m_TextPane.get()->m_Writer->m_Pane->m_NarrowStyle = false;
        } else {
            gfx::shapes::TextPane** pane = &writer->m_Pane;
            // FAKE: an empty asm hides `pane` from the optimiser.
            FAKE_VALUE(pane);
            (*pane)->m_NarrowStyle = true;
        }
    }
    memo.printText(node, label, pos, width, height, label2);
}

/** Prints message `label` in the text box of node `node` of the memo page, in narrow letters. */
void winMemoTextBox(WinWork* wp, const std::string& node, const std::string& label, math::Vec3 origin,
                    s32 option0, s32 option1, const std::string& style) {
    Layer& memo = g_WinModel.m_LogMemo;
    if (UI* ui = memo.findUI(node.c_str())) {
        ui->m_TextPane.get()->m_Writer->m_Pane->m_NarrowStyle = true;
    }
    memo.setTextBox(node, label, origin, option0, option1, style);
}

/** The height of message `label` on node `node` of the memo page. */
f32 winMemoTextHeight(WinWork* wp, const std::string& node, const std::string& label) {
    Layer& memo = g_WinModel.m_LogMemo;
    if (UI* ui = memo.findUI(node.c_str())) {
        msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
        nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
        const char* name = label.c_str();
        const u16* text = msg::g_Manager->getText(name);
        writer->CalcStringRect(&rect, text, msg::g_Manager->getTextSize(name) / 2);
        return std::fabs(rect.bottom - rect.top);
    }
    return 0.0f;
}

/** Shows the buttons of the memo's star piece list for the rows from `top`. */
void winMemoStarPieceButtonsUpdate(WinWork* wp, s32 top) {
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_MemoStarPieceButtons[i];
        if (button.m_Parts.empty()) {
            continue;
        }
        auto begin = button.m_Parts.begin().base();
        auto end = button.m_Parts.end().base();
        // FAKE: an empty asm hides `begin`, so that hide's loop is not joined with the empty test above.
        FAKE_VALUE(begin);
        s32 row = i + top - 1;
        if (row < 0 || static_cast<u32>(row) >= g_WinWork.memoStarPieces.size()) {
            for (auto it = begin; it != end; ++it) {
                (*it)->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
            }
            if (button.m_ScissorTop != nullptr) {
                button.m_ScissorTop->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            if (button.m_ScissorBottom != nullptr) {
                button.m_ScissorBottom->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
            }
        } else {
            auto it = begin;
            do {
                (*it)->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
                ++it;
            } while (it != end);
            if (button.m_ScissorTop != nullptr) {
                button.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            if (button.m_ScissorBottom != nullptr) {
                button.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            std::string msg = "un_starpiece_00" + g_WinWork.memoStarPieces.at(static_cast<u32>(row));
            button.setTextBox("Txt_", msg, Vec2ToVec3(math::Vec2Static::Zero()), 1, 1,
                              "MainMenuLog_Memo_List_Title");
        }
    }
}

/** Shows the buttons of the memo's shine sprite list for the rows from `top`. */
void winMemoShineButtonsUpdate(WinWork* wp, s32 top) {
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_MemoShineButtons[i];
        if (button.m_Parts.empty()) {
            continue;
        }
        auto begin = button.m_Parts.begin().base();
        auto end = button.m_Parts.end().base();
        // FAKE: an empty asm hides `begin`, so that hide's loop is not joined with the empty test above.
        FAKE_VALUE(begin);
        s32 row = i + top - 1;
        if (row < 0 || static_cast<u32>(row) >= g_WinWork.memoShines.size()) {
            for (auto it = begin; it != end; ++it) {
                (*it)->m_Obj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
            }
            if (button.m_ScissorTop != nullptr) {
                button.m_ScissorTop->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            if (button.m_ScissorBottom != nullptr) {
                button.m_ScissorBottom->m_HideFlags |= gfx::RenderObj::HIDE_BY_SCRIPT;
            }
        } else {
            auto it = begin;
            do {
                (*it)->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
                ++it;
            } while (it != end);
            if (button.m_ScissorTop != nullptr) {
                button.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            if (button.m_ScissorBottom != nullptr) {
                button.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            std::string msg = "un_supercoin_00" + g_WinWork.memoShines.at(static_cast<u32>(row));
            button.setTextBox("Txt_", msg, math::Vec3::Zero(), 1, 1,
                              "MainMenuLog_Memo_List_Title");
        }
    }
}

namespace {

/** The height of locator `name` of the memo, 0 when there is none. */
inline f32 MemoLocatorY(const char* name) {
    gfx::lct::Locator* locator = g_WinModel.m_LogMemo.findLocator(name);
    const nn::util::Vector3f& pos =
        locator == nullptr ? nn::util::Vector3f::ConstantZero : locator->m_WorldPos;
    return pos.GetY();
}

}  // namespace

/** Scrolls the star piece list a quarter of the way towards `row`. */
void winMemoStarPieceListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor) {
    if (g_WinWork.memoStarPieces.empty()) {
        return;
    }
    f32 step = std::round(MemoLocatorY("Lct_Btn_Starpiece_2") - MemoLocatorY("Lct_Btn_Starpiece_1"));
    if (std::fabs(step) < 1.0f) {
        return;
    }
    f32 target = step * static_cast<f32>(row);
    f32 prev = *scroll;
    f32 delta = (target - prev) * 0.25f;
    *scroll = std::fabs(delta) > 1.0f ? prev + delta : target;
    f32 now = *scroll;
    f32 size = std::fabs(step);
    f32 rest = std::fabs(now);
    while (rest > size) {
        rest -= size;
    }
    f32 offset = now < 0.0f ? -rest : rest;
    f32 margin = step * 0.5f + 10.0f;
    f32 base = MemoLocatorY("Lct_Btn_Starpiece_1") - step;
    f32 limit = base - margin;
    f32 y = base - offset;
    f32 back = step > 0.0f ? -step : step;
    while (y >= limit) {
        y += back;
    }
    s32 prevTop = static_cast<s32>((step + (prev - margin)) / step);
    s32 newTop = static_cast<s32>((step + (*scroll - margin)) / step);
    if (prevTop != newTop) {
        winMemoStarPieceButtonsUpdate(wp, newTop);
        winMemoScrollBar(wp, "Lct_Scroll_Starpiece_Select", row, g_WinWork.memoStarPieces.size(), 8);
        s32 distance = newTop - row;
        if ((distance < 0 ? -distance : distance) <= 1 && wp->memoState == WIN_MEMO_STATE_LIST) {
            winMemoStarPieceSelect(wp, cursor - newTop + 1);
        }
    }
    *top = newTop;
    f32 first = y - base - step;
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_MemoStarPieceButtons[i];
        if (!button.m_Parts.empty()) {
            g_WinModel.m_LogMemo.attach("Lct_Btn_Starpiece_1", &button,
                                        math::Vec3(0.0f, step * static_cast<f32>(i) + first, 0.0f));
        }
    }
}

/** Scrolls the shine sprite list a quarter of the way towards `row`. */
void winMemoShineListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor) {
    if (g_WinWork.memoShines.empty()) {
        return;
    }
    f32 step = std::round(MemoLocatorY("Lct_Btn_Shine_2") - MemoLocatorY("Lct_Btn_Shine_1"));
    if (std::fabs(step) < 1.0f) {
        return;
    }
    f32 target = step * static_cast<f32>(row);
    f32 prev = *scroll;
    f32 delta = (target - prev) * 0.25f;
    *scroll = std::fabs(delta) > 1.0f ? prev + delta : target;
    f32 now = *scroll;
    f32 size = std::fabs(step);
    f32 rest = std::fabs(now);
    while (rest > size) {
        rest -= size;
    }
    f32 offset = now < 0.0f ? -rest : rest;
    f32 margin = step * 0.5f + 10.0f;
    f32 base = MemoLocatorY("Lct_Btn_Shine_1") - step;
    f32 limit = base - margin;
    f32 y = base - offset;
    f32 back = step > 0.0f ? -step : step;
    while (y >= limit) {
        y += back;
    }
    s32 prevTop = static_cast<s32>((step + (prev - margin)) / step);
    s32 newTop = static_cast<s32>((step + (*scroll - margin)) / step);
    if (prevTop != newTop) {
        winMemoShineButtonsUpdate(wp, newTop);
        winMemoScrollBar(wp, "Lct_Scroll_Shine_Select", row, g_WinWork.memoShines.size(), 8);
        s32 distance = newTop - row;
        if ((distance < 0 ? -distance : distance) <= 1 && g_WinWork.itemState != WIN_ITEM_STATE_SORT &&
            wp->memoState == WIN_MEMO_STATE_LIST) {
            winMemoShineSelect(wp, cursor - newTop + 1);
        }
    }
    *top = newTop;
    f32 first = y - base - step;
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_MemoShineButtons[i];
        if (!button.m_Parts.empty()) {
            g_WinModel.m_LogMemo.attach("Lct_Btn_Shine_1", &button,
                                        math::Vec3(0.0f, step * static_cast<f32>(i) + first, 0.0f));
        }
    }
}

/** Whether every star piece of chapter `chapter` is found, once the story is past the chapter. */
bool winMemoStarPieceChapterComplete(WinWork* wp, s32 chapter) {
    s32 current = winGetChapter();
    s32 gallery = winGetGalleryChapter();
    if (chapter + 1 >= gallery && current != 10) {
        return false;
    }
    if (chapter > 8) {
        return true;
    }
    return wld::fld::data::IsStarpieceAllGot(chapter);
}

/** Whether every shine sprite of chapter `chapter` is found, once the story is past the chapter. */
bool winMemoShineChapterComplete(WinWork* wp, s32 chapter) {
    s32 current = winGetChapter();
    s32 gallery = winGetGalleryChapter();
    if (chapter + 1 >= gallery && current != 10) {
        return false;
    }
    if (chapter > 8) {
        return true;
    }
    return wld::fld::data::IsShineAllGot(chapter);
}

/** Whether chapter `chapter` of the sound gallery has a tune not heard yet. */
bool winSoundGalleryHasNew(WinWork* wp, s32 chapter) {
    // The badge Nostalgic Tunes adds the GameCube game's tunes to the gallery.
    s32 musicBadges = 0;
    const std::string* badges = pouch::g_PouchData->equipBadges;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (badges[i] == "ITEM_BADGE_MUSIC_CHANGE") {
            musicBadges++;
        }
    }
    s32 count = wld::fld::data::GetGallerySoundCount(chapter, musicBadges > 0);
    if (count <= 0) {
        return false;
    }
    u64 countU = static_cast<u64>(static_cast<u32>(count));
    s64 off = static_cast<s64>(offsetof(pouch::PouchData, gallerySoundNostalgicOpen)) + chapter * 50;
    // FAKE: annotation: the flag is addressed by an offset of its own, which steps along with the index.
    for (u64 i = 0; i < countU; i++, off = __builtin_annotation(off + 1, "fake")) {
        const wld::fld::data::UIGallerySoundData* sound =
            wld::fld::data::GetGallerySound(chapter, musicBadges > 0, static_cast<s32>(i));
        if (sound == nullptr || (sound->flag != nullptr && !pouch::g_Switch->getGswf(sound->flag))) {
            continue;
        }
        const wld::fld::data::UIGallerySoundData* shown =
            wld::fld::data::GetGallerySound(g_WinWork.soundChapter, g_WinWork.soundNostalgic, static_cast<s32>(i));
        if (shown != nullptr && ((g_WinWork.soundNostalgic && shown->both) ||
                                 (shown->flag != nullptr && !pouch::g_Switch->getGswf(shown->flag)))) {
            continue;
        }
        const bool* p1 = reinterpret_cast<const bool*>(reinterpret_cast<const u8*>(pouch::g_PouchData) + off);
        // FAKE: an empty asm hides `p1` from the optimiser.
        FAKE_VALUE(p1);
        const bool* p2 = p1 - 500;
        FAKE_VALUE(p2);
        if (!*(musicBadges > 0 ? p1 : p2)) {
            return true;
        }
    }
    return false;
}

/** The badge menu's BP gauge, `on` BP worn of `off`. */
void winBadgeBpGauge(WinWork* wp, s32 on, s32 off) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_BADGE];
    for (s32 i = 0; i < 10; i++) {
        std::string part = std::string("Lct_BPOn0") + std::to_string(i);
        const char* name = part.c_str();
        menu.playPartAnim(name, "Badge_BP_On_Gain", 0, false, false, false);
        StopPartAnim(menu, name);
        menu.setPartAnimFrame(name, 0, static_cast<f32>(std::min(std::max(on, 0), 10)));
        on -= 10;
    }
    for (s32 i = 0; i < 10; i++) {
        std::string part = std::string("Lct_BPOff0") + std::to_string(i);
        const char* name = part.c_str();
        menu.playPartAnim(name, "Badge_BP_Off_Gain", 0, false, false, false);
        StopPartAnim(menu, name);
        menu.setPartAnimFrame(name, 0, static_cast<f32>(std::min(std::max(off, 0), 10)));
        off -= 10;
    }
}

/** Shows the icon of item number `id` on the material "Cmn_Dummy_AM" of `layer`'s model. */
// FAKE: not in the anonymous namespace: the compiler would then pass the model instead of the layer and read g_Manager
// later.
inline void SetItemIcon(Layer& layer, s32 id) {
    Manager* manager = g_Manager;
    void* g3dModel = layer.m_Model->m_Obj->getG3dModel();
    const char* texture = nullptr;
    Manager* icons = g_Manager;
    const wld::fld::item::ItemData* item = wld::fld::item::GetData(WinItemData(id)->id);
    if (item != nullptr && item->icon != nullptr) {
        const char* icon =
            std::strcmp(item->icon, "ICON_ID_EVENT_ENGAEDGE_RING_S") == 0 ? "ICON_ID_EVENT_ENGAEDGE_RING" : item->icon;
        s32 index = IconGetIndex(icon, false);
        texture = nn::gfx::ResTextureFile::ResCast(icons->m_Files[0]->getData())->GetTextureName(index);
    }
    manager->setIconTexture(g3dModel, "Cmn_Dummy_AM", texture);
}

/**
 * Shows item `id` on unit `unit` at `pos` with its name printed on `node` from `label`, grey when not
 * `enabled`.
 */
void winItemUnitSet(WinWork* wp, s32 index, math::Vec3 pos, s32 id, Layer* unit, const char* node,
                    const char* label, bool enabled) {
    if (id < 1) {
        unit->hide();
        return;
    }
    SetItemIcon(*unit, id);
    unit->show();
    // FAKE: the two null tests of m_Model read it as a number: otherwise the compiler concludes from the use of
    // the model further down that it is never null and drops them.
    if (*reinterpret_cast<const u64*>(&unit->m_Model) != 0) {
        reinterpret_cast<nn::util::Vector3f&>(unit->m_Model->m_Translate) = pos;
    }
    UI* ui = *reinterpret_cast<const u64*>(&unit->m_Model) != 0 && unit->m_Root != nullptr
                 ? unit->findUI(unit->m_Model, node)
                 : nullptr;
    if (ui != nullptr) {
        msg::pm2::InsertValues values;
        values.values[0] = msg::Message::Value(WinItemData(id)->labelName);
        char16_t text[0x100];
        s32 length = msg::pm2::ExpandText(values, text, 0x200, label);
        PrintExpanded(ui->m_TextPane.get()->m_Writer.get(), text, length,
                      enabled ? nn::util::Color4u8::ConstantBlack : nn::util::Color4u8::ConstantGray);
    }
    // The icon of an item that cannot be used is grey.
    if (gfx::UiGrayScaleComponent* gray = gfx::FindComponent<gfx::UiGrayScaleComponent>(unit->m_Model->m_Obj)) {
        gray->setMaterialRate("Mt_Icon", enabled ? 0.0f : 1.0f);
    }
}

/** The name of the pouch's item in slot `slot`, for the item menu. */
const std::string& winHaveItemName(s32 slot) {
    return pouch::g_PouchData->haveItems[slot];
}

/** Shows item `id` on unit `index` of the item menu's list `list`. */
void winItemListUnitSet(WinWork* wp, s32 list, s32 index, const math::Vec3& pos, s32 id) {
    winItemUnitSet(wp, list, pos, id, &g_WinModel.m_ItemUnits[list != WIN_ITEM_LIST_ITEM][index], "Txt_",
                   "MainMenuItem_Name", true);
}

/** Shows or hides the badge units of the badge menu and the badge window. */
void winBadgeUnitsShow(WinWork* wp, bool show) {
    WinModel& model = g_WinModel;
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT; i++) {
        if (show) {
            model.m_BadgeUnits[i].show();
            model.m_BadgeWindowUnits[i].show();
        } else {
            model.m_BadgeUnits[i].hide();
            model.m_BadgeWindowUnits[i].hide();
        }
    }
}

/** Prints `length` units of `text` with `writer` from its origin, in grey if `gray`, else in black. */
inline void PrintExpanded(msg::TextWriter* writer, const char16_t* text, s32 length, bool gray) {
    PrintExpanded(writer, text, length, gray ? nn::util::Color4u8::ConstantGray : nn::util::Color4u8::ConstantBlack);
}

/**
 * Shows badge `id` on badge unit `index` of the menu, or of the list of badges worn with `window`: its name, its
 * `bp` cost and whether it is worn, too costly (`disabled`), under the cursor or new.
 */
void winBadgeUnitSet(WinWork* wp, s32 index, math::Vec3 pos, s32 id, bool window, s32 bp, bool equipped,
                     bool disabled, bool selected, bool isNew) {
    Layer& unit = window ? g_WinModel.m_BadgeWindowUnits[index % WIN_BADGE_UNIT_COUNT]
                         : g_WinModel.m_BadgeUnits[index % WIN_BADGE_UNIT_COUNT];
    winItemUnitSet(wp, index, pos, id, &unit, "Txt_Name", "MainMenuBadge_Name", !disabled);
    unit.playPartAnim("Lct_New", isNew ? "Info_New_On" : "Info_New_Off", 0, false, false, false);
    unit.playPartAnim("Lct_BP_On", "Badge_BP_On_Gain", 0, false, false, false);
    unit.setPartAnimFrame("Lct_BP_On", 0, equipped ? static_cast<f32>(bp) : 0.0f);
    StopPartAnim(unit, "Lct_BP_On");
    unit.playPartAnim("Lct_BP_Off", "Badge_BP_Off_Gain", 0, false, false, false);
    unit.setPartAnimFrame("Lct_BP_Off", 0, static_cast<f32>(bp));
    StopPartAnim(unit, "Lct_BP_Off");

    if (!selected) {
        if (equipped) {
            unit.playAnim("Btn_Select_Badge_Equip", 0, false, false, false);
        } else {
            unit.playAnim(disabled ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default", 0, false, false, false);
        }
    } else {
        if (equipped) {
            unit.playAnim("Btn_Select_Badge_EquipSelect", 0, false, false, false);
        } else {
            unit.playAnim(disabled ? "Btn_Select_Badge_DisableSelect" : "Btn_Select_Badge_Select", 0, false, false,
                          false);
        }
    }
    if (!unit.m_Parts.empty()) {
        gfx::ModelAnim* push = unit.m_Model->m_Obj->m_AnimSet->m_Anims[1].get();
        if (push != nullptr && push->isEnd()) {
            unit.removeAnime(1);
        }
    }

    // The BP the badge needs, and the same on the node its animation moves.
    UI* bpUI = unit.m_Model != nullptr && unit.m_Root != nullptr ? unit.findUI(unit.m_Model, "Txt_BP") : nullptr;
    if (bpUI == nullptr) {
        return;
    }
    UI* animUI = unit.m_Model != nullptr && unit.m_Root != nullptr ? unit.findUI(unit.m_Model, "Txt_BP_Anm") : nullptr;
    if (bp < 0) {
        msg::TextWriter* bpWriter = bpUI->m_TextPane.get()->m_Writer.get();
        bpWriter->StartPrint();
        bpWriter->resetCursor();
        bpWriter->EndPrint();
        if (animUI != nullptr) {
            msg::TextWriter* animWriter = animUI->m_TextPane.get()->m_Writer.get();
            animWriter->StartPrint();
            animWriter->resetCursor();
            animWriter->EndPrint();
        }
        return;
    }
    msg::pm2::InsertValues values;
    values.values[0] = msg::Value(bp);
    char16_t text[0x100];
    s32 length = msg::pm2::ExpandText(values, text, 0x200, "MainMenuBadge_00");
    PrintExpanded(bpUI->m_TextPane.get()->m_Writer.get(), text, length, disabled);
    if (animUI != nullptr) {
        PrintExpanded(animUI->m_TextPane.get()->m_Writer.get(), text, length, disabled);
    }
}

namespace {

/**
 * Shows letter `index` of the mail list on mail unit `unit`: its number, title and sender, the letter's kind
 * and its completion icon.
 */
// FAKE: always_inline, so that it is inlined at every use, as in the original.
inline __attribute__((always_inline)) void SetMailUnit(Layer& unit, s32 index) {
    std::string name = g_WinWork.mails[index].name;
    const wld::fld::data::UIMailData* data = WinFindMailData(name);
    setLayerText(&unit, "Txt_Num", "MainMenuItem_Mail_01", g_WinWork.mails[index].order);
    setLayerText(&unit, "Txt_", data->subject);
    if (!(data->flags & wld::fld::data::UI_MAIL_PEACH)) {
        unit.playAnim("Btn_Select_Mail_IconSender_Off", 1, false, false, false);
        if (data->title == nullptr) {
            unit.playAnim("Btn_Select_Mail_Type_Ad", 3, false, false, false);
        } else {
            unit.playAnim("Btn_Select_Mail_Type_Letter", 3, false, false, false);
            if (data->flags & wld::fld::data::UI_MAIL_NAZO) {
                setLayerText(&unit, "Txt_Sender_1", "msg_mail_nazo_stg3_name_00_from");
            } else {
                setLayerText(&unit, "Txt_Sender_1", data->title);
            }
        }
    } else {
        unit.playAnim("Btn_Select_Mail_IconSender_On", 1, false, false, false);
        unit.playAnim("Btn_Select_Mail_Type_Letter", 3, false, false, false);
        setLayerText(&unit, "Txt_Sender_2", "msg_mail_peach_stg1_name_00_from");
    }
    // A completion letter shows its prize's icon until the prize is taken.
    const char* icon;
    if (data->flags & wld::fld::data::UI_MAIL_COMP_ALL) {
        icon = "Btn_Select_Mail_Icon_Comp_All";
    } else if ((data->flags & wld::fld::data::UI_MAIL_COMP_BADGE) &&
               pouch::g_PouchData->checkItem("ITEM_KEY_COMPLETE_BADGE") == 0) {
        icon = "Btn_Select_Mail_Icon_Comp_Badge";
    } else if ((data->flags & wld::fld::data::UI_MAIL_COMP_COOK) &&
               pouch::g_PouchData->checkItem("ITEM_KEY_COMPLETE_COOK") == 0) {
        icon = "Btn_Select_Mail_Icon_Comp_Cook";
    } else if ((data->flags & wld::fld::data::UI_MAIL_COMP_ENEMY) &&
               pouch::g_PouchData->checkItem("ITEM_KEY_COMPLETE_ENEMY") == 0) {
        icon = "Btn_Select_Mail_Icon_Comp_Enemy";
    } else {
        icon = "Btn_Select_Mail_Icon_Nomal";
    }
    unit.playAnim(icon, 2, false, false, false);
}

}  // namespace

/** Sets up the units of the mail list from the first letter on, none of them selected. */
void winMailUnitsSet(WinWork* wp) {
    WinModel& model = g_WinModel;
    if (model.m_Menus[WIN_MENU_ITEM].m_Parts.empty()) {
        return;
    }
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        Layer& unit = model.m_MailUnits[i];
        unit.playAnim("Btn_Select_Mail_Default", 4, false, false, false);
        if (i != 0 && i <= g_WinWork.mailCount) {
            SetMailUnit(unit, i - 1);
        }
    }
    winMailStatesUpdate(wp, 0);
    winMailUnreadUpdate();
}

/** Shows on each unit of the mail list whether its letter is opened and looked at, from letter `top` on. */
void winMailStatesUpdate(WinWork* wp, s32 top) {
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++, top++) {
        if (top <= 0 || top > g_WinWork.mailCount) {
            continue;
        }
        std::string name = g_WinWork.mails[top - 1].name;
        if (pouch::g_PouchData->getMailState(name) == pouch::MAIL_RECEIVED) {
            g_WinModel.m_MailUnits[i].playAnim("Btn_Select_Mail_Unopen", 0, false, false, false);
        } else if (pouch::g_PouchData->getMailState(name) == pouch::MAIL_OPENED) {
            g_WinModel.m_MailUnits[i].playAnim("Btn_Select_Mail_Opened", 0, false, false, false);
        }
        const char* newAnim = pouch::g_PouchData->isMailLook(name) ? "Info_New_Off" : "Info_New_On";
        g_WinModel.m_MailUnits[i].playPartAnim("Lct_New", newAnim, 0, false, false, false);
    }
}

/** Shows the count of unread letters on the item menu's mail tab. */
void winMailUnreadUpdate() {
    s32 unread = 0;
    for (s32 i = 0; i < g_WinWork.mailCount; i++) {
        std::string name = g_WinWork.mails[i].name;
        if (pouch::g_PouchData->getMailState(name) == pouch::MAIL_RECEIVED) {
            unread++;
        }
    }
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_ITEM];
    if (unread == 0) {
        menu.playPartAnim("Lct_Btn_Mail", "Btn_Item_Unread_Off", 1, false, false, false);
        return;
    }
    menu.playPartAnim("Lct_Btn_Mail", "Btn_Item_Unread_On", 1, false, false, false);
    if (menu.m_Parts.empty()) {
        return;
    }
    UI* ui = menu.findUI("Lct_Btn_Mail", "Txt_Unread_Num");
    if (ui == nullptr) {
        return;
    }
    msg::pm2::InsertValues values;
    values.values[0] = msg::Value(unread);
    char16_t text[0x80];
    s32 length = msg::pm2::ExpandText(values, text, 0x100, "MainMenuItem_Btn03_Unread");
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
    writer->StartPrint();
    writer->resetCursor();
    PrintMenuText(writer, text, length);
    writer->EndPrint();
}

/** Shows the mail list's units from letter `cursor` on. */
void winMailListUpdate(WinWork* wp, s32 cursor) {
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        // BUG: tests the unit of the log's list, not the mail's.
        if (g_WinModel.m_LogListUnits[i].m_Parts.empty()) {
            continue;
        }
        s32 row = i + cursor;
        s32 index = row - 1;
        if (index < 0 || row > g_WinWork.mailCount) {
            g_WinModel.m_MailUnits[i].hide();
            continue;
        }
        Layer& unit = g_WinModel.m_MailUnits[i];
        unit.show();
        SetMailUnit(unit, index);
    }
    winMailStatesUpdate(wp, cursor);
}

namespace {

/** The height of the open letter's text: its body and second part, plus the margin. */
inline f32 MailBodyHeight(const wld::fld::data::UIMailData* mail, msg::TextWriter* writer) {
    nn::font::Rectangle rect;
    LabelRect(&rect, writer, mail->body);
    f32 height = rect.GetHeight();
    if (mail->body2 != nullptr) {
        LabelRect(&rect, writer, mail->body2);
        height += rect.GetHeight();
    }
    return std::fabs(height) + 70.0f;
}

}  // namespace

/** The text locator of the open letter's body, or null while the layer is not built. */
// FAKE: an empty asm between the two tests keeps them two branches.
inline UI* FindMailBody(Layer& layer) {
    BindModel* model = layer.m_Model;
    if (model == nullptr) {
        return nullptr;
    }
    FAKE_BARRIER_VOLATILE();
    if (layer.m_Root == nullptr) {
        return nullptr;
    }
    return layer.findUI(model, "Txt_MailBody");
}

/** The UI of the node path `node` of `layer` ("part/node", or a node of the layer's own model). */
// FAKE: two empty asms: one keeps the tests of the model and the root apart, as in FindMailBody, the other the
// ends of the two branches.
inline UI* FindNodeUI(Layer& layer, const std::string& node) {
    if (node.find("/") == std::string::npos) {
        // Read before the barrier, so it is the pointer find already used.
        const char* name = node.c_str();
        BindModel* model = layer.m_Model;
        if (model == nullptr) {
            return nullptr;
        }
        // FAKE: an empty asm keeps the ends of the two branches from being merged.
        FAKE_BARRIER_VOLATILE();
        if (layer.m_Root == nullptr) {
            return nullptr;
        }
        UI* ui = layer.findUI(model, name);
        FAKE_BARRIER();
        return ui;
    }
    size_t slash = node.find("/");
    std::string part = node.substr(0, slash);
    std::string name = node.substr(slash + 1);
    return layer.findUI(part.c_str(), name.c_str());
}

/**
 * Opens the window with letter `mail`: its title, sender, text and picture. A completion letter gives its prize.
 * `top`, `row` and `cursor` say which unit of the mail list is pushed.
 */
void winMailOpen(WinWork* wp, const wld::fld::data::UIMailData* mail, s32 top, s32 row, s32 cursor) {
    if (mail == nullptr) {
        return;
    }
    WinModel& model = g_WinModel;
    static const nn::util::Vector3f s_Zero = nn::util::Vector3f::ConstantZero;
    const nn::util::Vector3f zero = s_Zero;
    model.m_MailOpenWindow.hide();
    model.m_LugBook.hide();
    if (Layer* badgeWindow = g_Manager->findBind("Wdw_Badge")) {
        badgeWindow->hide();
    }
    model.m_ItemWindow.playAnim("Wdw_Common_In", 0, false, false, false);
    if (model.m_ItemWindow.m_Model != nullptr) {
        model.m_ItemWindow.m_Model->m_Translate = zero._v;
    }
    winMailStatesUpdate(wp, top);
    winMailUnreadUpdate();
    Layer& window = model.m_MailOpenWindow;
    if (window.m_Parts.empty()) {
        return;
    }
    if (!model.m_Fade.m_Parts.empty()) {
        auto begin = model.m_Fade.m_Parts.begin().base();
        auto end = model.m_Fade.m_Parts.end().base();
        // FAKE: an empty asm hides `begin`, so that show's loop is not joined with the empty test above.
        FAKE_VALUE_VOLATILE(begin);
        if (!model.m_Fade.isShown()) {
            while (begin != end) {
                (*begin)->m_Obj->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_LAYER;
                ++begin;
            }
            if (model.m_Fade.m_ScissorTop != nullptr) {
                model.m_Fade.m_ScissorTop->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
            if (model.m_Fade.m_ScissorBottom != nullptr) {
                model.m_Fade.m_ScissorBottom->m_HideFlags &= ~gfx::RenderObj::HIDE_BY_SCRIPT;
            }
        }
        if (model.m_Fade.m_Model != nullptr) {
            model.m_Fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 140.0f, 0.0f};
        }
        model.m_Fade.playAnim("Fade_Thin_Black_In", 0, false, false, false);
    }
    // The pushed mail unit, when the cursor's row is shown.
    s32 distance = g_WinWork.mailCursor - g_WinWork.mailTop;
    if ((distance < 0 ? -distance : distance) < 2) {
        Layer& unit = model.m_MailUnits[cursor - (distance + row) + 1];
        if (!unit.m_Parts.empty()) {
            if (unit.m_Model->m_SoundSignal.GetPtr() != nullptr) {
                snd::SoundSignal::StartAnime(unit.m_Model->m_SoundSignal.Get<snd::SoundSignal>(),
                                             unit.m_Model->m_SignalTarget, "Btn_Select_Mail_Push", 4);
            }
            unit.m_Model->m_Obj->m_AnimSet->play("Btn_Select_Mail_Push", 4, 0);
        }
    }
    window.show();
    if (window.m_Model != nullptr) {
        window.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, 141.0f, 0.0f};
    }
    setLayerText(&window, "Txt_Title", mail->subject);
    if (!(mail->flags & wld::fld::data::UI_MAIL_PEACH)) {
        window.playAnim("MainMenu_Mail_OpenWdw_IconSender_Off", 0, false, false, false);
        if (mail->title == nullptr) {
            window.playAnim("MainMenu_Mail_OpenWdw_Sender_Off", 5, false, false, false);
        } else {
            window.playAnim("MainMenu_Mail_OpenWdw_Sender_On", 5, false, false, false);
            if ((mail->flags & wld::fld::data::UI_MAIL_NAZO)) {
                setLayerText(&window, "Txt_Sender", "msg_mail_nazo_stg3_name_00_from");
            } else {
                setLayerText(&window, "Txt_Sender", mail->title);
            }
        }
    } else {
        window.playAnim("MainMenu_Mail_OpenWdw_IconSender_On", 0, false, false, false);
        window.playAnim("MainMenu_Mail_OpenWdw_Sender_On", 5, false, false, false);
        setLayerText(&window, "Txt_Sender", "msg_mail_peach_stg1_name_00_from");
    }
    // A completion letter hands over its prize the first time it is opened.
    if (mail->flags & wld::fld::data::UI_MAIL_COMP_ALL) {
        window.playAnim("MainMenu_Mail_OpenWdw_IconMail_Comp_All", 1, false, false, false);
    } else {
        const char* prize = nullptr;
        if ((mail->flags & wld::fld::data::UI_MAIL_COMP_BADGE) &&
            pouch::g_PouchData->checkItem("ITEM_KEY_COMPLETE_BADGE") == 0) {
            prize = "ITEM_KEY_COMPLETE_BADGE";
        } else if ((mail->flags & wld::fld::data::UI_MAIL_COMP_COOK) &&
                   pouch::g_PouchData->checkItem("ITEM_KEY_COMPLETE_COOK") == 0) {
            prize = "ITEM_KEY_COMPLETE_COOK";
        } else if ((mail->flags & wld::fld::data::UI_MAIL_COMP_ENEMY) &&
                   pouch::g_PouchData->checkItem("ITEM_KEY_COMPLETE_ENEMY") == 0) {
            prize = "ITEM_KEY_COMPLETE_ENEMY";
        }
        if (prize != nullptr) {
            pouch::g_PouchData->getItem(prize);
            winItemListRefresh(&g_WinWork);
        }
        window.playAnim("MainMenu_Mail_OpenWdw_IconMail_Nomal", 1, false, false, false);
    }
    // The letter's lines are spaced by the font's height (70 pixels between them).
    {
        std::string bodyNode = "Txt_MailBody";
        if (UI* ui = FindNodeUI(window, bodyNode)) {
            msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer.get();
            f32 fontHeight = writer->GetFont() != nullptr ? static_cast<f32>(writer->GetFont()->GetLineFeed()) : 0.0f;
            writer->SetLineSpace(-70.0f - fontHeight * writer->GetScaleY());
        }
    }
    window.setText("Txt_MailBody", mail->body, mail->body2, -435.0f, 0.0f);
    f32 height = 0.0f;
    if (mail->image < 0) {
        window.playAnim("MainMenu_Mail_OpenWdw_Image_Off", 3, false, false, false);
    } else {
        window.playAnim("MainMenu_Mail_OpenWdw_Image_On", 3, false, false, false);
        window.playAnim("MainMenu_Mail_OpenWdw_Image", 2, false, false, false);
        if (!window.m_Parts.empty()) {
            if (gfx::ModelAnim* image = window.m_Model->m_Obj->m_AnimSet->m_Anims[2].get()) {
                image->m_Speed = 0.0f;
            }
        }
        window.setAnimFrame(2, static_cast<f32>(mail->image));
        if (UI* ui = FindMailBody(window)) {
            height = MailBodyHeight(mail, ui->m_TextPane.get()->m_Writer.get());
        }
        if (gfx::lct::Locator* image = window.findLocator("Temp_Image")) {
            image->m_Translate->setY(-height);
        }
    }
}

/** Closes the letter's window. */
void winMailClose(WinWork* wp) {
    g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
    wp->itemWindowOpen = true;
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
}

/** Moves the open letter's text to `scroll`, with its scroll bar. */
void winMailScroll(WinWork* wp, const wld::fld::data::UIMailData* mail, f32 scroll) {
    Layer& window = g_WinModel.m_MailOpenWindow;
    if (window.m_Parts.empty()) {
        return;
    }
    // The letter's text moves up by the scroll.
    if (gfx::lct::Locator* body = window.m_Model->m_Obj->m_Locators->findLocator("Txt_MailBody")) {
        nn::util::Vector3fType translate;
        translate._v = nn::util::neon::VectorSet(0.0f, scroll - 70.0f, 0.0f);
        body->m_Translate->set(translate);
        body->m_IsEnabled = true;
    }
    f32 height = 0.0f;
    if (mail != nullptr) {
        if (UI* ui = FindMailBody(window)) {
            height = MailBodyHeight(mail, ui->m_TextPane.get()->m_Writer.get());
        }
    }
    if (gfx::lct::Locator* image = window.findLocator("Temp_Image")) {
        image->m_Translate->setY(scroll - height);
    }
    window.playAnim("MainMenu_Mail_OpenWdw_Scroll", 4, false, false, false);
    window.setAnimFrame(4, static_cast<f32>(static_cast<s32>(-scroll) % 70));
    if (!window.m_Parts.empty()) {
        if (gfx::ModelAnim* anim = window.m_Model->m_Obj->m_AnimSet->m_Anims[4].get()) {
            anim->m_Speed = 0.0f;
        }
    }
    // The scroll bar shows while the letter is taller than its window (580 pixels).
    f32 length = -70.0f;
    f32 image = 0.0f;
    if (mail != nullptr) {
        if (UI* ui = FindMailBody(window)) {
            length = MailBodyHeight(mail, ui->m_TextPane.get()->m_Writer.get()) - 70.0f;
        }
        if (mail->image >= 0) {
            image = static_cast<f32>(mail->imageHeight);
        }
    }
    if (length + image >= 580.0f) {
        window.showLocator("Lct_Scroll");
    } else {
        window.hideLocator("Lct_Scroll");
    }
    winScrollBar(window.findPartModel("Lct_Scroll"), static_cast<s32>(scroll), static_cast<s32>(length + image), 580,
                 "Scroll_LL");
}

/** How far the letter `mail` can scroll. */
f32 winMailScrollMax(WinWork* wp, const wld::fld::data::UIMailData* mail) {
    if (mail == nullptr) {
        return 0.0f;
    }
    f32 height = -650.0f;
    Layer& layer = g_WinModel.m_MailOpenWindow;
    if (BindModel* model = layer.m_Model) {
        // FAKE: an empty asm keeps the tests of m_Model and m_Root two branches.
        FAKE_BARRIER_VOLATILE();
        if (layer.m_Root != nullptr) {
            UI* ui = layer.findUI(model, "Txt_MailBody");
            if (ui != nullptr) {
                height = MailBodyHeight(mail, ui->m_TextPane.get()->m_Writer.get()) - 650.0f;
            }
        }
    }
    height = std::fmaxf(height, 0.0f);
    f32 image = mail->image >= 0 ? static_cast<f32>(mail->imageHeight) : 0.0f;
    return height + image;
}

}  // namespace hud
}  // namespace ui
