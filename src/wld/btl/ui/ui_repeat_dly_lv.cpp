// The gauge display of the action commands that mash a button or the stick by levels (unit wld/btl/ui/ui_repeat_dly_lv, 0x710080d8d8).

#include "wld/btl/ui/ui_repeat_dly_lv.h"

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ui/sound.h"

namespace wld {
namespace btl {
namespace ui {

UIRepeatDlyLv::~UIRepeatDlyLv() {}

void UIRepeatDlyLv::entry() {
    if (isEntried()) {
        return;
    }
    m_State = REPEAT_DLY_LV_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_Gauge_Meter");
    m_Key = new UILayer(m_Manager);
    addChild(m_Key);
    m_Key->load("key", "ui/battle", "AC_Parts_Key");
    m_Key2 = new UILayer(m_Manager);
    addChild(m_Key2);
    m_Key2->load("key2", "ui/battle", "AC_Parts_Key");
    m_Mash = new UILayer(m_Manager);
    addChild(m_Mash);
    m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Star = new UILayer(m_Manager);
    addChild(m_Star);
    m_Star->load("star", "ui/battle", "AC_Parts_Redstar");
    UIBase::entry();
}

void UIRepeatDlyLv::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIRepeatDlyLv::show() {}

void UIRepeatDlyLv::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Key->hide();
    m_Mash->hide();
    m_Stick->hide();
    m_Check->hide();
    m_Star->hide();
    if (m_Sounds[0].isValid()) {
        se::Stop(m_Sounds[0], snd::Fade(0.0f));
    }
    if (m_Sounds[1].isValid()) {
        se::Stop(m_Sounds[1], snd::Fade(0.0f));
    }
    if (m_Sounds[2].isValid()) {
        se::Stop(m_Sounds[2], snd::Fade(0.0f));
    }
    if (m_Sounds[3].isValid()) {
        se::Stop(m_Sounds[3], snd::Fade(0.0f));
    }
}

void UIRepeatDlyLv::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Key->isReady() && m_Key2->isReady() && m_Mash->isReady() && m_Stick->isReady() && m_Check->isReady() && m_Star->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Gauge->createLocator("Lct_Key");
        m_Gauge->createLocator("Lct_Key_L");
        m_Gauge->createLocator("Lct_Key_R");
        m_Gauge->createLocator("Lct_Key_A");
        m_Gauge->createLocator("Lct_Key_B");
        m_Gauge->createLocator("Lct_Mash");
        m_Gauge->createLocator("Lct_Stick");
        m_Gauge->createLocator("Point_Meter1");
        m_Gauge->createLocator("Step1");
        m_Gauge->createLocator("Lct_Redstar");
        m_Gauge->enableLocator("Step1");
        m_Key->createLocator("Lct_Check");
        m_Key2->createLocator("Lct_Check");
        m_Stick->createLocator("Lct_Check");
        m_Base->hide();
        m_Gauge->hide();
        m_Key->hide();
        m_Key2->hide();
        m_Stick->hide();
        m_Mash->hide();
        m_Check->hide();
        m_Star->hide();
        m_Ready = true;
    }
}

const UIType* UIRepeatDlyLv::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
