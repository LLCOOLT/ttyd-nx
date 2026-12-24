// The object that holds the UI the battle scripts create (wld::btl::ui::UIScript).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIScript::~UIScript() {}

/** Marks the object as entered. */
void UIScript::entry() {
    m_State = UI_STATE_NONE;
    UIBase::entry();
}

/** Ends the object. */
void UIScript::release() {
    UIBase::release();
}

/** Readies the object. */
void UIScript::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

/** Draws nothing of its own. */
void UIScript::draw() {
    UIBase::draw();
}

/** Shows the object. */
void UIScript::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Visible = true;
}

/** Hides the object. */
void UIScript::hide() {
    m_Visible = false;
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

/** Shows the object and readies it. */
void UIScript::setup() {
    show();
    m_State = UI_STATE_READY;
    m_Ready = true;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIScript::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
