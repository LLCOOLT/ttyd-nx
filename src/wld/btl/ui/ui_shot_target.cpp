// The aiming display of Koops's and Bobbery's shots (unit wld/btl/ui/ui_shot_target, 0x710080c810).

#include "wld/btl/ui/ui_shot_target.h"

#include "snd/fade.h"
#include "snd/snd.h"

namespace wld {
namespace btl {
namespace ui {

UIShotTarget::~UIShotTarget() {}

void UIShotTarget::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SHOT_TARGET_STATE_NONE;
    m_Aim = new UILayer(m_Manager);
    addChild(m_Aim);
    m_Aim->load("aim", "ui/battle", "AC_CLDA1_Cursor");
    m_Target = new UILayer(m_Manager);
    addChild(m_Target);
    m_Target->load("target", "ui/battle", "AC_CLDA1_Aimicon");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill5_Layout");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    UIBase::entry();
}

void UIShotTarget::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIShotTarget::show() {}

void UIShotTarget::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Aim->hide();
    m_Target->hide();
    m_Check->hide();
    m_Base->hide();
    m_Stick->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

void UIShotTarget::setup() {
    if (m_Aim->isReady() && m_Target->isReady() && m_Check->isReady() && m_Base->isReady() && m_Stick->isReady()) {
        m_Aim->createLocator("Export");
        m_Base->createLocator("Lct_Stick");
        m_Aim->hide();
        m_Target->hide();
        m_Check->hide();
        m_Base->hide();
        m_Stick->hide();
        m_Ready = true;
    }
}

const UIType* UIShotTarget::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
