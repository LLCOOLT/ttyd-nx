// The display of the special move whose layouts are AC_SpSkill2 (unit wld/btl/ui/ui_deka, 0x71008268d8).

#include "wld/btl/ui/ui_deka.h"

namespace wld {
namespace btl {
namespace ui {

UIDeka::~UIDeka() {}

void UIDeka::entry() {
    if (isEntried()) {
        return;
    }
    m_State = DEKA_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("AC_Layout", "ui/battle", "AC_Layout");
    m_Plates[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Plates[0].m_Layer);
    m_Plates[0].m_Layer->load("plate", "ui/battle", "AC_SpSkill2");
    m_Plates[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Plates[1].m_Layer);
    m_Plates[1].m_Layer->load("plate", "ui/battle", "AC_SpSkill2");
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        m_Keys[i].m_Base = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Base);
        m_Keys[i].m_Base->load("base", "ui/battle", "AC_SpSkill2_KeyBase");
        m_Keys[i].m_Button = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Button);
        m_Keys[i].m_Button->load("button", "ui/battle", "AC_Parts_Key");
        m_Keys[i].m_Check = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Check);
        m_Keys[i].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    }
    UIBase::entry();
}

void UIDeka::release() {
    if (isEntried()) {
        UIBase::release();
        m_Base = nullptr;
        m_Plates[0].m_Layer = nullptr;
        m_Plates[1].m_Layer = nullptr;
        for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
            m_Keys[i].m_Base = nullptr;
            m_Keys[i].m_Button = nullptr;
            m_Keys[i].m_Check = nullptr;
        }
    }
}

void UIDeka::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

void UIDeka::show() {}

void UIDeka::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plates[0].m_Layer->hide();
    m_Plates[1].m_Layer->hide();
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        m_Keys[i].m_Base->hide();
        m_Keys[i].m_Button->hide();
        m_Keys[i].m_Check->hide();
    }
}

void UIDeka::setup() {
    if (!m_Base->isReady() || !m_Plates[0].m_Layer->isReady() || !m_Plates[1].m_Layer->isReady()) {
        return;
    }
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        if (!m_Keys[i].m_Base->isReady() || !m_Keys[i].m_Button->isReady() || !m_Keys[i].m_Check->isReady()) {
            return;
        }
    }
    m_Base->createLocator("Lct_SpSkill2_In");
    m_Base->createLocator("Lct_SpSkill2_Out");
    m_Base->hide();
    m_Plates[0].m_Layer->createLocator("Lct_KeyBase_Leftmost");
    m_Plates[0].m_Layer->createLocator("Lct_Key_Rightmost");
    m_Plates[0].m_Layer->hide();
    m_Plates[1].m_Layer->createLocator("Lct_KeyBase_Leftmost");
    m_Plates[1].m_Layer->createLocator("Lct_Key_Rightmost");
    m_Plates[1].m_Layer->hide();
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        m_Keys[i].m_Base->createLocator("Lct_Key");
        m_Keys[i].m_Button->createLocator("Lct_Check");
        m_Keys[i].m_Base->hide();
        m_Keys[i].m_Button->hide();
        m_Keys[i].m_Check->hide();
    }
    m_Ready = true;
}

const UIType* UIDeka::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
