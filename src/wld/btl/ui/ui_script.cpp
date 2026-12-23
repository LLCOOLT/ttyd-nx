// The object that holds the UI the battle scripts create (wld::btl::ui::UIScript).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

// 0x7100869064
UIScript::~UIScript() {}

// Marks the object as entered.
// 0x71008690ac
void UIScript::entry() {
    m_State = 0;
    UIBase::entry();
}

// Ends the object.
// 0x71008690c8
void UIScript::release() {
    UIBase::release();
}

// Readies the object.
// 0x7100869170
void UIScript::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

// Draws nothing of its own.
// 0x71008691b0
void UIScript::draw() {
    UIBase::draw();
}

// Shows the object.
// 0x7100869278
void UIScript::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Visible = true;
}

// Hides the object.
// 0x7100869288
void UIScript::hide() {
    m_Visible = false;
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

// 0x710086929c
void UIScript::setup() {
    show();
    m_State = 1;
    m_Ready = true;
}

// 0x71008692d0
const UIType* UIScript::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
