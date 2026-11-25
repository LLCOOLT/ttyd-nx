// The display of an action command that presses buttons in time with a gauge (unit wld/btl/ui/ui_gauge_timing2, 0x710081ad84).

#include "wld/btl/ui/ui_gauge_timing2.h"

#include "snd/fade.h"
#include "snd/snd.h"

namespace wld {
namespace btl {
namespace ui {

UIGaugeTiming2::~UIGaugeTiming2() {}

void UIGaugeTiming2::entry() {
    if (isEntried()) {
        return;
    }
    m_State = GAUGE_TIMING2_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_YOSB3");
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
    UIBase::entry();
}

void UIGaugeTiming2::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIGaugeTiming2::show() {}

void UIGaugeTiming2::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Keys[0].m_Button->hide();
    m_Keys[0].m_Check->hide();
    m_Keys[1].m_Button->hide();
    m_Keys[1].m_Check->hide();
    m_Keys[2].m_Button->hide();
    m_Keys[2].m_Check->hide();
    m_Keys[3].m_Button->hide();
    m_Keys[3].m_Check->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

void UIGaugeTiming2::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Keys[0].m_Button->isReady() && m_Keys[0].m_Check->isReady() && m_Keys[1].m_Button->isReady() && m_Keys[1].m_Check->isReady() && m_Keys[2].m_Button->isReady() && m_Keys[2].m_Check->isReady() && m_Keys[3].m_Button->isReady() && m_Keys[3].m_Check->isReady()) {
        m_Base->createLocator("Lct_YOSB3");
        m_Base->hide();
        m_Gauge->createLocator("Lct_Key_1");
        m_Gauge->createLocator("Lct_Key_2");
        m_Gauge->createLocator("Lct_Key_3");
        m_Gauge->createLocator("Lct_Key_Rightmost");
        m_Gauge->hide();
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
        m_Ready = true;
    }
}

const UIType* UIGaugeTiming2::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
