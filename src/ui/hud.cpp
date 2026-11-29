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
#include "gfx/model_obj.h"
#include "gfx/shapes/text_pane.h"
#include "gfx/ui_gray_scale_component.h"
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

// FAKE: msg/message.h (which the drafts here need) declares msg::Handle<Message> extern, so
// nothing would emit its deleting destructor; main has it among this unit's code (0x71004901d4).
template class msg::Handle<msg::Message>;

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

// 0x7100477ea0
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
        // 0x71004902c0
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

// 0x710048c090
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

// 0x710047b790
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

// 0x7100481258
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


// Clears the menu's work for a new map: the work's members and the lists it holds (the mail,
// the log's lists). Called on map setup and release.
// 0x710047751c
void winReInit(WinWork* wp) {
    wp->flags = 0;
    // TODO: 2.4 KB. Clears the rest of the work member by member, frees the strings and
    // vectors it holds and sets the statics guarded at 0x710251c960.
    wp->state = 0;
    wp->menuText.clear();
}

// Fades out the menu's thin black fade, if its layout is up.
// 0x7100477e60
void winFadeThinOut() {
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
}

// Runs the menu's layouts for a frame: builds the frame once it has loaded, and moves the
// open menu's sheet in or out.
// 0x710047bf70
void winModelUpdate() {
    WinModel& model = g_WinModel;
    if (model.m_Common.isLoaded() && model.m_Common.m_Parts.empty()) {
        model.m_Common.build();
        // TODO: sets the frame's scale and hides its parts (the HIDE flags at 0x68).
    }
    model.m_Common.update();
    const char* sheet = g_WinWork.flags != 0 ? "Lct_Sheet" : "Lct_Sheet_Out";
    (void)sheet;
    // TODO: 3.3 KB. Finds the sheet locator's bone in the frame's skeleton and moves it, then
    // updates every other layout of the menu (the same isLoaded/build/update for each).
}

// Whether the pause menu may open now: not while hidden, while Mario cannot act, while one of
// the two field managers is busy, or while the key 0x1000 is held.
// 0x710047eb60
bool winCanOpen() {
    if (g_WinWork.flags & WIN_HIDDEN) {
        return false;
    }
    wld::fld::player::Manager* players = wld::fld::g_Manager->m_PlayerManager;
    if (players != nullptr && players->find("mario") != nullptr) {
        wld::fld::player::Player* mario = players->find("mario");
        // TODO: the player's member at 0x1008 (busy when its 0x80 is set).
        if (!mario->canAct()) {
            return false;
        }
    }
    // TODO: the two objects at 0x7100f0c130 (slot 3 of each: whether it lets the menu open).
    return !(pouch::g_PouchData->buttonHold[0] & 0x1000);
}

// The menu's frame: opens the menu on its buttons, runs it and closes it (GameCube TTYD's
// winMain). Called every frame by the field manager.
// 0x710047ec50
void winMain() {
    WinWork* wp = &g_WinWork;
    (void)wp;
    // TODO: 1.7 KB. Reads the keys into the work (trigger, repeat), opens the menu on Start or
    // a shortcut (winOpen), runs the open menu, and starts the ghost diary (rsh::evt_diary)
    // and the party change (party::ui_party_change) scripts.
}

// Where locator `lct` of the part `part` of menu `menu`'s layout is ("part/lct" in `part`
// works too); zero while that layout is not built.
// 0x710047f2d0
nn::util::Vector3f winGetLocatorPos(WinWork* wp, s32 menu, const char* part, const char* lct) {
    (void)wp;
    Layer& layer = g_WinModel.m_Menus[menu];
    if (layer.m_Parts.empty()) {
        static const nn::util::Vector3f s_Zero = nn::util::Vector3f::Zero();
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

// The width that message `msgLabel` would print with `text` for its value on node `node` of
// `part` of `layer` (the node's style), 0 for no node.
// 0x7100480b18
s32 winCalcTextWidth(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                     const char* text) {
    (void)wp;
    UI* ui = layer->findUI(part, node);
    if (ui == nullptr) {
        return 0;
    }
    if (msgLabel == nullptr) {
        // TODO: the width of the node's text as it is.
        return 0;
    }
    msg::pm2::InsertValues values;
    values.values[0] = text;
    char16_t buf[0x100];
    size_t length = msg::pm2::ExpandText(values, buf, 0x100, msgLabel);
    msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer;
    msg::SetTextStyle(writer, msgLabel);
    writer->StartPrint();
    nn::font::TextWriterBase<u16> printer(*writer);
    f32 width = printer.PrintImpl(reinterpret_cast<const u16*>(buf), static_cast<s32>(length), 0, nullptr, nullptr);
    writer->EndPrint();
    return static_cast<s32>(width);
}

// The same with two values.
// 0x7100480db4
s32 winCalcTextWidth(WinWork* wp, Layer* layer, const char* part, const char* node, const char* msgLabel,
                     s32 value0, s32 value1) {
    (void)wp;
    UI* ui = layer->findUI(part, node);
    if (ui == nullptr || msgLabel == nullptr) {
        return 0;
    }
    msg::pm2::InsertValues values;
    values.values[0] = value0;
    values.values[1] = value1;
    char16_t buf[0x100];
    size_t length = msg::pm2::ExpandText(values, buf, 0x100, msgLabel);
    msg::TextWriter* writer = ui->m_TextPane.operator->()->m_Writer;
    msg::SetTextStyle(writer, msgLabel);
    writer->StartPrint();
    nn::font::TextWriterBase<u16> printer(*writer);
    f32 width = printer.PrintImpl(reinterpret_cast<const u16*>(buf), static_cast<s32>(length), 0, nullptr, nullptr);
    writer->EndPrint();
    return static_cast<s32>(width);
}

// Sets menu `menu`'s text `node` ("part/node" too) from message `msgLabel` with two values.
// 0x7100480ff0
// FAKE: noinline (docs/FAKES.md): main calls it out of line from the matched callers, which
// would inline this draft otherwise (smaller than the original, or another shape).
__attribute__((noinline)) void winMenuSetText(WinWork* wp, s32 menu, const char* node, const char* msgLabel, s32 value0, s32 value1) {
    (void)wp;
    // TODO: 616 bytes; splits "part/node" as winGetLocatorPos does and sets the part's text.
    g_WinModel.m_Menus[menu].setText(node, msgLabel, value0, value1, 0, 0, 0);
}

// The crystal star page's name of star `stone` ("Txt_StarStone_Name"), from the first or the
// second of its messages.
// 0x71004838b8
void winLogStarStoneNameSet(WinWork* wp, s32 stone, bool first) {
    (void)wp;
    std::string node = "Txt_StarStone_Name";
    std::string msgLabel = first ? "MainMenuLog_StarStone01" : "MainMenuLog_StarStone02";
    // TODO: the names table at 0x7100ecf9d0 (one per crystal star).
    std::string name = g_WinStoneNames[stone];
    setLayerText(&g_WinModel.m_LogStarStone, node, msgLabel, name);
}

// Prints message `msgLabel` with `text` for its value on node `node` ("part/node") of `layer`.
// 0x7100483aa0
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel, const std::string& text) {
    // TODO: 1.2 KB; as Layer::setText(node, msgLabel) (0x71002ef348) with the text as the
    // message's value.
    (void)layer;
    (void)node;
    (void)msgLabel;
    (void)text;
}

// Turns the seven crystal stars of the star page around the page's centre, `angle` degrees
// from the first, while the page is shown.
// 0x7100484038
void winLogStarStonePlace(f32 angle) {
    WinModel& model = g_WinModel;
    if (model.m_LogStarStone.m_Parts.empty()) {
        return;
    }
    (void)angle;
    // TODO: 1.7 KB. Moves the sparkle's phase on, then puts stone i's locator (i + 1 as its
    // name) on the ring at i * 360/7 - angle degrees (radius 500, tilted 15 degrees).
}

// Prints message `msgLabel` on node `node` ("part/node") of `layer`.
// 0x71004848c0
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel) {
    // TODO: 668 bytes; the same work as Layer::setText(node, msgLabel) (0x71002ef348).
    layer->setText(node, msgLabel);
}

// The same with one value.
// 0x7100484b60
void setLayerText(Layer* layer, const std::string& node, const std::string& msgLabel, s32 value) {
    // TODO: 1 KB; the same work as Layer::setText(node, msgLabel, value) (0x71002eff70).
    layer->setText(node, msgLabel, value);
}

// Shows enemy `enemy`'s picture in the tattle log's thumbnail, or the unknown one for -1.
// 0x7100484f50
void winLogEnemyThumbSet(WinWork* wp, s32 enemy) {
    (void)wp;
    Layer& list = g_WinModel.m_LogListEnemy;
    if (enemy < 0) {
        list.playPartAnim("Lct_Thumb", "List_Enemy_Thumb_Unknown", 0, false, false, false);
        return;
    }
    BindModel* thumb = list.getPartModel("Lct_Thumb");
    std::string name = std::to_string(enemy);
    // TODO: sets the thumbnail's texture "Cmn_Dummy_AM" to the enemy's picture `name`
    // (0x71006a2a88 on the HUD manager).
    (void)thumb;
    list.playPartAnim("Lct_Thumb", "List_Enemy_Thumb_Open", 0, false, false, false);
}

// Opens the preview of the badge (`list` 0) or recipe (1) log list's row `row`: its icon,
// background, numbers and window sound.
// 0x71004850f4
void winLogListPreviewSet(WinWork* wp, s32 list, s32 row) {
    (void)wp;
    (void)list;
    (void)row;
    // TODO: 2.9 KB. Hides the log's pages, sets "MainMenu_Log_List_Preview_Background_Badge"
    // or "_Cook", the icon (ICON_ID_EVENT_ENGAEDGE_RING for the ring), Txt_Num1 and Txt_Num2,
    // the scroll ("Lct_Scroll", "Scroll_L_Type_Log") and plays SE_SYS_Menu_Record_Window_In.
}

// Scrolls the badge or recipe log list `list` towards row `row` as winMailListScroll does the
// mail, placing the units on Lct_Unit_List1-3 and selecting `cursor`.
// 0x7100485c48
void winLogListScroll(WinWork* wp, s32 list, f32* scroll, s32* top, s32 row, s32 cursor, s32 count,
                      s32 visible) {
    (void)wp;
    (void)list;
    (void)scroll;
    (void)top;
    (void)row;
    (void)cursor;
    (void)count;
    (void)visible;
    // TODO: 1.3 KB; see winMailListScroll and winLogListScrollBar.
}

// ---- The log's lists and memo, the badge and item units, the mail list and the open letter
// (0x710048612c to 0x7100490000). Names invented after the layouts they work on
// (NAME_PROVENANCE.md).

// The index of the icon called `name` in the HUD's icon archive, of its 3D set with `is3d`
// (0x710096db60, unit ui/hud_4; not decompiled yet, name invented).
s32 IconGetIndex(const char* name, bool is3d);
// Whether the log lists item `item` as a badge with its BP: a badge of a kind the log shows, the
// gold emblem only once it is collected (0x710099f740; not decompiled yet, name invented).
bool winLogIsBadge(const wld::fld::item::ItemData* item);

namespace {

// The item data of item `id` (an index into the item table), or null when the table is missing.
inline const wld::fld::item::ItemData* WinItemData(s32 id) {
    const wld::fld::item::ItemData* data = static_cast<const wld::fld::item::ItemData*>(
        g_Wld->m_ItemData.getAs<wld::res::ResElf>()->getSymbol("wld::fld::data::s_Data"));
    return data != nullptr ? &data[id] : nullptr;
}

// The data of the letter called `name`, or null.
inline const wld::fld::data::UIMailData* WinFindMailData(const char* name) {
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

// Shows the icon of item `itemId` on the material "Cmn_Dummy_AM" of `model`.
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

// Whether item `item` was ever collected (its "SysItem_<id>_Collected" save flag).
inline bool IsItemCollected(const wld::fld::item::ItemData* item) {
    return pouch::g_Switch->getGswf(wld::fld::item::GetCollectedFlag(as::string(item->id)).c_str());
}

// The text writer of the text locator `node` of `layer`'s own model, or null.
inline msg::TextWriter* FindWriter(Layer& layer, const char* node) {
    if (layer.m_Model == nullptr || layer.m_Root == nullptr) {
        return nullptr;
    }
    UI* ui = layer.findUI(layer.m_Model, node);
    return ui != nullptr ? ui->m_TextPane.get()->m_Writer : nullptr;
}

// The rectangle the text with this label takes printed by `writer`.
inline nn::font::Rectangle LabelRect(msg::TextWriter* writer, const char* label) {
    nn::font::Rectangle rect = {0.0f, 0.0f, 0.0f, 0.0f};
    const u16* text = msg::g_Manager->getText(label);
    writer->CalcStringRect(&rect, text, msg::g_Manager->getTextSize(label) / 2);
    return rect;
}

// Sets the writer's base scale and its scale from the font size.
inline void SetBaseScale(msg::TextWriter* writer, f32 x, f32 y) {
    writer->m_BaseScaleX = x;
    writer->m_BaseScaleY = y;
    writer->SetScale(writer->GetFontSize() * x * writer->m_WidthRatio, writer->GetFontSize() * y);
}

// Prints `length` units of `text` with `writer` from its origin, in `color`.
inline void PrintExpanded(msg::TextWriter* writer, const char16_t* text, s32 length, nn::util::Color4u8 color) {
    writer->StartPrint();
    writer->resetCursor();
    writer->SetTextColor(color);
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    writer->EndPrint();
}

// Stops the animation on channel 0 of the model on locator `part` of `layer`.
inline void StopPartAnim(Layer& layer, const char* part) {
    for (std::map<gfx::lct::Locator*, BindModel*>::iterator it = layer.m_PartModels.begin();
         it != layer.m_PartModels.end(); ++it) {
        if (std::strcmp(part, it->first->m_Name) == 0) {
            if (it->second != nullptr) {
                if (gfx::ModelAnim* anim = it->second->m_Obj->m_AnimSet->m_Anims[0]) {
                    anim->m_Speed = 0.0f;
                }
            }
            break;
        }
    }
}

}  // namespace

// 0x710048612c
void winLogListUnitsUpdate(WinWork* wp, s32 list, s32 top, s32 columns) {
    std::string unit = "Unit_List_Frame_";
    const WinItemList* items;
    s32 count;
    if (list == 1) {
        unit += "Cook";
        items = &g_WinWork.logFoodList;
        count = items->count;
    } else if (list == 0) {
        unit += "Badge";
        items = &g_WinWork.logBadgeList;
        count = items->count;
    } else {
        items = nullptr;
        count = 0;
    }
    const char* unknown = list != 0 ? "Unit_List_Icon_Unkown" : "Unit_List_Icon_Unkown_Badge";
    for (s32 i = 0; i < WIN_LOG_LIST_UNIT_COUNT; i++) {
        Layer& layer = g_WinModel.m_LogListUnits[i];
        if (layer.m_Parts.empty()) {
            continue;
        }
        s32 row = columns * top - columns + i;
        if (row < 0 || row >= count) {
            layer.refresh();
            continue;
        }
        layer.show();
        // The frames of the units alternate by row.
        std::string anim = unit + ((i & 1) == top % 2 ? "1" : "2");
        layer.playAnim(anim.c_str(), 0, false, false, false);
        const wld::fld::item::ItemData* item = WinItemData(items->ids[row]);
        if (IsItemCollected(item)) {
            layer.playAnim("Unit_List_Icon_Open", 1, false, false, false);
            SetItemIcon(layer.m_Model, item->id);
        } else {
            layer.playAnim(unknown, 1, false, false, false);
        }
    }
}

// 0x710048693c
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
    bool collected = IsItemCollected(item);
    s32 needBp = winLogIsBadge(item) ? item->needBp : -1;
    if (!collected) {
        list.playAnim("MainMenu_Log_List_Preview_Icon_Unkown", 1, false, false, false);
        winExplainSet(&g_WinWork, -2, "msg_menu_none_explain", "", "", -1);
        setLayerText(&list, "Txt_Name", "MainMenuLog_List05", "MainMenuLog_List06");
        return;
    }
    list.playAnim("MainMenu_Log_List_Preview_Icon_Open", 1, false, false, false);
    winExplainSet(&g_WinWork, -2, item->monosiriLabel, item->labelName, "", needBp);
    setLayerText(&list, "Txt_Name", "MainMenuLog_List05", item->labelName);
    SetItemIcon(list.m_Model, item->id);
}

// 0x7100486e24
void winLogMemoOpen() {
    WinModel& model = g_WinModel;
    winLogPagesHide();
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
            button.setTextBox("Txt_", "un_starpiece_00" + number, math::Vec2(0.0f, 0.0f), 1, 1,
                              "MainMenuLog_Memo_List_Title");
        }
    }
    model.m_MemoShineButtons[0].playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
    for (u32 i = 0; i < WIN_MEMO_BUTTON_COUNT - 1; i++) {
        Layer& button = model.m_MemoShineButtons[i + 1];
        button.playAnim("Btn_Select_Log_Memo_Default", 0, false, false, false);
        if (i < g_WinWork.memoShines.size()) {
            std::string number = g_WinWork.memoShines[i];
            // FAKE: main keeps a second static origin here, copied from Vector3f::ConstantZero.
            static const math::Vec2 s_Origin = math::Vec2(0.0f, 0.0f);
            button.setTextBox("Txt_", "un_supercoin_00" + number, s_Origin, 1, 1, "MainMenuLog_Memo_List_Title");
        }
    }
}

// 0x71004873e4
void winMemoPrintText(WinWork* wp, const std::string& node, const std::string& label, const nn::util::Float2& pos,
                      s32 width, s32 height, const char* label2, bool fit) {
    Layer& memo = g_WinModel.m_LogMemo;
    if (msg::TextWriter* writer = FindWriter(memo, node.c_str())) {
        SetBaseScale(writer, 1.0f, -1.0f);
        bool narrow = true;
        if (fit) {
            // Texts wider than the memo are squeezed to 780 pixels.
            nn::font::Rectangle rect = LabelRect(writer, label.c_str());
            if (rect.right - rect.left > 780.0f) {
                SetBaseScale(writer, 780.0f / (rect.right - rect.left), -1.0f);
            }
            narrow = false;
        }
        writer->m_Pane->m_NarrowStyle = narrow;
    }
    memo.printText(node, label, pos, width, height, label2);
}

// 0x71004876cc
void winMemoTextBox(WinWork* wp, const std::string& node, const std::string& label, const math::Vec2& origin,
                    s32 option0, s32 option1, const std::string& style) {
    Layer& memo = g_WinModel.m_LogMemo;
    if (msg::TextWriter* writer = FindWriter(memo, node.c_str())) {
        writer->m_Pane->m_NarrowStyle = true;
    }
    memo.setTextBox(node, label, origin, option0, option1, style);
}

// 0x7100487808
f32 winMemoTextHeight(WinWork* wp, const std::string& node, const std::string& label) {
    msg::TextWriter* writer = FindWriter(g_WinModel.m_LogMemo, node.c_str());
    if (writer == nullptr) {
        return 0.0f;
    }
    nn::font::Rectangle rect = LabelRect(writer, label.c_str());
    return std::fabs(rect.bottom - rect.top);
}

// 0x7100487ad4
void winMemoStarPieceButtonsUpdate(WinWork* wp, s32 top) {
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_MemoStarPieceButtons[i];
        if (button.m_Parts.empty()) {
            continue;
        }
        s32 row = i + top - 1;
        if (i + top < 1 || static_cast<u32>(row) >= g_WinWork.memoStarPieces.size()) {
            button.refresh();
        } else {
            button.show();
            static const math::Vec2 s_Origin = math::Vec2(0.0f, 0.0f);
            button.setTextBox("Txt_", "un_starpiece_00" + g_WinWork.memoStarPieces.at(row), s_Origin, 1, 1,
                              "MainMenuLog_Memo_List_Title");
        }
    }
}

// 0x7100487e14
void winMemoShineButtonsUpdate(WinWork* wp, s32 top) {
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_MemoShineButtons[i];
        if (button.m_Parts.empty()) {
            continue;
        }
        s32 row = i + top - 1;
        if (i + top < 1 || static_cast<u32>(row) >= g_WinWork.memoShines.size()) {
            button.refresh();
        } else {
            button.show();
            static const math::Vec2 s_Origin = math::Vec2(0.0f, 0.0f);
            button.setTextBox("Txt_", "un_supercoin_00" + g_WinWork.memoShines.at(row), s_Origin, 1, 1,
                              "MainMenuLog_Memo_List_Title");
        }
    }
}

namespace {

// The height of locator `name` of the memo, 0 when there is none.
inline f32 MemoLocatorY(const char* name) {
    gfx::lct::Locator* locator = g_WinModel.m_LogMemo.findLocator(name);
    const nn::util::Float3& pos = locator == nullptr
                                      ? reinterpret_cast<const nn::util::Float3&>(nn::util::Vector3f::ConstantZero)
                                      : locator->m_WorldPos;
    return pos.y;
}

// Scrolls one of the memo's lists (`buttons`, under locator `first`) a quarter of the way towards
// row `row` and places its buttons, as winMailListScroll does the mail list's. Returns the first
// row shown, or -1 when the list did not move.
inline bool MemoListScroll(Layer* buttons, const char* first, const char* second, f32* scroll, s32 row,
                           f32* outY, f32* outStep, s32* outTop, s32* prevTop) {
    f32 step = std::round(MemoLocatorY(second) - MemoLocatorY(first));
    if (std::fabs(step) < 1.0f) {
        return false;
    }
    f32 prev = *scroll;
    f32 delta = (step * static_cast<f32>(row) - prev) * 0.25f;
    *scroll = std::fabs(delta) > 1.0f ? prev + delta : step * static_cast<f32>(row);
    f32 size = std::fabs(step);
    f32 rest = std::fabs(*scroll);
    while (rest > size) {
        rest -= size;
    }
    f32 offset = *scroll < 0.0f ? -rest : rest;
    f32 margin = step * 0.5f + 10.0f;
    f32 base = MemoLocatorY(first) - step;
    f32 back = step > 0.0f ? -step : step;
    f32 y = base - offset;
    while (y >= base - margin) {
        y += back;
    }
    *prevTop = static_cast<s32>((step + (prev - margin)) / step);
    *outTop = static_cast<s32>((step + (*scroll - margin)) / step);
    *outY = y - base - step;
    *outStep = step;
    return true;
}

}  // namespace

// 0x7100488154
void winMemoStarPieceListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor) {
    if (g_WinWork.memoStarPieces.empty()) {
        return;
    }
    f32 y, step;
    s32 newTop, prevTop;
    if (!MemoListScroll(g_WinModel.m_MemoStarPieceButtons, "Lct_Btn_Starpiece_1", "Lct_Btn_Starpiece_2", scroll,
                        row, &y, &step, &newTop, &prevTop)) {
        return;
    }
    if (prevTop != newTop) {
        winMemoStarPieceButtonsUpdate(wp, newTop);
        winScrollBar(g_WinModel.m_LogMemo.findPartModel("Lct_Scroll_Starpiece_Select"), row,
                     g_WinWork.memoStarPieces.size(), 8, "Scroll_L");
        s32 distance = newTop - row;
        if ((distance < 0 ? -distance : distance) <= 1 && wp->memoState == 1) {
            winMemoStarPieceSelect(wp, cursor - newTop + 1);
        }
    }
    *top = newTop;
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_MemoStarPieceButtons[i];
        if (!button.m_Parts.empty()) {
            g_WinModel.m_LogMemo.attach("Lct_Btn_Starpiece_1", &button,
                                        math::Vec3(0.0f, step * static_cast<f32>(i) + y, 0.0f));
        }
    }
}

// 0x71004888d4
void winMemoShineListScroll(WinWork* wp, f32* scroll, s32* top, s32 row, s32 cursor) {
    if (g_WinWork.memoShines.empty()) {
        return;
    }
    f32 y, step;
    s32 newTop, prevTop;
    if (!MemoListScroll(g_WinModel.m_MemoShineButtons, "Lct_Btn_Shine_1", "Lct_Btn_Shine_2", scroll, row, &y,
                        &step, &newTop, &prevTop)) {
        return;
    }
    if (prevTop != newTop) {
        winMemoShineButtonsUpdate(wp, newTop);
        winScrollBar(g_WinModel.m_LogMemo.findPartModel("Lct_Scroll_Shine_Select"), row,
                     g_WinWork.memoShines.size(), 8, "Scroll_L");
        s32 distance = newTop - row;
        if ((distance < 0 ? -distance : distance) <= 1 && g_WinWork.itemState != WIN_ITEM_STATE_SORT &&
            wp->memoState == 1) {
            winMemoShineSelect(wp, cursor - newTop + 1);
        }
    }
    *top = newTop;
    for (s32 i = 0; i < WIN_MEMO_BUTTON_COUNT; i++) {
        Layer& button = g_WinModel.m_MemoShineButtons[i];
        if (!button.m_Parts.empty()) {
            g_WinModel.m_LogMemo.attach("Lct_Btn_Shine_1", &button,
                                        math::Vec3(0.0f, step * static_cast<f32>(i) + y, 0.0f));
        }
    }
}

// 0x710048960c
bool winMemoStarPieceChapterComplete(WinWork* wp, s32 chapter) {
    s32 current = winGetChapter();
    s32 gallery = winGetGalleryChapter();
    if (chapter + 1 < gallery || current == 10) {
        if (chapter < 9) {
            return wld::fld::data::IsStarpieceAllGot(chapter);
        }
        return true;
    }
    return false;
}

// 0x710048966c
bool winMemoShineChapterComplete(WinWork* wp, s32 chapter) {
    s32 current = winGetChapter();
    s32 gallery = winGetGalleryChapter();
    if (chapter + 1 < gallery || current == 10) {
        if (chapter < 9) {
            return wld::fld::data::IsShineAllGot(chapter);
        }
        return true;
    }
    return false;
}

// 0x71004896cc
bool winSoundGalleryHasNew(WinWork* wp, s32 chapter) {
    pouch::PouchData* pouch = pouch::g_PouchData;
    // The music badge lets the gallery play the original tunes.
    s32 musicBadges = 0;
    for (s32 i = 0; i < pouch::BADGE_COUNT; i++) {
        if (pouch->haveBadges[i] == "ITEM_BADGE_MUSIC_CHANGE") {
            musicBadges++;
        }
    }
    s32 count = wld::fld::data::GetGallerySoundCount(chapter, musicBadges > 0);
    for (s32 i = 0; i < count; i++) {
        const wld::fld::data::UIGallerySoundData* sound =
            wld::fld::data::GetGallerySound(chapter, musicBadges > 0, i);
        if (sound == nullptr || (sound->flag != nullptr && !pouch::g_Switch->getGswf(sound->flag))) {
            continue;
        }
        const wld::fld::data::UIGallerySoundData* shown =
            wld::fld::data::GetGallerySound(g_WinWork.soundChapter, g_WinWork.soundArranged, i);
        if (shown != nullptr && ((g_WinWork.soundArranged && shown->both) ||
                                 (shown->flag != nullptr && !pouch::g_Switch->getGswf(shown->flag)))) {
            continue;
        }
        const bool* open = musicBadges > 0 ? pouch->gallerySoundNostalgicOpen : pouch->gallerySoundOpen;
        if (!open[chapter * 50 + i]) {
            return true;
        }
    }
    return false;
}

// 0x7100489874
void winBadgeBpGauge(WinWork* wp, s32 on, s32 off) {
    Layer& menu = g_WinModel.m_Menus[WIN_MENU_BADGE];
    for (s32 i = 0; i < 10; i++) {
        std::string part = "Lct_BPOn0" + std::to_string(i);
        menu.playPartAnim(part.c_str(), "Badge_BP_On_Gain", 0, false, false, false);
        StopPartAnim(menu, part.c_str());
        menu.setPartAnimFrame(part.c_str(), 0, static_cast<f32>(std::min(std::max(on, 0), 10)));
        on -= 10;
    }
    for (s32 i = 0; i < 10; i++) {
        std::string part = "Lct_BPOff0" + std::to_string(i);
        menu.playPartAnim(part.c_str(), "Badge_BP_Off_Gain", 0, false, false, false);
        StopPartAnim(menu, part.c_str());
        menu.setPartAnimFrame(part.c_str(), 0, static_cast<f32>(std::min(std::max(off, 0), 10)));
        off -= 10;
    }
}

// 0x7100489ea8
void winItemUnitSet(WinWork* wp, s32 index, math::Vec3 pos, s32 id, Layer* unit, const char* node,
                    const char* label, bool enabled) {
    if (id < 1) {
        unit->refresh();
        return;
    }
    const wld::fld::item::ItemData* data = WinItemData(id);
    SetItemIcon(unit->m_Model, data->id);
    unit->show();
    if (unit->m_Model != nullptr) {
        unit->m_Model->m_Translate = pos._v;
        if (msg::TextWriter* writer = FindWriter(*unit, node)) {
            msg::pm2::InsertValues values;
            values.values[0] = msg::Message::Value(WinItemData(id)->labelName);
            char16_t text[0x100];
            s32 length = msg::pm2::ExpandText(values, text, 0x200, label);
            PrintExpanded(writer, text, length,
                          enabled ? nn::util::Color4u8::ConstantBlack : nn::util::Color4u8::ConstantGray);
        }
    }
    // The icon of an item that cannot be used is grey.
    if (gfx::UiGrayScaleComponent* gray = gfx::FindComponent<gfx::UiGrayScaleComponent>(unit->m_Model->m_Obj)) {
        gray->setMaterialRate(enabled ? 0.0f : 1.0f, "Mt_Icon");
    }
}

// 0x710048a3e0
void winBadgeUnitsShow(WinWork* wp, bool show) {
    WinModel& model = g_WinModel;
    for (s32 i = 0; i < WIN_BADGE_UNIT_COUNT; i++) {
        if (show) {
            model.m_BadgeUnits[i].show();
            model.m_BadgeWindowUnits[i].show();
        } else {
            model.m_BadgeUnits[i].refresh();
            model.m_BadgeWindowUnits[i].refresh();
        }
    }
}

// 0x710048b5d8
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

    const char* anim;
    if (!selected) {
        anim = equipped ? "Btn_Select_Badge_Equip" : disabled ? "Btn_Select_Badge_Disable" : "Btn_Select_Badge_Default";
    } else {
        anim = equipped   ? "Btn_Select_Badge_EquipSelect"
               : disabled ? "Btn_Select_Badge_DisableSelect"
                          : "Btn_Select_Badge_Select";
    }
    unit.playAnim(anim, 0, false, false, false);
    if (!unit.m_Parts.empty()) {
        gfx::ModelAnim* push = unit.m_Model->m_Obj->m_AnimSet->m_Anims[1];
        if (push != nullptr && push->isEnd()) {
            unit.removeAnime(1);
        }
    }

    // The BP the badge needs, and the same on the node its animation moves.
    msg::TextWriter* bpWriter = FindWriter(unit, "Txt_BP");
    if (bpWriter == nullptr) {
        return;
    }
    msg::TextWriter* animWriter = FindWriter(unit, "Txt_BP_Anm");
    if (bp < 0) {
        bpWriter->StartPrint();
        bpWriter->resetCursor();
        bpWriter->EndPrint();
        if (animWriter != nullptr) {
            animWriter->StartPrint();
            animWriter->resetCursor();
            animWriter->EndPrint();
        }
        return;
    }
    msg::pm2::InsertValues values;
    values.values[0].intValue = bp;
    char16_t text[0x100];
    s32 length = msg::pm2::ExpandText(values, text, 0x200, "MainMenuBadge_00");
    nn::util::Color4u8 color = disabled ? nn::util::Color4u8::ConstantGray : nn::util::Color4u8::ConstantBlack;
    PrintExpanded(bpWriter, text, length, color);
    if (animWriter != nullptr) {
        PrintExpanded(animWriter, text, length, color);
    }
}

namespace {

// Shows letter `entry` of the mail list on mail unit `unit`: its number, title and sender, the
// letter's kind and its completion icon.
inline void SetMailUnit(Layer& unit, const WinMailEntry& entry) {
    std::string name = entry.name;
    const wld::fld::data::UIMailData* data = WinFindMailData(name.c_str());
    setLayerText(&unit, "Txt_Num", "MainMenuItem_Mail_01", entry.order);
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

// 0x710048c398
void winMailUnitsSet() {
    WinModel& model = g_WinModel;
    if (!model.m_MailOpenWindow.m_Parts.empty()) {
        for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
            Layer& unit = model.m_MailUnits[i];
            unit.playAnim("Btn_Select_Mail_Default", 4, false, false, false);
            if (i != 0 && i <= g_WinWork.mailCount) {
                SetMailUnit(unit, g_WinWork.mails[i - 1]);
            }
        }
    }
    // FAKE: winMailStatesUpdate never reads its WinWork and main passes none.
    WinWork* unset;
    winMailStatesUpdate(unset, 0);
    winMailUnreadUpdate();
}

// 0x710048ca6c
void winMailStatesUpdate(WinWork* wp, s32 top) {
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++, top++) {
        if (top <= 0 || top > g_WinWork.mailCount) {
            continue;
        }
        Layer& unit = g_WinModel.m_MailUnits[i];
        std::string name = g_WinWork.mails[top - 1].name;
        if (pouch::g_PouchData->getMailState(name) == pouch::MAIL_RECEIVED) {
            unit.playAnim("Btn_Select_Mail_Unopen", 0, false, false, false);
        } else if (pouch::g_PouchData->getMailState(name) == pouch::MAIL_OPENED) {
            unit.playAnim("Btn_Select_Mail_Opened", 0, false, false, false);
        }
        unit.playPartAnim("Lct_New", pouch::g_PouchData->isMailLook(name) ? "Info_New_Off" : "Info_New_On", 0,
                          false, false, false);
    }
}

// 0x710048cbe4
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
    values.values[0].intValue = unread;
    char16_t text[0x80];
    s32 length = msg::pm2::ExpandText(values, text, 0x100, "MainMenuItem_Btn03_Unread");
    msg::TextWriter* writer = ui->m_TextPane.get()->m_Writer;
    writer->StartPrint();
    writer->resetCursor();
    nn::font::TextWriterBase<u16> printer(*writer);
    printer.PrintImpl(reinterpret_cast<const u16*>(text), length, 0, nullptr, nullptr);
    writer->SetCursor(printer.GetCursorX(), printer.GetCursorY());
    writer->EndPrint();
}

// 0x710048df9c
void winMailListUpdate(WinWork* wp, s32 cursor) {
    for (s32 i = 0; i < WIN_MAIL_UNIT_COUNT; i++) {
        // FAKE: main tests the log list's units here, not the mail units.
        if (g_WinModel.m_LogListUnits[i].m_Parts.empty()) {
            continue;
        }
        Layer& unit = g_WinModel.m_MailUnits[i];
        s32 row = i + cursor;
        if (row < 1 || row > g_WinWork.mailCount) {
            unit.refresh();
            continue;
        }
        unit.show();
        SetMailUnit(unit, g_WinWork.mails[row - 1]);
    }
    winMailStatesUpdate(wp, cursor);
}

namespace {

// The height of the open letter's text: its body and second part, plus the margin.
inline f32 MailBodyHeight(const wld::fld::data::UIMailData* mail, msg::TextWriter* writer) {
    nn::font::Rectangle rect = LabelRect(writer, mail->body);
    f32 height = rect.GetHeight();
    if (mail->body2 != nullptr) {
        height += LabelRect(writer, mail->body2).GetHeight();
    }
    return std::fabs(height) + 70.0f;
}

}  // namespace

// 0x710048e824
void winMailOpen(WinWork* wp, const wld::fld::data::UIMailData* mail, s32 top, s32 row, s32 cursor) {
    if (mail == nullptr) {
        return;
    }
    WinModel& model = g_WinModel;
    static const nn::util::Vector3f s_Zero = nn::util::Vector3f::ConstantZero;
    model.m_MailOpenWindow.refresh();
    model.m_LugBook.refresh();
    if (Layer* badgeWindow = g_Manager->findBind("Wdw_Badge")) {
        badgeWindow->refresh();
    }
    model.m_ItemWindow.playAnim("Wdw_Common_In", 0, false, false, false);
    if (model.m_ItemWindow.m_Model != nullptr) {
        model.m_ItemWindow.m_Model->m_Translate = s_Zero._v;
    }
    winMailStatesUpdate(wp, top);
    winMailUnreadUpdate();
    Layer& window = model.m_MailOpenWindow;
    if (window.m_Parts.empty()) {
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
    // The pushed mail unit, when the cursor's row is shown.
    s32 distance = g_WinWork.mailCursor - g_WinWork.mailTop;
    if ((distance < 0 ? -distance : distance) < 2) {
        Layer& unit = model.m_MailUnits[cursor - (distance + row) + 1];
        if (!unit.m_Parts.empty()) {
            BindModel* unitModel = unit.m_Model;
            if (unitModel->m_SoundSignal.GetPtr() != nullptr) {
                snd::SoundSignal::StartAnime(unitModel->m_SoundSignal.Get<snd::SoundSignal>(),
                                             unitModel->m_SignalTarget, "Btn_Select_Mail_Push", 4);
            }
            unitModel->m_Obj->m_AnimSet->play("Btn_Select_Mail_Push", 4, 0);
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
            setLayerText(&window, "Txt_Sender",
                         (mail->flags & wld::fld::data::UI_MAIL_NAZO) ? "msg_mail_nazo_stg3_name_00_from"
                                                                       : mail->title);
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
    if (msg::TextWriter* writer = FindWriter(window, "Txt_MailBody")) {
        f32 fontHeight = writer->GetFont() != nullptr ? static_cast<f32>(writer->GetFont()->GetLineFeed()) : 0.0f;
        writer->SetLineSpace(-70.0f - fontHeight * writer->GetScaleY());
    }
    window.setText("Txt_MailBody", mail->body, mail->body2, -435.0f, 0.0f);
    f32 height = 0.0f;
    if (mail->image < 0) {
        window.playAnim("MainMenu_Mail_OpenWdw_Image_Off", 3, false, false, false);
    } else {
        window.playAnim("MainMenu_Mail_OpenWdw_Image_On", 3, false, false, false);
        window.playAnim("MainMenu_Mail_OpenWdw_Image", 2, false, false, false);
        if (!window.m_Parts.empty()) {
            if (gfx::ModelAnim* image = window.m_Model->m_Obj->m_AnimSet->m_Anims[2]) {
                image->m_Speed = 0.0f;
            }
        }
        window.setAnimFrame(2, static_cast<f32>(mail->image));
        if (msg::TextWriter* writer = FindWriter(window, "Txt_MailBody")) {
            height = MailBodyHeight(mail, writer);
        }
        if (gfx::lct::Locator* image = window.findLocator("Temp_Image")) {
            image->m_Translate->setY(-height);
        }
    }
}

// 0x710048f758
void winMailClose(WinWork* wp) {
    g_WinModel.m_ItemWindow.playAnim("Wdw_Common_Out", 0, false, false, false);
    wp->itemWindowOpen = true;
    if (!g_WinModel.m_Fade.m_Parts.empty()) {
        g_WinModel.m_Fade.playAnim("Fade_Thin_Black_Out", 0, false, false, false);
    }
}

// 0x710048f7e8
void winMailScroll(WinWork* wp, const wld::fld::data::UIMailData* mail, f32 scroll) {
    Layer& window = g_WinModel.m_MailOpenWindow;
    if (window.m_Parts.empty()) {
        return;
    }
    // The letter's text moves up by the scroll.
    if (gfx::lct::Locator* body = window.m_Model->m_Obj->m_Locators->findLocator("Txt_MailBody")) {
        body->m_Translate->setX(0.0f);
        body->m_Translate->setY(scroll - 70.0f);
        body->m_Translate->setZ(0.0f);
        body->m_IsEnabled = true;
    }
    f32 height = 0.0f;
    if (mail != nullptr) {
        if (msg::TextWriter* writer = FindWriter(window, "Txt_MailBody")) {
            height = MailBodyHeight(mail, writer);
        }
    }
    if (gfx::lct::Locator* image = window.findLocator("Temp_Image")) {
        image->m_Translate->setY(scroll - height);
    }
    window.playAnim("MainMenu_Mail_OpenWdw_Scroll", 4, false, false, false);
    window.setAnimFrame(4, static_cast<f32>(static_cast<s32>(-scroll) % 70));
    if (!window.m_Parts.empty()) {
        if (gfx::ModelAnim* anim = window.m_Model->m_Obj->m_AnimSet->m_Anims[4]) {
            anim->m_Speed = 0.0f;
        }
    }
    // The scroll bar shows while the letter is taller than its window (580 pixels).
    f32 length = -70.0f;
    f32 image = 0.0f;
    if (mail != nullptr) {
        if (msg::TextWriter* writer = FindWriter(window, "Txt_MailBody")) {
            length = MailBodyHeight(mail, writer) - 70.0f;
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
    winScrollBar(window.findPartModel("Lct_Scroll"), static_cast<s32>(scroll), static_cast<s32>(length + image), 0x244,
                 "Scroll_LL");
}

// 0x710048ff64
f32 winMailScrollMax(WinWork* wp, const wld::fld::data::UIMailData* mail) {
    if (mail == nullptr) {
        return 0.0f;
    }
    f32 height = -650.0f;
    if (msg::TextWriter* writer = FindWriter(g_WinModel.m_MailOpenWindow, "Txt_MailBody")) {
        height = MailBodyHeight(mail, writer) - 650.0f;
    }
    if (height <= 0.0f) {
        height = 0.0f;
    }
    f32 image = mail->image >= 0 ? static_cast<f32>(mail->imageHeight) : 0.0f;
    return height + image;
}

}  // namespace hud
}  // namespace ui
