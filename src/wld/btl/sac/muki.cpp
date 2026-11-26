// The Muki (Sweet Treat) special move (unit ui/hud_3).

#include "wld/btl/ui/ui_muki.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIMuki* Manager::getUI<UIMuki>() {
    return DynamicCast<UIMuki>(m_UIs[UI_INDEX_MUKI].get());
}

}  // namespace ui

}  // namespace btl
}  // namespace wld
