// The display of an action command that answers signal lights (unit wld/btl/ui/ui_signal_timing, 0x7100812154).

#include "wld/btl/ui/ui_signal_timing.h"

namespace wld {
namespace btl {
namespace ui {

UISignalTiming::~UISignalTiming() {}

void UISignalTiming::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SIGNAL_TIMING_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Plate = new UILayer(m_Manager);
    addChild(m_Plate);
    m_Plate->load("plate", "ui/battle", "AC_VVA1");
    m_Clda = new UILayer(m_Manager);
    addChild(m_Clda);
    m_Clda->load("clda4", "ui/battle", "AC_CLDA4");
    m_Bomb = new UILayer(m_Manager);
    addChild(m_Bomb);
    m_Bomb->load("bomb3", "ui/battle", "AC_BOMB3");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Signals[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Signals[0].m_Layer);
    m_Signals[0].m_Layer->load("signal", "ui/battle", "AC_Parts_Smalllight");
    m_Signals[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Signals[1].m_Layer);
    m_Signals[1].m_Layer->load("signal", "ui/battle", "AC_Parts_Smalllight");
    m_Signals[2].m_Layer = new UILayer(m_Manager);
    addChild(m_Signals[2].m_Layer);
    m_Signals[2].m_Layer->load("signal", "ui/battle", "AC_Parts_Smalllight");
    m_Keys[0].m_Stick = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Stick);
    m_Keys[0].m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Keys[0].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Button);
    m_Keys[0].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[0].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Check);
    m_Keys[0].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[1].m_Stick = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Stick);
    m_Keys[1].m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Keys[1].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Button);
    m_Keys[1].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[1].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Check);
    m_Keys[1].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[2].m_Stick = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Stick);
    m_Keys[2].m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Keys[2].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Button);
    m_Keys[2].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[2].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Check);
    m_Keys[2].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

void UISignalTiming::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UISignalTiming::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == SIGNAL_TIMING_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_Clda->clearFollows();
        m_Bomb->clearFollows();
        m_Plate->clearFollows();
        m_Keys[0].m_Button->clearFollows();
        m_Keys[1].m_Button->clearFollows();
        m_Keys[2].m_Button->clearFollows();
        m_State = SIGNAL_TIMING_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

void UISignalTiming::show() {}

void UISignalTiming::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plate->hide();
    m_Clda->hide();
    m_Bomb->hide();
    m_Button->hide();
    m_Check->hide();
    m_Signals[0].m_Layer->hide();
    m_Signals[1].m_Layer->hide();
    m_Signals[2].m_Layer->hide();
    m_Keys[0].m_Stick->hide();
    m_Keys[0].m_Check->hide();
    m_Keys[1].m_Stick->hide();
    m_Keys[1].m_Check->hide();
    m_Keys[2].m_Stick->hide();
    m_Keys[2].m_Check->hide();
}

void UISignalTiming::setup() {
    if (m_Base->isReady() && m_Plate->isReady() && m_Clda->isReady() && m_Bomb->isReady() && m_Button->isReady() && m_Check->isReady() && m_Signals[0].m_Layer->isReady() && m_Signals[1].m_Layer->isReady() && m_Signals[2].m_Layer->isReady() && m_Keys[0].m_Stick->isReady() && m_Keys[0].m_Button->isReady() && m_Keys[0].m_Check->isReady() && m_Keys[1].m_Stick->isReady() && m_Keys[1].m_Button->isReady() && m_Keys[1].m_Check->isReady() && m_Keys[2].m_Stick->isReady() && m_Keys[2].m_Button->isReady() && m_Keys[2].m_Check->isReady()) {
        m_Base->createLocator("Lct_VVA1");
        m_Base->createLocator("Lct_CLDA4");
        m_Base->createLocator("Lct_BOMB3");
        m_Base->hide();
        m_Plate->createLocator("AC_Parts_Key");
        m_Plate->createLocator("Lct_Smalllight_1");
        m_Plate->createLocator("Lct_Smalllight_2");
        m_Plate->createLocator("Lct_Smalllight_3");
        m_Clda->createLocator("Lct_Stick_1");
        m_Clda->createLocator("Lct_Stick_2");
        m_Clda->createLocator("Lct_Stick_3");
        m_Clda->createLocator("Lct_Smalllight_1");
        m_Clda->createLocator("Lct_Smalllight_2");
        m_Bomb->createLocator("Lct_Key_1");
        m_Bomb->createLocator("Lct_Key_2");
        m_Bomb->createLocator("Lct_Key_3");
        m_Bomb->createLocator("Lct_Smalllight_1");
        m_Bomb->createLocator("Lct_Smalllight_2");
        m_Button->createLocator("Lct_Check");
        m_Button->hide();
        m_Keys[0].m_Stick->createLocator("Lct_Check");
        m_Keys[0].m_Stick->hide();
        m_Keys[0].m_Button->createLocator("Lct_Check");
        m_Keys[0].m_Button->hide();
        m_Keys[0].m_Check->hide();
        m_Keys[1].m_Stick->createLocator("Lct_Check");
        m_Keys[1].m_Stick->hide();
        m_Keys[1].m_Button->createLocator("Lct_Check");
        m_Keys[1].m_Button->hide();
        m_Keys[1].m_Check->hide();
        m_Keys[2].m_Stick->createLocator("Lct_Check");
        m_Keys[2].m_Stick->hide();
        m_Keys[2].m_Button->createLocator("Lct_Check");
        m_Keys[2].m_Button->hide();
        m_Keys[2].m_Check->hide();
        m_Signals[0].m_Layer->hide();
        m_Signals[1].m_Layer->hide();
        m_Signals[2].m_Layer->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

const UIType* UISignalTiming::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
