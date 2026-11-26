// The Bakugame special move (unit ui/hud_3).

#include "wld/btl/ui/ui_bakugame.h"

namespace wld {
namespace btl {
namespace ui {

template <>
UIBakugame* Manager::getUI<UIBakugame>() {
    return DynamicCast<UIBakugame>(m_UIs[UI_INDEX_BAKUGAME].get());
}

}  // namespace ui

}  // namespace btl
}  // namespace wld
