// The display of the timed press on a swinging gauge (unit wld/btl/ui/ui_pendulum_crane_timing, 0x7100818240).

#include "wld/btl/ui/ui_pendulum_crane_timing.h"

namespace wld {
namespace btl {
namespace ui {

UIPendulumCraneTiming::~UIPendulumCraneTiming() {}

void UIPendulumCraneTiming::entry() {
    if (isEntried()) {
        return;
    }
    m_State = PENDULUM_CRANE_TIMING_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_NOKT3");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

void UIPendulumCraneTiming::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIPendulumCraneTiming::show() {}

void UIPendulumCraneTiming::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Button->hide();
    m_Check->hide();
}

void UIPendulumCraneTiming::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Button->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_NOKT3_Front");
        m_Base->createLocator("Lct_NOKT3_Back");
        m_Gauge->createLocator("Lct_Key");
        m_Button->createLocator("Lct_Check");
        m_Base->hide();
        m_Gauge->hide();
        m_Button->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

const UIType* UIPendulumCraneTiming::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
