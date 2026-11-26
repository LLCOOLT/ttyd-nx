// The display of the special move whose layouts are AC_SpSkill7 (unit wld/btl/ui/ui_suki, 0x710082ea08).

#include "wld/btl/ui/ui_suki.h"

namespace wld {
namespace btl {
namespace ui {

UISuki::~UISuki() {}

void UISuki::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SUKI_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("AC_Layout", "ui/battle", "AC_Layout");
    m_Plates[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Plates[0].m_Layer);
    m_Plates[0].m_Layer->load("plate", "ui/battle", "AC_Input_Key");
    m_Plates[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Plates[1].m_Layer);
    m_Plates[1].m_Layer->load("plate", "ui/battle", "AC_Input_Key");
    for (s32 i = 0; i < SUKI_KEY_MAX; i++) {
        m_Keys[i].m_Button = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Button);
        m_Keys[i].m_Button->load("button", "ui/battle", "AC_Parts_Key");
        m_Keys[i].m_Check = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Check);
        m_Keys[i].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    }
    UIBase::entry();
}

void UISuki::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UISuki::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

void UISuki::show() {}

void UISuki::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plates[0].m_Layer->hide();
    m_Plates[1].m_Layer->hide();
    for (s32 i = 0; i < SUKI_KEY_MAX; i++) {
        m_Keys[i].m_Button->hide();
        m_Keys[i].m_Check->hide();
    }
}

void UISuki::setup() {
    if (!m_Base->isReady() || !m_Plates[0].m_Layer->isReady() || !m_Plates[1].m_Layer->isReady()) {
        return;
    }
    for (s32 i = 0; i < SUKI_KEY_MAX; i++) {
        if (!m_Keys[i].m_Button->isReady() || !m_Keys[i].m_Check->isReady()) {
            return;
        }
    }
    m_Base->createLocator("Lct_SpSkill7_In");
    m_Base->createLocator("Lct_SpSkill7_Out");
    m_Base->hide();
    for (s32 i = 0; i < SUKI_PLATE_LOCATOR_COUNT; i++) {
        m_Plates[0].m_Layer->createLocator("Lct_Key_1");
    }
    m_Plates[0].m_Layer->hide();
    for (s32 i = 0; i < SUKI_PLATE_LOCATOR_COUNT; i++) {
        m_Plates[1].m_Layer->createLocator("Lct_Key_2");
    }
    m_Plates[1].m_Layer->hide();
    for (s32 i = 0; i < SUKI_KEY_MAX; i++) {
        m_Keys[i].m_Button->createLocator("Lct_Check");
        m_Keys[i].m_Button->hide();
        m_Keys[i].m_Check->hide();
    }
    m_Ready = true;
}

const UIType* UISuki::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
