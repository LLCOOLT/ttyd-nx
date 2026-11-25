// The gauge display of an action command that holds a button (unit wld/btl/ui/ui_power_gauge, 0x71008156b0).

#include "wld/btl/ui/ui_power_gauge.h"

#include "snd/fade.h"
#include "snd/snd.h"

namespace wld {
namespace btl {
namespace ui {

UIPowerGauge::~UIPowerGauge() {}

void UIPowerGauge::entry() {
    if (isEntried()) {
        return;
    }
    m_State = POWER_GAUGE_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Plate = new UILayer(m_Manager);
    addChild(m_Plate);
    m_Plate->load("plate", "ui/battle", "AC_Gauge_Longpush");
    m_Plate2 = new UILayer(m_Manager);
    addChild(m_Plate2);
    m_Plate2->load("plate", "ui/battle", "AC_TYUR2");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Button2 = new UILayer(m_Manager);
    addChild(m_Button2);
    m_Button2->load("button", "ui/battle", "AC_Parts_Key");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

void UIPowerGauge::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIPowerGauge::show() {}

void UIPowerGauge::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plate->hide();
    m_Plate2->hide();
    m_Button->hide();
    m_Button2->hide();
    m_Check->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

void UIPowerGauge::setup() {
    if (m_Base->isReady() && m_Plate->isReady() && m_Plate2->isReady() && m_Button->isReady() && m_Button2->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Base->createLocator("Lct_TYUR2");
        m_Base->hide();
        m_Plate->createLocator("Lct_Input");
        m_Plate->createLocator("Redstar");
        m_Plate->hide();
        m_Plate2->createLocator("Lct_Key");
        m_Plate2->hide();
        m_Button->hide();
        m_Button2->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

const UIType* UIPowerGauge::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
