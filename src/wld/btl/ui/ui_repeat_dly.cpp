// The display of an action command that mashes a button to escape (unit wld/btl/ui/ui_repeat_dly, 0x71007eb540).

#include "wld/btl/ui/ui_repeat_dly.h"

#include "snd/fade.h"
#include "snd/snd.h"

namespace wld {
namespace btl {
namespace ui {

UIRepeatDly::~UIRepeatDly() {}

void UIRepeatDly::entry() {
    if (isEntried()) {
        return;
    }
    m_State = REPEAT_DLY_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Escape = new UILayer(m_Manager);
    addChild(m_Escape);
    m_Escape->load("escape", "ui/battle", "AC_Escape");
    m_Escape2 = new UILayer(m_Manager);
    addChild(m_Escape2);
    m_Escape2->load("escape", "ui/battle", "AC_KURS4");
    m_Key = new UILayer(m_Manager);
    addChild(m_Key);
    m_Key->load("key", "ui/battle", "AC_Parts_Key");
    m_Mash = new UILayer(m_Manager);
    addChild(m_Mash);
    m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Key2 = new UILayer(m_Manager);
    addChild(m_Key2);
    m_Key2->load("key", "ui/battle", "AC_Parts_Key");
    m_Mash2 = new UILayer(m_Manager);
    addChild(m_Mash2);
    m_Mash2->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

void UIRepeatDly::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIRepeatDly::show() {}

void UIRepeatDly::hide() {
    m_Base->hide();
    m_Escape->hide();
    m_Escape2->hide();
    m_Key->hide();
    m_Mash->hide();
    m_Key2->hide();
    m_Mash2->hide();
    m_Check->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

void UIRepeatDly::setup() {
    if (m_Base->isReady() && m_Escape->isReady() && m_Escape2->isReady() && m_Key->isReady() && m_Mash->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Escape->createLocator("Lct_Key");
        m_Escape->createLocator("Lct_Mash");
        m_Escape2->createLocator("Lct_Key1");
        m_Escape2->createLocator("Lct_Key2");
        m_Escape2->createLocator("Lct_Mash1");
        m_Escape2->createLocator("Lct_Mash2");
        m_Escape2->createLocator("OK_Point");
        m_Base->hide();
        m_Escape->hide();
        m_Escape2->hide();
        m_Key->hide();
        m_Mash->hide();
        m_Key2->hide();
        m_Mash2->hide();
        m_Ready = true;
    }
}

const UIType* UIRepeatDly::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
