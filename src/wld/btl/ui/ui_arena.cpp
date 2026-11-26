// The Glitz Pit's battle UI (unit wld/btl/ui/ui_arena, 0x7100abbac0).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIArena::~UIArena() {}

void UIArena::release() {
    UIBase::release();
}

void UIArena::show() {}

void UIArena::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Window->hide();
    m_Check->hide();
}

void UIArena::setup() {
    if (m_Window->isReady()) {
        m_Window->hide();
        m_Check->hide();
        m_State = 1;
        m_Ready = true;
    }
}

const UIType* UIArena::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
