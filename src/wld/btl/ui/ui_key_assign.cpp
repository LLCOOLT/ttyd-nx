// The window that shows the battle's button assignment (unit wld/btl/ui/ui_key_assign, 0x7100826254).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIKeyAssign::~UIKeyAssign() {}

void UIKeyAssign::entry() {
    m_State = KEY_ASSIGN_STATE_NONE;
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
    UIBase::entry();
}

void UIKeyAssign::release() {
    UIBase::release();
    m_Layout = nullptr;
}

void UIKeyAssign::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == KEY_ASSIGN_STATE_END && m_Layout->isAnimeLooped(0)) {
        hide();
        m_State = KEY_ASSIGN_STATE_NONE;
    }
}

void UIKeyAssign::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

void UIKeyAssign::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
}

void UIKeyAssign::setup() {
    if (m_Layout->isReady()) {
        m_Layout->createLocator("Num_Audience");
        m_Layout->hide();
        m_Ready = true;
    }
}

const UIType* UIKeyAssign::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
