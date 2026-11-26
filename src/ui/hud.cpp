// The pause menu ("win" after the GameCube release's win_main): its layouts and the callbacks that
// set each one up once it has loaded. The rest of the unit is not decompiled yet.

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
#include "ui/hud/hud.h"
#include "ui/hud/hud_3.h"
#include "ui/hud/win_model.h"
#include "eft/emitter.h"
#include "eft/manager.h"
#include "pouch/gsw_event.h"
#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "sys/proc/proc.h"
#include "ui/hud/items.h"
#include "ui/manager.h"
#include "wld/chr/pera_calculator.h"
#include "wld/fld/player/manager.h"
#include "wld/res/res.h"

namespace ui {
namespace hud {

// 0x710255ad60 and 0x710255c5a0, in the order the unit's initialiser constructs them.
WinWork g_WinWork;
WinModel g_WinModel;

// The HUD's 2D scene and the node the menu's layouts hang under. winModelInit and winOpen both
// look them up; the lambda of each is its own ($_0, $_32), so the code is not a shared function.
#define WIN_FIND_SCENE(scene, root)                                                               \
    std::vector<gfx::Renderer::Entry>& scenes_ = gfx::g_Manager->m_Renderer->m_Entries;           \
    const char* sceneName_ = "fldScene2d";                                                        \
    std::vector<gfx::Renderer::Entry>::iterator it_ = std::find_if(                               \
        scenes_.begin(), scenes_.end(),                                                           \
        [sceneName_](const gfx::Renderer::Entry& s) { return strcmp(s.m_Name, sceneName_) == 0; }); \
    gfx::SceneObj* scene = nullptr;                                                              \
    if (it_ != scenes_.end() && it_->m_Obj != nullptr) {                                         \
        scene = dynamic_cast<gfx::SceneObj*>(it_->m_Obj.get());                                  \
    }                                                                                            \
    SceneNode* root = g_SceneNodes->m_First;                                                     \
    while (root != nullptr && strcmp(root->m_Name, "root") != 0) {                               \
        root = root->m_Next;                                                                     \
    }

namespace {

// Sets an animation of the model to `frame`.
inline void SetAnimFrame(gfx::ModelAnim* anim, f32 frame) {
    gfx::AnimFrameCtrl* ctrl = anim->m_FrameCtrl;
    ctrl->m_Frame = ctrl->m_PlayPolicy(frame, ctrl->m_StartFrame, ctrl->m_EndFrame, ctrl->m_UserData);
    anim->m_IsEnded = false;
    anim->m_IsLooped = false;
}

// Sets the speed of the layout's animation on channel `channel`.
inline void SetAnimSpeed(Layer& layer, s32 channel, f32 speed) {
    if (!layer.m_Parts.empty()) {
        if (gfx::ModelAnim* anim = layer.m_Model->m_Obj->m_AnimSet->m_Anims[channel]) {
            anim->m_Speed = speed;
        }
    }
}

// Plays the window's closing animation and puts it at its last frame, so that it starts closed.
inline void CloseWindow(Layer& window) {
    window.playAnim("Wdw_Common_Out", 0, false, false, false);
    if (!window.m_Parts.empty()) {
        gfx::ModelAnim* anim = window.m_Model->m_Obj->m_AnimSet->m_Anims[0];
        if (anim != nullptr && anim->m_FrameCtrl != nullptr) {
            SetAnimFrame(anim, anim->m_FrameCtrl->m_EndFrame);
        }
    }
}

}  // namespace

void winModelInit() {
    WIN_FIND_SCENE(scene, root);
    WinModel& model = g_WinModel;

    model.m_Common.setup("MainMenu_Common", root, scene);

    static const char* const s_MenuNames[WIN_MENU_COUNT] = {
        "MainMenu_Mario", "MainMenu_Party", "MainMenu_Item",
        "MainMenu_Badge", "MainMenu_Log",   "MainMenu_Setting",
    };
    for (s32 i = 0; i < WIN_MENU_COUNT; i++) {
        model.m_Menus[i].setup(s_MenuNames[i], root, scene);
        model.m_Menus[i].setOnLoaded([i] {
            Layer& menu = g_WinModel.m_Menus[i];
            if (menu.m_Model != nullptr) {
                menu.m_Model->m_Translate = vdupq_n_f32(0.0f);
            }
            if (i == WIN_MENU_MARIO) {
                for (s32 n = 1; n < 9; n++) {
                    std::string part = "Lct_Sp_Skill" + std::to_string(n);
                    g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Default", 0, false, false, false);
                    g_WinModel.m_Menus[WIN_MENU_MARIO].playPartAnim(part.c_str(), "Btn_Select_Skill_Type_MAR", 1, false, false, false);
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
            menu.refresh();
        });
    }

    model.m_CursorFinger.setup("Cursor_Finger", root, scene);
    model.m_CursorFinger.setOnLoaded([] {
        Layer& cursor = g_WinModel.m_CursorFinger;
        cursor.playAnim("Cursor_Finger1_Loop", 0, false, false, false);
        cursor.refresh();
    });

    for (s32 list = 0; list < 2; list++) {
        Layer* units = model.m_ItemUnits[list];
        for (s32 i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
            Layer& unit = units[i];
            unit.setup("MainMenu_Item_Unit", root, scene);
            unit.setOnLoaded([&unit] {
                unit.playAnim("Btn_Select_Item_Default", 0, false, false, false);
                unit.refresh();
            });
            model.m_Menus[WIN_MENU_ITEM].attach(list == 0 ? "Lct_Item00" : "Lct_KeyItem00", &unit);
        }
    }

    model.m_ItemWindow.setup("Wdw_Common", root, scene);
    model.m_ItemWindow.setOnLoaded([] { CloseWindow(g_WinModel.m_ItemWindow); });

    model.m_LugBook.setup("Wdw_LUGbook", root, scene);
    model.m_LugBook.setOnLoaded([] { g_WinModel.m_LugBook.refresh(); });
    model.m_ItemWindow.attach("Lct_IO", &model.m_LugBook);

    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        Layer& unit = model.m_MailUnits[i];
        unit.setup("Unit_Mail", root, scene);
        unit.setOnLoaded([&unit] { unit.refresh(); });
        model.m_Menus[WIN_MENU_ITEM].attach("Lct_Mail00", &unit);
    }

    model.m_MailOpenWindow.setup("MainMenu_Mail_OpenWdw", root, scene);
    model.m_MailOpenWindow.setOnLoaded([] {
        Layer& window = g_WinModel.m_MailOpenWindow;
        window.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        window.refresh();
        window.findLocator("Temp_Image")->m_IsEnabled = true;
    });
    model.m_ItemWindow.attach("Lct_IO", &model.m_MailOpenWindow);

    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT; i++) {
        Layer& unit = model.m_BadgeUnits[i];
        unit.setup("MainMenu_Badge_Unit", root, scene);
        unit.setOnLoaded([&unit] { unit.refresh(); });
        model.m_Menus[WIN_MENU_BADGE].attach("Lct_Badge00", &unit);
    }

    Layer* badgeWindow = g_Manager->addBind("Wdw_Badge");
    badgeWindow->setup("Wdw_Badge", root, scene);
    badgeWindow->setOnLoaded([badgeWindow] {
        badgeWindow->setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        badgeWindow->refresh();
    });
    model.m_ItemWindow.attach("Lct_IO", badgeWindow);

    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT; i++) {
        Layer& unit = model.m_BadgeWindowUnits[i];
        unit.setup("MainMenu_Badge_Unit", root, scene);
        badgeWindow->attach("Lct_Badge00", &unit);
        unit.setOnLoaded([&unit] { unit.refresh(); });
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
        case 0:
            locator = "Lct_Btn_Map";
            break;
        case 1:
            locator = "Lct_Btn_ListEnemy";
            break;
        case 2:
            locator = "Lct_Btn_StarStone";
            break;
        case 3:
            locator = "Lct_Btn_ListBadge";
            break;
        case 4:
            locator = "Lct_Btn_Memo";
            break;
        case 5:
            locator = "Lct_Btn_ListCook";
            break;
        case 6:
            locator = "Lct_Btn_ArtGallery";
            break;
        case 7:
            locator = "Lct_Btn_SoundGallery";
            break;
        }
        if (!locator.empty()) {
            model.m_Menus[WIN_MENU_LOG].attach(locator.c_str(), &button);
            button.setOnLoaded([&button] { button.refresh(); });
        }
    }

    model.m_LogMap.setup("MainMenu_Log_Map", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogMap);
    model.m_LogMap.setOnLoaded([] {
        Layer& map = g_WinModel.m_LogMap;
        map.refresh();
        map.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
    });

    model.m_LogMapWorld.setup("MainMenu_Log_Map_World", root, scene);
    model.m_LogMap.attach("Lct_Map", &model.m_LogMapWorld);
    model.m_LogMapWorld.setOnLoaded([] { g_WinModel.m_LogMapWorld.refresh(); });

    model.m_LogStarStone.setup("MainMenu_Log_StarStone", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogStarStone);
    model.m_LogStarStone.setOnLoaded([] { g_WinModel.m_LogStarStone.refresh(); });

    model.m_LogListEnemy.setup("MainMenu_Log_List_Enemy", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogListEnemy);
    model.m_LogListEnemy.setOnLoaded([] { g_WinModel.m_LogListEnemy.refresh(); });

    model.m_LogList.setup("MainMenu_Log_List", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogList);
    model.m_LogList.setOnLoaded([] {
        Layer& list = g_WinModel.m_LogList;
        list.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        list.refresh();
    });

    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        Layer& unit = model.m_LogListUnits[i];
        unit.setup("MainMenu_Log_List_Unit", root, scene);
        model.m_LogList.attach("Lct_Unit_List1", &unit);
        unit.setOnLoaded([&unit] { unit.refresh(); });
    }

    model.m_LogMemo.setup("MainMenu_Log_Memo", root, scene);
    logWindow->attach("Lct_IO", &model.m_LogMemo);
    model.m_LogMemo.setOnLoaded([] {
        Layer& memo = g_WinModel.m_LogMemo;
        memo.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        memo.refresh();
    });

    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = model.m_MemoStarPieceButtons[i];
        button.setup("MainMenu_Log_Memo_Btn", root, scene);
        model.m_LogMemo.attach("Lct_Btn_Starpiece_1", &button);
        button.setOnLoaded([&button] { button.refresh(); });
    }
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = model.m_MemoShineButtons[i];
        button.setup("MainMenu_Log_Memo_Btn", root, scene);
        model.m_LogMemo.attach("Lct_Btn_Shine_1", &button);
        button.setOnLoaded([&button] { button.refresh(); });
    }

    model.m_LogGallery.setup("MainMenu_Log_Gallery", root, scene);
    model.m_LogGallery.setOnLoaded([] {
        Layer& gallery = g_WinModel.m_LogGallery;
        gallery.setScissor("Lct_ScissorTop", "Lct_ScissorBottom");
        gallery.refresh();
    });
    logWindow->attach("Lct_IO", &model.m_LogGallery);

    for (s32 i = 0; i < WIN_GALLERY_BUTTON_COUNT; i++) {
        Layer& button = model.m_GalleryButtons[i];
        button.setup("Btn_Common_Gallery", root, scene);
        std::string locator = "Lct_Btn_0" + std::to_string(i);
        model.m_LogGallery.attach(locator.c_str(), &button);
        button.setOnLoaded([&button] { button.refresh(); });
    }

    for (s32 i = 0; i < WIN_ART_UNIT_COUNT; i++) {
        Layer& unit = model.m_ArtUnits[i];
        unit.setup("Unit_ArtGallery", root, scene);
        model.m_LogGallery.attach("Lct_ArtTmb_1", &unit);
        unit.setOnLoaded([&unit] { unit.refresh(); });
    }

    Layer* systemKey = &model.m_SystemKey;
    systemKey->setup("Info_System_Key", root, scene);
    systemKey->setOnLoaded([systemKey] { systemKey->refresh(); });

    for (s32 i = 0; i < WIN_SOUND_BUTTON_COUNT; i++) {
        Layer& button = model.m_SoundButtons[i];
        button.setup("Btn_Select_SoundGallery", root, scene);
        button.setOnLoaded([&button] { button.refresh(); });
    }

    model.m_SettingWindow.setup("Wdw_Common", root, scene);
    model.m_SettingWindow.setOnLoaded([] { CloseWindow(g_WinModel.m_SettingWindow); });

    model.m_SettingVibe.setup("Wdw_Setting_Vibe", root, scene);
    model.m_SettingVibe.setOnLoaded([] { g_WinModel.m_SettingVibe.refresh(); });
    model.m_SettingWindow.attach("Lct_IO", &model.m_SettingVibe);

    model.m_SettingBright.setup("Wdw_Setting_Bright", root, scene);
    model.m_SettingBright.setOnLoaded([] { g_WinModel.m_SettingBright.refresh(); });
    model.m_SettingWindow.attach("Lct_IO", &model.m_SettingBright);

    model.m_Fade.setup("Fade", root, scene);
    model.m_Fade.setOnLoaded([] { g_WinModel.m_Fade.refresh(); });

    model.m_FrontFade.setup("Fade", root, scene);
    model.m_FrontFade.setOnLoaded([] {
        Layer& fade = g_WinModel.m_FrontFade;
        if (fade.m_Model != nullptr) {
            fade.m_Model->m_Translate = float32x4_t{0.0f, 0.0f, -200.0f, 0.0f};
        }
        fade.refresh();
    });

    Layer* sortWindow = g_Manager->addBind("Wdw_Sort");
    sortWindow->setup("Wdw_Sort", root, scene);
}

void winModelHide() {
    WinModel& model = g_WinModel;
    model.m_Common.refresh();
    model.m_FrontFade.refresh();
    if (!model.m_Fade.m_Parts.empty()) {
        model.m_Fade.refresh();
    }
    for (s32 i = 0; i < WIN_MENU_COUNT; i++) {
        model.m_Menus[i].refresh();
    }
    for (s32 i = 0; i < WIN_ITEM_UNIT_COUNT; i++) {
        model.m_ItemUnits[0][i].refresh();
        model.m_ItemUnits[1][i].refresh();
    }
}

void winMailUnitsHide() {
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        Layer& unit = g_WinModel.m_MailUnits[i];
        if (unit.isShown()) {
            unit.hide();
        }
    }
}

void winLugBookOpen() {
    WinModel& model = g_WinModel;
    const math::Vec3& zero = math::Vec3Static::Zero();
    model.m_MailOpenWindow.refresh();
    model.m_LugBook.refresh();
    math::Vec3 pos = zero;
    if (Layer* badgeWindow = g_Manager->findBind("Wdw_Badge")) {
        badgeWindow->refresh();
    }
    model.m_ItemWindow.playAnim("Wdw_Common_In", 0, false, false, false);
    if (model.m_ItemWindow.m_Model != nullptr) {
        model.m_ItemWindow.m_Model->m_Translate = pos._v;
    }
    if (model.m_LugBook.m_Parts.empty()) {
        return;
    }
    if (!model.m_Fade.m_Parts.empty()) {
        if (!model.m_Fade.isShown()) {
            model.m_Fade.show();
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

// How many badges the pouch holds.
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
        model.m_Menus[wp->shownMenus[1]].refresh();
    }
    wp->shownMenus[0] = -1;
    wp->shownMenus[1] = -1;
    g_WinWork.flags |= WIN_CLOSING;
}

namespace {

}  // namespace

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
            model.m_Menus[WIN_MENU_MARIO].hide();
        }
        model.m_Common.playPartAnim("Lct_Tab_MAR", "Tab_Stt_Default", 3, false, false, false);
    }

    if (tab == WIN_MENU_PARTY) {
        model.m_Menus[WIN_MENU_PARTY].show();
        model.m_Common.playPartAnim("Lct_Tab_Party", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_PARTY) {
            model.m_Menus[WIN_MENU_PARTY].hide();
        }
        model.m_Common.playPartAnim("Lct_Tab_Party", pouch::g_PouchData->getPartyCount() > 0 ? "Tab_Stt_Default" : "Tab_Stt_Disable",
                                    3, false, false, false);
    }

    if (tab == WIN_MENU_ITEM) {
        model.m_Menus[WIN_MENU_ITEM].show();
        model.m_Common.playPartAnim("Lct_Tab_Item", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_ITEM) {
            model.m_Menus[WIN_MENU_ITEM].hide();
        }
        model.m_Common.playPartAnim("Lct_Tab_Item", "Tab_Stt_Default", 3, false, false, false);
    }

    if (tab == WIN_MENU_BADGE) {
        model.m_Menus[WIN_MENU_BADGE].show();
        model.m_Common.playPartAnim("Lct_Tab_Badge", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_BADGE) {
            model.m_Menus[WIN_MENU_BADGE].hide();
        }
        model.m_Common.playPartAnim("Lct_Tab_Badge", "Tab_Stt_Default", 3, false, false, false);
    }

    if (tab == WIN_MENU_LOG) {
        model.m_Menus[WIN_MENU_LOG].show();
        model.m_Common.playPartAnim("Lct_Tab_Log", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_LOG) {
            model.m_Menus[WIN_MENU_LOG].hide();
        }
        model.m_Common.playPartAnim("Lct_Tab_Log", "Tab_Stt_Default", 3, false, false, false);
    }

    if (tab == WIN_MENU_SETTING) {
        model.m_Menus[WIN_MENU_SETTING].show();
        model.m_Common.playPartAnim("Lct_Tab_Setting", "Tab_Stt_ToSelect", 3, false, false, false);
    } else {
        if (wp->shownMenus[1] != WIN_MENU_SETTING) {
            model.m_Menus[WIN_MENU_SETTING].hide();
        }
        model.m_Common.playPartAnim("Lct_Tab_Setting", "Tab_Stt_Default", 3, false, false, false);
    }
}

void winMarioSpAnim(WinWork* wp, s32 sp, s32 maxSp) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_MARIO];
    menu.playAnim("MainMenu_MAR_SpOpen", 0, false, false, false);
    SetAnimSpeed(menu, 0, 0.0f);
    menu.setAnimFrame(0, static_cast<f32>(maxSp) * 0.01f);
    menu.playAnim("MainMenu_MAR_SpUse", 1, false, false, false);
    SetAnimSpeed(menu, 1, 0.0f);
    menu.setAnimFrame(1, static_cast<f32>(8 - static_cast<s32>(static_cast<f32>(sp) * 0.01f)));
}

void winItemWindowOpen(WinWork* wp, const math::Vec3& pos) {
    WinModel& model = g_WinModel;
    model.m_MailOpenWindow.refresh();
    model.m_LugBook.refresh();
    if (Layer* badgeWindow = g_Manager->findBind("Wdw_Badge")) {
        badgeWindow->refresh();
    }
    model.m_ItemWindow.playAnim("Wdw_Common_In", 0, false, false, false);
    if (model.m_ItemWindow.m_Model != nullptr) {
        // FAKE: the translation is assigned as a Vector3f (a plain 16-byte copy, high half first)
        // rather than through its float32x4_t.
        reinterpret_cast<nn::util::Vector3f&>(model.m_ItemWindow.m_Model->m_Translate) = pos;
    }
}

void winItemWindowClose(WinWork* wp, bool now) {
    if (!wp->itemWindowOpen) {
        return;
    }
    WinModel& model = g_WinModel;
    if (!now && !model.m_ItemWindow.m_Parts.empty()) {
        gfx::ModelAnim* anim = model.m_ItemWindow.m_Model->m_Obj->m_AnimSet->m_Anims[0];
        if (anim != nullptr && !anim->isEnd()) {
            return;
        }
    }
    if (Layer* badgeWindow = g_Manager->findBind("Wdw_Badge")) {
        badgeWindow->refresh();
    }
    model.m_MailOpenWindow.refresh();
    model.m_LugBook.refresh();
    wp->itemWindowOpen = false;
}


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

void winLogWindowOut() {
    WinModel& model = g_WinModel;
    g_WinWork.logWindowOffset = 160.0f;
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

// The locators of the party menu the partners stand on, by party id. The party menu's code
// (0x710049c7b0) reads the table too.
const char* const g_WinPartyLocators[1 + WIN_PARTY_CHR_COUNT] = {
    "None", "Lct_Kuris", "Lct_Noko", "Lct_Burrel", "Lct_Yossi", "Lct_Clouda", "Lct_Vivi", "Lct_Chuchu",
};

namespace {

// The partners' models in the party menu, normal and in dot mode, by party slot; Yoshi's by colour.
const char* const s_PartyChrNames[WIN_PARTY_CHR_COUNT] = {
    "Menu_Chr_Party_Christine", "Menu_Chr_Party_Nokotaro", "Menu_Chr_Party_Barrel",
    "Menu_Chr_Party_Yoshi",     "Menu_Chr_Party_Cloud",    "Menu_Chr_Party_Vivian",
    "Menu_Chr_Party_Chuchulina",
};
// By party id.
const char* const s_PartyChrDotNames[1 + WIN_PARTY_CHR_COUNT] = {
    "None",
    "Menu_Chr_Party_Christine_Dot", "Menu_Chr_Party_Nokotaro_Dot", "Menu_Chr_Party_Barrel_Dot",
    "Menu_Chr_Party_Yoshi_Dot",     "Menu_Chr_Party_Cloud_Dot",    "Menu_Chr_Party_Vivian_Dot",
    "Menu_Chr_Party_Chuchulina_Dot",
};
const char* const s_YoshiChrDotNames[7] = {
    "Menu_Chr_Party_Yoshi_Dot",  "Menu_Chr_Party_YoshiR_Dot", "Menu_Chr_Party_YoshiB_Dot",
    "Menu_Chr_Party_YoshiO_Dot", "Menu_Chr_Party_YoshiP_Dot", "Menu_Chr_Party_YoshiBL_Dot",
    "Menu_Chr_Party_YoshiW_Dot",
};
const char* const s_YoshiChrNames[7] = {
    "Menu_Chr_Party_Yoshi",  "Menu_Chr_Party_YoshiR", "Menu_Chr_Party_YoshiB",
    "Menu_Chr_Party_YoshiO", "Menu_Chr_Party_YoshiP", "Menu_Chr_Party_YoshiBL",
    "Menu_Chr_Party_YoshiW",
};

// Yoshi's party id.
const s32 PARTY_YOSHI = 4;

inline bool IsMarioDot() {
    return wld::fld::player::GetMario()->m_Pera->m_Type == wld::chr::PERA_DOT;
}

}  // namespace

void winOpen() {
    WIN_FIND_SCENE(scene, root);
    WinModel& model = g_WinModel;

    model.m_MarioChr.setup(IsMarioDot() ? "Menu_Chr_Mario_Dot" : "Menu_Chr_Mario", root, scene);
    model.m_Menus[WIN_MENU_MARIO].attach("Lct_MAR", &model.m_MarioChr);
    model.m_MarioChr.setOnLoaded([] {
        Layer& chr = g_WinModel.m_MarioChr;
        chr.refresh();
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
        Layer& chr = model.m_PartyChrs[id];
        model.m_Menus[WIN_MENU_PARTY].attach(g_WinPartyLocators[id], &chr);
        chr.setOnLoaded([&chr] {
            chr.refresh();
            chr.m_Model->m_Obj->m_MenuDrawMode = gfx::models::DefaultObj::MENU_DRAW_MODE;
        });
    }

    model.m_LevelUpMarioChr.setup(IsMarioDot() ? "Menu_Chr_Mario_Dot" : "Menu_Chr_Mario", root, scene);
    Layer* levelUpChr = &model.m_LevelUpMarioChr;
    levelUpChr->setOnLoaded([levelUpChr] {
        levelUpChr->playAnim("N_WalkA1", 0, false, false, false);
        if (levelUpChr->m_Model != nullptr) {
            levelUpChr->m_Model->m_Scale = float32x4_t{20.0f, 20.0f, 20.0f, 0.0f};
        }
        levelUpChr->refresh();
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
            stone.refresh();
        });
    }
}

namespace {

// Lets go of what the emitters of the slot's effect follow, then kills the effect.
inline void KillSlot(WinSlot& slot) {
    if (slot.isValid()) {
        // FAKE: winEffectUnbind is defined in another file so that it is inlined at link time.
        winEffectUnbind(slot.ptr);
        if (slot.isValid()) {
            eft::g_Manager->killEffect(slot.ptr);
        }
        slot.ptr = nullptr;
    }
}

// Releases the process called `name`, if it runs.
inline void ReleaseProc(const char* name) {
    if (sys::proc::Proc* proc = sys::proc::g_Manager->find(name)) {
        sys::proc::g_Manager->release(proc);
    }
}

}  // namespace

void winOpenFinalize() {
    WinModel& model = g_WinModel;
    for (s32 id = 1; id <= WIN_PARTY_CHR_COUNT; id++) {
        model.m_PartyChrs[id].finalize();
    }
    model.m_MarioChr.finalize();
    model.m_LevelUpMarioChr.finalize();
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        model.m_Stones[i].finalize();
    }
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        KillSlot(model.m_Slots[i]);
    }
}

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

void winLogPagesHide() {
    WinModel& model = g_WinModel;
    model.m_LogMap.refresh();
    model.m_LogStarStone.refresh();
    for (s32 i = 0; i < WIN_STONE_COUNT; i++) {
        model.m_Stones[i].hide();
        KillSlot(model.m_Slots[i]);
    }
    model.m_LogList.refresh();
    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        if (!model.m_LogListUnits[i].m_Parts.empty()) {
            model.m_LogListUnits[i].refresh();
        }
    }
    model.m_LogListEnemy.refresh();
    model.m_LogMemo.refresh();
    for (Layer& button : model.m_MemoStarPieceButtons) {
        if (!button.m_Parts.empty()) {
            button.hide();
        }
    }
    for (Layer& button : model.m_MemoShineButtons) {
        if (!button.m_Parts.empty()) {
            button.hide();
        }
    }
    model.m_LogGallery.refresh();
    for (Layer& button : model.m_GalleryButtons) {
        if (!button.m_Parts.empty()) {
            button.hide();
        }
    }
    for (Layer& unit : model.m_ArtUnits) {
        if (!unit.m_Parts.empty()) {
            unit.hide();
        }
    }
    model.m_SystemKey.refresh();
    for (Layer& button : model.m_SoundButtons) {
        if (!button.m_Parts.empty()) {
            button.hide();
        }
    }
}

void winLogEnemyListOpen() {
    WinModel& model = g_WinModel;
    winLogPagesHide();
    if (!model.m_LogListEnemy.m_Parts.empty() && !model.m_LogWindow.m_Parts.empty()) {
        model.m_LogWindow.playAnim("Wdw_Common_L_In", 0, false, false, false);
        snd::se::Play("", "SE_SYS_Menu_Record_Window_In", snd::Fade(0.0f), 0.0f, 1.0f);
        model.m_LogListEnemy.show();
    }
}

namespace {

// The crystal stars' sparkles and their models' animations, in the order they are found.
const char* const s_StoneEffects[WIN_STONE_COUNT] = {
    "Eff_CMN_FLD_Starstone_Kirakira_01_2D", "Eff_CMN_FLD_Starstone_Kirakira_02_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_03_2D", "Eff_CMN_FLD_Starstone_Kirakira_04_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_05_2D", "Eff_CMN_FLD_Starstone_Kirakira_06_2D",
    "Eff_CMN_FLD_Starstone_Kirakira_07_2D",
};
const char* const s_StoneAnims[WIN_STONE_COUNT] = {
    "StarStone_Diamond", "StarStone_Emerald",  "StarStone_Gold",    "StarStone_Ruby",
    "StarStone_Sapphire", "StarStone_Garnet", "StarStone_Crystal",
};

}  // namespace

void winLogStarStoneOpen() {
    WinModel& model = g_WinModel;
    winLogPagesHide();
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
            eft::Handle handle = eft::g_Manager->entry(s_StoneEffects[i]);
            // The handle's first 0x14 bytes, as main copies them (16 then 4 bytes).
            std::memcpy(&slot, &handle, 0x14);
            gfx::Handle<gfx::models::DefaultObj> stoneModel(stone.m_Model->m_Obj);
            eft::Effect* effect = slot.ptr;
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
            stone.playAnim(s_StoneAnims[i], 0, false, false, false);
            stone.m_Model->m_Obj->setFakeHighlightAnisoSpin("Mt_StarStone", 1.0f);
        } else {
            stone.playAnim("StarStone_Gray", 0, false, false, false);
        }
    }
}

namespace {

// The sounds of the crystal stars turning, in the order they are found.
// FAKE: `used` keeps a table of absolute pointers, as main has.
__attribute__((used)) const char* const s_StoneVoices[WIN_STONE_COUNT] = {
    "SE_SYS_Menu_StarStone_Turn_DiamondStar",  "SE_SYS_Menu_StarStone_Turn_EmeraldStar",
    "SE_SYS_Menu_StarStone_Turn_GoldStar",     "SE_SYS_Menu_StarStone_Turn_RubyStar",
    "SE_SYS_Menu_StarStone_Turn_SapphireStar", "SE_SYS_Menu_StarStone_Turn_GarnetStar",
    "SE_SYS_Menu_StarStone_Turn_CrystalStar",
};

}  // namespace

void winLogStarStoneVoice(WinWork* wp, s32 stone) {
    wp->stoneVoices[stone] = snd::se::Play("", s_StoneVoices[stone], snd::Fade(0.0f), 0.0f, 1.0f);
    wp->stoneDecideVoice = snd::se::Play("", "SE_SYS_Menu_StarStone_Decide", snd::Fade(0.0f), 0.0f, 1.0f);
}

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

void winLogListCursorAnim(WinWork* wp, s32 list, s32 row) {
    s32 prev;
    if (list == 0) {
        prev = g_WinWork.logBadgeList.selected;
    } else if (list == 1) {
        prev = g_WinWork.logFoodList.selected;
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
    // FAKE: winLogListSelect is defined in another file so that it is inlined at link time.
    winLogListSelect(list, row);
}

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

void winLogStoneCenterSet(WinWork* wp, const nn::util::Vector3f& pos) {
    float32x4_t v = pos._v;
    f32 x = vgetq_lane_f32(v, 0);
    f32 y = vgetq_lane_f32(v, 1);
    if (wp->cursorX != x || wp->cursorY != y) {
        if (__builtin_isnan(x) || __builtin_isnan(y)) {
            return;
        }
        if (x > 3840.0f || x < -3840.0f || y > 2160.0f || y < -2160.0f) {
            x = std::fmax(std::min(x, 1920.0f), -1920.0f);
            y = std::fmax(std::min(x, 1080.0f), -1080.0f);
        }
        wp->cursorX = x;
        wp->cursorY = y;
    }
}

void winLogStarStoneCenterUpdate() {
    Layer& page = g_WinModel.m_LogStarStone;
    if (page.m_Parts.empty() || !page.isShown()) {
        return;
    }
    gfx::lct::Locator* locator = page.findLocator("Lct_C_");
    winLogStoneCenterSet(&g_WinWork, locator == nullptr ? nn::util::Vector3f::ConstantZero
                                                        : reinterpret_cast<const nn::util::Vector3f&>(locator->m_WorldPos));
}

void winMailUnitsUpdate(WinWork* wp, s32 top) {
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        Layer& unit = g_WinModel.m_MailUnits[i];
        s32 row = top + i - 1;
        bool hidden = row < 0 || row >= g_WinWork.mailCount;
        bool shown = unit.isShown();
        if (hidden) {
            if (shown) {
                unit.hide();
            }
        } else if (!shown) {
            unit.show();
        }
    }
}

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

void winLogListScrollBar(WinWork* wp, s32 top, s32 count, s32 visible) {
    winScrollBar(g_WinModel.m_LogList.findPartModel("Lct_Scroll"), top, count, visible, "Scroll_L");
}

void winMemoScrollBar(WinWork* wp, const std::string& part, s32 top, s32 count, s32 visible) {
    winScrollBar(g_WinModel.m_LogMemo.findPartModel(part.c_str()), top, count, visible, "Scroll_L");
}

namespace {

// The height of locator `name` of the layout, 0 when there is none.
inline f32 LocatorY(Layer& layer, const char* name) {
    gfx::lct::Locator* locator = layer.findLocator(name);
    const nn::util::Float3& pos = locator == nullptr
                                      ? reinterpret_cast<const nn::util::Float3&>(nn::util::Vector3f::ConstantZero)
                                      : locator->m_WorldPos;
    return pos.y;
}

}  // namespace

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
        // FAKE: winMailListUpdate never reads its WinWork and main passes none.
        WinWork* unset;
        winMailListUpdate(unset, newTop);
        s32 distance = newTop - row;
        if (static_cast<s32>(distance < 0 ? 0u - static_cast<u32>(distance) : static_cast<u32>(distance)) <= 1 && g_WinWork.itemState != WIN_ITEM_STATE_TABS &&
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

// Where the story stands against the event called `name` (pouch::GswEvent::CompareNo).
inline s32 CompareEvent(const char* name) {
    // FAKE: CompareNo works on the global pouch and never reads its object; main passes no
    // object at all (x0 is left as it is), which an object that is never set gives.
    const pouch::GswEvent* event;
    return event->CompareNo(as::string(name).c_str());
}

}  // namespace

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

}  // namespace hud
}  // namespace ui
