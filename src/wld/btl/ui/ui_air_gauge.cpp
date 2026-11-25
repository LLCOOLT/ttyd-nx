// The gauge display of an action command that mashes a button (unit wld/btl/ui/ui_air_gauge, 0x7100810f5c).

#include "wld/btl/ui/ui_air_gauge.h"

#include "snd/fade.h"
#include "snd/snd.h"

namespace wld {
namespace btl {
namespace ui {

UIAirGauge::~UIAirGauge() {}

void UIAirGauge::entry() {
    if (isEntried()) {
        return;
    }
    m_State = AIR_GAUGE_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_Gauge_Meter");
    m_Key = new UILayer(m_Manager);
    addChild(m_Key);
    m_Key->load("key", "ui/battle", "AC_Parts_Key");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

void UIAirGauge::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIAirGauge::show() {}

void UIAirGauge::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Key->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

void UIAirGauge::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Key->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Gauge->createLocator("Lct_Key");
        m_Gauge->createLocator("Lct_Mash");
        m_Gauge->createLocator("Point_Meter1");
        m_Gauge->createLocator("Step1");
        m_Gauge->enableLocator("Step1");
        m_Key->createLocator("Lct_Check");
        m_Base->hide();
        m_Gauge->hide();
        m_Key->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

const UIType* UIAirGauge::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
