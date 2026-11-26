// The scissor special move (unit ui/hud_3).

#include "wld/btl/ui/ui_scissor.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIScissor* Manager::getUI<UIScissor>() {
    return DynamicCast<UIScissor>(m_UIs[UI_INDEX_SCISSOR].get());
}

}  // namespace ui

}  // namespace btl
}  // namespace wld
