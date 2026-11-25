// The display of Sweet Treat (unit wld/btl/ui/ui_muki, 0x710082afb4).

#include "wld/btl/ui/ui_muki.h"

namespace wld {
namespace btl {
namespace ui {

UIMuki::~UIMuki() {}

void UIMuki::entry() {
    if (isEntried()) {
        return;
    }
    m_State = MUKI_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill4_Layout");
    m_Panels[0] = new UILayer(m_Manager);
    addChild(m_Panels[0]);
    m_Panels[0]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[1] = new UILayer(m_Manager);
    addChild(m_Panels[1]);
    m_Panels[1]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[2] = new UILayer(m_Manager);
    addChild(m_Panels[2]);
    m_Panels[2]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[3] = new UILayer(m_Manager);
    addChild(m_Panels[3]);
    m_Panels[3]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[4] = new UILayer(m_Manager);
    addChild(m_Panels[4]);
    m_Panels[4]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[5] = new UILayer(m_Manager);
    addChild(m_Panels[5]);
    m_Panels[5]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[6] = new UILayer(m_Manager);
    addChild(m_Panels[6]);
    m_Panels[6]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[7] = new UILayer(m_Manager);
    addChild(m_Panels[7]);
    m_Panels[7]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[8] = new UILayer(m_Manager);
    addChild(m_Panels[8]);
    m_Panels[8]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Cursor = new UILayer(m_Manager);
    addChild(m_Cursor);
    m_Cursor->load("cursor", "ui/battle", "AC_SpSkill4_Cursor");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    UIBase::entry();
}

void UIMuki::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIMuki::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == MUKI_STATE_CLOSING && m_Base->isAnimeLooped(1) && m_Base->isAnimeLooped(2)) {
        hide();
        m_State = MUKI_STATE_CLOSED;
        if (isDeleteRequested()) {
            release();
        }
    }
}

void UIMuki::show() {}

void UIMuki::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Panels[0]->hide();
    m_Panels[1]->hide();
    m_Panels[2]->hide();
    m_Panels[3]->hide();
    m_Panels[4]->hide();
    m_Panels[5]->hide();
    m_Panels[6]->hide();
    m_Panels[7]->hide();
    m_Panels[8]->hide();
    m_Cursor->hide();
    m_Button->hide();
}

void UIMuki::setup() {
    if (m_Base->isReady() && m_Panels[0]->isReady() && m_Panels[1]->isReady() && m_Panels[2]->isReady() && m_Panels[3]->isReady() && m_Panels[4]->isReady() && m_Panels[5]->isReady() && m_Panels[6]->isReady() && m_Panels[7]->isReady() && m_Panels[8]->isReady() && m_Cursor->isReady() && m_Button->isReady()) {
        m_Base->createLocator("Lct_TargetPoint_1");
        m_Base->createLocator("Lct_TargetPoint_2");
        m_Base->createLocator("Lct_TargetPoint_3");
        m_Base->createLocator("Lct_TargetPoint_4");
        m_Base->createLocator("Lct_TargetPoint_5");
        m_Base->createLocator("Lct_TargetPoint_6");
        m_Base->createLocator("Lct_TargetPoint_7");
        m_Base->createLocator("Lct_TargetPoint_8");
        m_Base->createLocator("Lct_TargetPoint_9");
        m_Base->createLocator("Lct_Key");
        m_Base->hide();
        m_Panels[0]->hide();
        m_Panels[1]->hide();
        m_Panels[2]->hide();
        m_Panels[3]->hide();
        m_Panels[4]->hide();
        m_Panels[5]->hide();
        m_Panels[6]->hide();
        m_Panels[7]->hide();
        m_Panels[8]->hide();
        m_Cursor->hide();
        m_Button->hide();
        m_Ready = true;
    }
}

const UIType* UIMuki::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
