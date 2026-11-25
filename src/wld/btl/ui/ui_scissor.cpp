// The display of Art Attack's drawing (unit wld/btl/ui/ui_scissor, 0x710082d838).

#include "wld/btl/ui/ui_scissor.h"

namespace wld {
namespace btl {
namespace ui {

UIScissor::~UIScissor() {}

void UIScissor::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SCISSOR_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill5_Layout");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Cursors[0] = new UILayer(m_Manager);
    addChild(m_Cursors[0]);
    m_Cursors[0]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    m_Cursors[1] = new UILayer(m_Manager);
    addChild(m_Cursors[1]);
    m_Cursors[1]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    m_Cursors[2] = new UILayer(m_Manager);
    addChild(m_Cursors[2]);
    m_Cursors[2]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    m_Cursors[3] = new UILayer(m_Manager);
    addChild(m_Cursors[3]);
    m_Cursors[3]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    m_Cursors[4] = new UILayer(m_Manager);
    addChild(m_Cursors[4]);
    m_Cursors[4]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    UIBase::entry();
}

void UIScissor::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIScissor::show() {}

void UIScissor::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Stick->hide();
    m_Cursors[0]->hide();
    m_Cursors[1]->hide();
    m_Cursors[2]->hide();
    m_Cursors[3]->hide();
    m_Cursors[4]->hide();
}

void UIScissor::setup() {
    if (m_Base->isReady() && m_Stick->isReady() && m_Cursors[0]->isReady() && m_Cursors[1]->isReady() && m_Cursors[2]->isReady() && m_Cursors[3]->isReady() && m_Cursors[4]->isReady()) {
        m_Base->createLocator("Lct_Stick");
        m_Ready = true;
    }
}

const UIType* UIScissor::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
