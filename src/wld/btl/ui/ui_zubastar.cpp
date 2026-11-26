// The display of Showstopper (unit wld/btl/ui/ui_zubastar, 0x71008304b8).

#include "wld/btl/ui/ui_zubastar.h"

#include <algorithm>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"

namespace wld {
namespace btl {
namespace ui {

UIZubastar::~UIZubastar() {}

void UIZubastar::entry() {
    if (isEntried()) {
        return;
    }
    m_State = ZUBASTAR_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("AC_Layout", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_Gauge_Meter");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Mash = new UILayer(m_Manager);
    addChild(m_Mash);
    m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Lines[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[0].m_Layer);
    m_Lines[0].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[1].m_Layer);
    m_Lines[1].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[2].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[2].m_Layer);
    m_Lines[2].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[3].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[3].m_Layer);
    m_Lines[3].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[4].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[4].m_Layer);
    m_Lines[4].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[5].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[5].m_Layer);
    m_Lines[5].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[6].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[6].m_Layer);
    m_Lines[6].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[7].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[7].m_Layer);
    m_Lines[7].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[8].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[8].m_Layer);
    m_Lines[8].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[9].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[9].m_Layer);
    m_Lines[9].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[10].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[10].m_Layer);
    m_Lines[10].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[11].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[11].m_Layer);
    m_Lines[11].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[12].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[12].m_Layer);
    m_Lines[12].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[13].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[13].m_Layer);
    m_Lines[13].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[14].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[14].m_Layer);
    m_Lines[14].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[15].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[15].m_Layer);
    m_Lines[15].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    UIBase::entry();
}

void UIZubastar::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIZubastar::updatePress() {
    m_PressTimer = std::max(m_PressTimer - pouch::g_PouchData->fieldTimeStep, 0.0f);
    if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
        m_PressTimer = 12.0f;
    }
}

void UIZubastar::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == ZUBASTAR_STATE_SHOWN) {
        updatePress();
    } else if (m_State == ZUBASTAR_STATE_END) {
        updatePress();
    }
}

void UIZubastar::show() {}

void UIZubastar::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Button->hide();
    m_Lines[0].m_Layer->hide();
    m_Lines[1].m_Layer->hide();
    m_Lines[2].m_Layer->hide();
    m_Lines[3].m_Layer->hide();
    m_Lines[4].m_Layer->hide();
    m_Lines[5].m_Layer->hide();
    m_Lines[6].m_Layer->hide();
    m_Lines[7].m_Layer->hide();
    m_Lines[8].m_Layer->hide();
    m_Lines[9].m_Layer->hide();
    m_Lines[10].m_Layer->hide();
    m_Lines[11].m_Layer->hide();
    m_Lines[12].m_Layer->hide();
    m_Lines[13].m_Layer->hide();
    m_Lines[14].m_Layer->hide();
    m_Lines[15].m_Layer->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

void UIZubastar::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Button->isReady() && m_Mash->isReady() && m_Lines[0].m_Layer->isReady() && m_Lines[1].m_Layer->isReady() && m_Lines[2].m_Layer->isReady() && m_Lines[3].m_Layer->isReady() && m_Lines[4].m_Layer->isReady() && m_Lines[5].m_Layer->isReady() && m_Lines[6].m_Layer->isReady() && m_Lines[7].m_Layer->isReady() && m_Lines[8].m_Layer->isReady() && m_Lines[9].m_Layer->isReady() && m_Lines[10].m_Layer->isReady() && m_Lines[11].m_Layer->isReady() && m_Lines[12].m_Layer->isReady() && m_Lines[13].m_Layer->isReady() && m_Lines[14].m_Layer->isReady() && m_Lines[15].m_Layer->isReady()) {
        m_Base->createLocator("Lct_SpSkill8");
        m_Gauge->createLocator("Lct_Key");
        m_Gauge->createLocator("Lct_Mash");
        m_Base->hide();
        m_Gauge->hide();
        m_Button->hide();
        m_Mash->hide();
        for (s32 i = 0; i < 16; i++) {
            m_Lines[i].m_Layer->hide();
            m_Lines[i].m_Active = false;
            m_Lines[i].m_Step = 0;
        }
        m_Ready = true;
    }
}

const UIType* UIZubastar::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
