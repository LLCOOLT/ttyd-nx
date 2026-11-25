// The gauge display of an action command that holds and releases the stick (unit wld/btl/ui/ui_gauge_timing, 0x71007e8b54).

#include "wld/btl/ui/ui_gauge_timing.h"

namespace wld {
namespace btl {
namespace ui {

UIGaugeTiming::~UIGaugeTiming() {}

void UIGaugeTiming::entry() {
    if (isEntried()) {
        return;
    }
    m_State = GAUGE_TIMING_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_NOKT1");
    m_Gauge2 = new UILayer(m_Manager);
    addChild(m_Gauge2);
    m_Gauge2->load("gauge2", "ui/battle", "AC_Gauge_Longpush");
    m_Star = new UILayer(m_Manager);
    addChild(m_Star);
    m_Star->load("star", "ui/battle", "AC_Parts_Redstar");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

void UIGaugeTiming::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIGaugeTiming::show() {}

void UIGaugeTiming::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Gauge2->hide();
    m_Star->hide();
    m_Stick->hide();
}

void UIGaugeTiming::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Gauge2->isReady() && m_Star->isReady() && m_Stick->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Base->hide();
        m_Gauge->createLocator("Lct_Redstar");
        m_Gauge->createLocator("Lct_Stick");
        m_Gauge->hide();
        m_Gauge2->createLocator("Lct_Input");
        m_Gauge2->createLocator("Redstar");
        m_Gauge2->hide();
        m_Star->createLocator("Export");
        m_Star->hide();
        m_Stick->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

const UIType* UIGaugeTiming::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
