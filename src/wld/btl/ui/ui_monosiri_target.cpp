// The aiming display of Goombella's Tattle (unit wld/btl/ui/ui_monosiri_target, 0x71007e78dc).

#include "wld/btl/ui/ui_monosiri_target.h"

#include "snd/fade.h"
#include "snd/snd.h"

namespace wld {
namespace btl {
namespace ui {

UIMonosiriTarget::~UIMonosiriTarget() {}

void UIMonosiriTarget::entry() {
    if (isEntried()) {
        return;
    }
    m_State = MONOSIRI_TARGET_STATE_NONE;
    m_Aim = new UILayer(m_Manager);
    addChild(m_Aim);
    m_Aim->load("aim", "ui/battle", "AC_KURS2_Aimicon");
    m_Point = new UILayer(m_Manager);
    addChild(m_Point);
    m_Point->load("point", "ui/battle", "AC_KURS2_Cursor");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_ButtonBase = new UILayer(m_Manager);
    addChild(m_ButtonBase);
    m_ButtonBase->load("buttonBase", "ui/battle", "AC_Key_Base");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    UIBase::entry();
}

void UIMonosiriTarget::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIMonosiriTarget::show() {}

void UIMonosiriTarget::hide() {
    m_Button->hide();
    m_ButtonBase->hide();
    m_Aim->hide();
    m_Point->hide();
    m_Check->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

void UIMonosiriTarget::setup() {
    if (m_Button->isReady() && m_ButtonBase->isReady() && m_Aim->isReady() && m_Point->isReady() && m_Check->isReady()) {
        m_Aim->createLocator("Lct_Key");
        m_ButtonBase->createLocator("Lct_Key");
        m_Button->hide();
        m_ButtonBase->hide();
        m_Aim->hide();
        m_Point->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

const UIType* UIMonosiriTarget::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
