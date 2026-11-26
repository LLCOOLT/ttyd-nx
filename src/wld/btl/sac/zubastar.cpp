// The Zubastar special move (unit ui/hud_3).

#include "wld/btl/ui/ui_zubastar.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIZubastar* Manager::getUI<UIZubastar>() {
    return DynamicCast<UIZubastar>(m_UIs[UI_INDEX_ZUBASTAR].get());
}

}  // namespace ui

}  // namespace btl
}  // namespace wld
