// The Deka (Power Lift) special move (unit ui/hud_3).

#include "wld/btl/ui/ui_deka.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIDeka* Manager::getUI<UIDeka>() {
    return DynamicCast<UIDeka>(m_UIs[UI_INDEX_DEKA].get());
}

}  // namespace ui

}  // namespace btl
}  // namespace wld
