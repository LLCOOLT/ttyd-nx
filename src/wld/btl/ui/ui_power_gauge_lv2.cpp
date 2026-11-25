// The gauge display of an action command that mashes a button to a star (unit wld/btl/ui/ui_power_gauge_lv2, 0x710081914c).

#include "wld/btl/ui/ui_power_gauge_lv2.h"

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ui/sound.h"

namespace wld {
namespace btl {
namespace ui {

UIPowerGaugeLv2::~UIPowerGaugeLv2() {}

void UIPowerGaugeLv2::entry() {
    if (isEntried()) {
        return;
    }
    m_State = POWER_GAUGE_LV2_STATE_NONE;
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
    m_Star = new UILayer(m_Manager);
    addChild(m_Star);
    m_Star->load("star", "ui/battle", "AC_Parts_Redstar");
    UIBase::entry();
}

void UIPowerGaugeLv2::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIPowerGaugeLv2::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == POWER_GAUGE_LV2_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_State = POWER_GAUGE_LV2_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

void UIPowerGaugeLv2::show() {}

void UIPowerGaugeLv2::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Key->hide();
    m_Check->hide();
    m_Star->hide();
    if (m_Sound.isValid()) {
        se::Stop(m_Sound, snd::Fade(0.0f));
    }
    if (m_MaxSound.isValid()) {
        se::Stop(m_MaxSound, snd::Fade(0.0f));
    }
}

void UIPowerGaugeLv2::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Key->isReady() && m_Check->isReady() && m_Star->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Gauge->createLocator("Lct_Key");
        m_Gauge->createLocator("Point_Meter1");
        m_Gauge->createLocator("Step1");
        m_Gauge->createLocator("Lct_Redstar");
        m_Gauge->enableLocator("Step1");
        m_Key->createLocator("Lct_Check");
        m_Base->hide();
        m_Gauge->hide();
        m_Key->hide();
        m_Check->hide();
        m_Star->hide();
        m_Ready = true;
    }
}

const UIType* UIPowerGaugeLv2::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
