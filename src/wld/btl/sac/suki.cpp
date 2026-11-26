// The Suki special move (unit ui/hud_3).

#include "wld/btl/ui/ui_suki.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UISuki* Manager::getUI<UISuki>() {
    return DynamicCast<UISuki>(m_UIs[UI_INDEX_SUKI].get());
}

}  // namespace ui

}  // namespace btl
}  // namespace wld
