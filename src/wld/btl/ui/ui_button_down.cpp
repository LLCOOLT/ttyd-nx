// The display of an action command that presses a row of buttons in turn.

#include "wld/btl/ui/ui_button_down.h"

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIButtonDown::~UIButtonDown() {}

/** Loads the plate and its seven buttons with their check marks. */
void UIButtonDown::entry() {
    if (isEntried()) {
        return;
    }
    m_State = BUTTON_DOWN_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Plate = new UILayer(m_Manager);
    addChild(m_Plate);
    m_Plate->load("plate", "ui/battle", "AC_Input_Key");
    m_Keys[0].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Button);
    m_Keys[0].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[0].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Check);
    m_Keys[0].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[1].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Button);
    m_Keys[1].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[1].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Check);
    m_Keys[1].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[2].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Button);
    m_Keys[2].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[2].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Check);
    m_Keys[2].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[3].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[3].m_Button);
    m_Keys[3].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[3].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[3].m_Check);
    m_Keys[3].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[4].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[4].m_Button);
    m_Keys[4].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[4].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[4].m_Check);
    m_Keys[4].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[5].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[5].m_Button);
    m_Keys[5].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[5].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[5].m_Check);
    m_Keys[5].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[6].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[6].m_Button);
    m_Keys[6].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[6].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[6].m_Check);
    m_Keys[6].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UIButtonDown::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display once it is loaded, and hides it when its closing animation is over. */
void UIButtonDown::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == BUTTON_DOWN_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_State = BUTTON_DOWN_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

/** Draws the row of buttons to press: right ones get a circle, and the first wrong or missed one a cross. */
void UIButtonDown::draw() {
    if (m_State == BUTTON_DOWN_STATE_SHOWN || m_State == BUTTON_DOWN_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            s32 count = ac->m_Params[2];
            // Each button's face (the frames of AC_Parts_Key: A, B, X, Y, L, R).
            for (s32 i = 0; i < count; i++) {
                UIButtonDownKey& key = m_Keys[i];
                u32 pad = ac->m_ButtonDownKeys[i];
                if (pad == 0) {
                    continue;
                }
                if ((ac->m_Flag & ac::ACFLAG_BUTTONDOWN_DISP_NEXTBUTTON_ONLY) && i > ac->m_OutputParams[0]) {
                    continue;
                }
                switch (pad) {
                case BTLPAD_A:
                    key.m_Button->setAnimeFrame(0.0f, 0);
                    break;
                case BTLPAD_B:
                    key.m_Button->setAnimeFrame(1.0f, 0);
                    break;
                case BTLPAD_X:
                    key.m_Button->setAnimeFrame(2.0f, 0);
                    break;
                case BTLPAD_Y:
                    key.m_Button->setAnimeFrame(3.0f, 0);
                    break;
                case BTLPAD_TRIGGERLEFT:
                    key.m_Button->setAnimeFrame(4.0f, 0);
                    break;
                case BTLPAD_TRIGGERRIGHT:
                    key.m_Button->setAnimeFrame(5.0f, 0);
                    break;
                }
            }
            for (s32 i = 0; i < count; i++) {
                UIButtonDownKey& key = m_Keys[i];
                if (i == ac->m_ButtonDownIndex) {
                    key.m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                }
                if (ac->m_ButtonDownResults[i] != 0) {
                    key.m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                    if (ac->m_ButtonDownResults[i] == 1) {
                        if (!key.m_Check->isShow()) {
                            if (ac->m_Params[3] == -4) {
                                snd::se::Play("ok", "SE_BTL_SYS_OK", snd::Fade(0.0f), 0.0f, 1.0f);
                            } else {
                                snd::se::Play("ok", "SE_BTL_SYS_OK", snd::Fade(0.0f), 0.0f, 1.0f);
                            }
                        }
                        key.m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Maru", 1, 0, 0.0f);
                        key.m_Check->show();
                    } else {
                        // A wrong button ends the display.
                        if (!key.m_Check->isShow()) {
                            snd::se::Play("ok", "SE_BTL_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                        key.m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Batsu", 1, 0, 0.0f);
                        key.m_Check->show();
                        break;
                    }
                } else if (ac->m_ResultAC == 4 || ac->m_ResultAC == 2) {
                    // So does the end of the command before this button.
                    if (!key.m_Check->isShow()) {
                        snd::se::Play("ok", "SE_BTL_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    key.m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    key.m_Check->changeAnime("AC_Parts_Check_Batsu", 1, 0, 0.0f);
                    key.m_Check->show();
                    break;
                }
                if (ac->m_ButtonDownResults[i] == 0) {
                    key.m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    key.m_Button->changeAnime("AC_Parts_Key_Light", 2, 0, 0.0f);
                    key.m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                }
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIButtonDown::show() {}

/** Hides the display. */
void UIButtonDown::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plate->hide();
    m_Keys[0].m_Button->hide();
    m_Keys[0].m_Check->hide();
    m_Keys[1].m_Button->hide();
    m_Keys[1].m_Check->hide();
    m_Keys[2].m_Button->hide();
    m_Keys[2].m_Check->hide();
    m_Keys[3].m_Button->hide();
    m_Keys[3].m_Check->hide();
    m_Keys[4].m_Button->hide();
    m_Keys[4].m_Check->hide();
    m_Keys[5].m_Button->hide();
    m_Keys[5].m_Check->hide();
    m_Keys[6].m_Button->hide();
    m_Keys[6].m_Check->hide();
}

/** Opens the display when the command starts. */
void UIButtonDown::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        // An enemy's command (m_Params[3] -4) shows the plate's other face.
        m_Plate->changeAnime("AC_Input_Key_Type", 0, 0, 0.0f);
        if (ac->m_Params[3] != -4) {
            m_Plate->setAnimeFrame(2.0f, 0);
        } else {
            m_Plate->setAnimeFrame(0.0f, 0);
        }
        m_Plate->setAnimeSpeed(0.0f, 0);
        m_Plate->show();
        for (s32 i = 0; i < 7; i++) {
            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
            m_Keys[i].m_Button->setAnimeFrame(6.0f, 0);
            m_Keys[i].m_Button->setAnimeSpeed(0.0f, 0);
            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Light", 2, 0, 0.0f);
            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
            m_Keys[i].m_Button->show();
            m_Keys[i].m_Check->changeAnime("AC_Parts_Check_Off", 1, 0, 0.0f);
            m_Keys[i].m_Check->hide();
        }
        m_Base->setFollow(ac->m_Params[3] != -4 ? "Lct_Input" : "Lct_Jump_Tornado", m_Plate, false);
        m_Plate->setFollow("Lct_Key_1", m_Keys[0].m_Button, false);
        m_Plate->setFollow("Lct_Key_2", m_Keys[1].m_Button, false);
        m_Plate->setFollow("Lct_Key_3", m_Keys[2].m_Button, false);
        m_Plate->setFollow("Lct_Key_4", m_Keys[3].m_Button, false);
        m_Plate->setFollow("Lct_Key_5", m_Keys[4].m_Button, false);
        m_Keys[0].m_Button->setFollow("Lct_Check", m_Keys[0].m_Check, false);
        m_Keys[1].m_Button->setFollow("Lct_Check", m_Keys[1].m_Check, false);
        m_Keys[2].m_Button->setFollow("Lct_Check", m_Keys[2].m_Check, false);
        m_Keys[3].m_Button->setFollow("Lct_Check", m_Keys[3].m_Check, false);
        m_Keys[4].m_Button->setFollow("Lct_Check", m_Keys[4].m_Check, false);
    }
    m_State = BUTTON_DOWN_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIButtonDown::setup() {
    if (m_Base->isReady() && m_Plate->isReady() && m_Keys[0].m_Button->isReady() &&
        m_Keys[0].m_Check->isReady() && m_Keys[1].m_Button->isReady() && m_Keys[1].m_Check->isReady() &&
        m_Keys[2].m_Button->isReady() && m_Keys[2].m_Check->isReady() && m_Keys[3].m_Button->isReady() &&
        m_Keys[3].m_Check->isReady() && m_Keys[4].m_Button->isReady() && m_Keys[4].m_Check->isReady() &&
        m_Keys[5].m_Button->isReady() && m_Keys[5].m_Check->isReady() && m_Keys[6].m_Button->isReady() &&
        m_Keys[6].m_Check->isReady()) {
        m_Base->createLocator("Lct_Input");
        m_Base->createLocator("Lct_Jump_Tornado");
        m_Base->hide();
        m_Plate->createLocator("Lct_Key_1");
        m_Plate->createLocator("Lct_Key_2");
        m_Plate->createLocator("Lct_Key_3");
        m_Plate->createLocator("Lct_Key_4");
        m_Plate->createLocator("Lct_Key_5");
        m_Plate->hide();
        m_Keys[0].m_Button->createLocator("Lct_Check");
        m_Keys[0].m_Button->hide();
        m_Keys[0].m_Check->hide();
        m_Keys[1].m_Button->createLocator("Lct_Check");
        m_Keys[1].m_Button->hide();
        m_Keys[1].m_Check->hide();
        m_Keys[2].m_Button->createLocator("Lct_Check");
        m_Keys[2].m_Button->hide();
        m_Keys[2].m_Check->hide();
        m_Keys[3].m_Button->createLocator("Lct_Check");
        m_Keys[3].m_Button->hide();
        m_Keys[3].m_Check->hide();
        m_Keys[4].m_Button->createLocator("Lct_Check");
        m_Keys[4].m_Button->hide();
        m_Keys[4].m_Check->hide();
        m_Keys[5].m_Button->createLocator("Lct_Check");
        m_Keys[5].m_Button->hide();
        m_Keys[5].m_Check->hide();
        m_Keys[6].m_Button->createLocator("Lct_Check");
        m_Keys[6].m_Button->hide();
        m_Keys[6].m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIButtonDown::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
