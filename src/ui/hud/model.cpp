// ui::hud::Model, the HUD layouts the ui::model natives drive (RTTI ui::hud::Model; its members
// come before the natives in main, 0x710097fb58 onward).

#include "ui/hud/items.h"

namespace ui {
namespace hud {

void Model::createLocator(const char* node, const char* lctNode) {
    m_Layer.getPartModel(node)->createLocator(lctNode);
}

}  // namespace hud
}  // namespace ui
