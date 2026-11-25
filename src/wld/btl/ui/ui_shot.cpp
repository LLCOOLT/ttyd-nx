// The display of Bobbery's Bomb Squad throws (unit wld/btl/ui/ui_shot, 0x7100816e58).

#include "wld/btl/ui/ui_shot.h"

#include <cmath>

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIShot::~UIShot() {}

void UIShot::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SHOT_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_BOMB2_Layout");
    m_Arrow = new UILayer(m_Manager);
    addChild(m_Arrow);
    m_Arrow->load("base", "ui/battle", "AC_BOMB2_Arrow");
    m_Buttons[0] = new UILayer(m_Manager);
    addChild(m_Buttons[0]);
    m_Buttons[0]->load("button", "ui/battle", "AC_Parts_Key");
    m_Buttons[1] = new UILayer(m_Manager);
    addChild(m_Buttons[1]);
    m_Buttons[1]->load("button", "ui/battle", "AC_Parts_Key");
    m_Buttons[2] = new UILayer(m_Manager);
    addChild(m_Buttons[2]);
    m_Buttons[2]->load("button", "ui/battle", "AC_Parts_Key");
    m_InputBase = new UILayer(m_Manager);
    addChild(m_InputBase);
    m_InputBase->load("input_base", "ui/battle", "AC_Input_Key");
    UIBase::entry();
}

void UIShot::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIShot::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == SHOT_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_State = SHOT_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

void UIShot::draw() {
    if (m_State == SHOT_STATE_SHOWN || m_State == SHOT_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            // The arrow turns while a throw is aimed.
            if (ac->m_Timer == 1000 || ac->m_Timer == 1001) {
                m_Arrow->show();
                m_Arrow->setLocatorRotate(
                    "Export", 0.0f, 0.0f,
                    0.0f + std::fmod(std::fmod(90.0f - ac->m_ShotAngle, 360.0f) + 360.0f, 360.0f));
            } else {
                m_Arrow->hide();
            }
            for (s32 i = 0; i < SHOT_BUTTON_COUNT; i++) {
                if (i == ac->m_ShotIndex) {
                    switch (ac->m_Timer) {
                    case 1000:
                        m_Buttons[i]->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                        m_Buttons[i]->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                        break;
                    case 1001:
                        m_Buttons[i]->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                        m_Buttons[i]->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                        break;
                    }
                } else if (i > ac->m_ShotIndex) {
                    m_Buttons[i]->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    m_Buttons[i]->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                } else {
                    // A throw already made: lit when it was a good one.
                    m_Buttons[i]->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                    if (ac->m_ShotGood[i]) {
                        m_Buttons[i]->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                    } else {
                        m_Buttons[i]->changeAnime("AC_Parts_Key_Dark", 3, 0, 0.0f);
                    }
                }
            }
        }
    }
    UIBase::draw();
}

void UIShot::show() {}

void UIShot::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Arrow->hide();
    m_InputBase->hide();
    m_Buttons[0]->hide();
    m_Buttons[1]->hide();
    m_Buttons[2]->hide();
}

void UIShot::setup() {
    if (m_Base->isReady() && m_Arrow->isReady() && m_InputBase->isReady() && m_Buttons[0]->isReady() && m_Buttons[1]->isReady() && m_Buttons[2]->isReady()) {
        m_Base->createLocator("Lct_Arrow_Front");
        m_Base->createLocator("Lct_Key_Front");
        m_Base->createLocator("Lct_Arrow_Back");
        m_Base->createLocator("Lct_Key_Back");
        m_Base->hide();
        m_Arrow->createLocator("Lct_Axis");
        m_Arrow->createLocator("Export");
        m_Arrow->enableLocator("Export");
        m_Arrow->hide();
        m_Buttons[0]->createLocator("Lct_Check");
        m_Buttons[0]->hide();
        m_Buttons[1]->createLocator("Lct_Check");
        m_Buttons[1]->hide();
        m_Buttons[2]->createLocator("Lct_Check");
        m_Buttons[2]->hide();
        m_InputBase->createLocator("Lct_Key_1");
        m_InputBase->createLocator("Lct_Key_2");
        m_InputBase->createLocator("Lct_Key_3");
        m_InputBase->hide();
        m_Ready = true;
    }
}

const UIType* UIShot::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
