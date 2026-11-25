// The display of Bobbery's Bomb Squad throws (unit wld/btl/ui/ui_shot, 0x7100816e58).

#include "wld/btl/ui/ui_shot.h"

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
