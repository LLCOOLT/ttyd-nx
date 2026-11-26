// The names of the units (unit wld/btl/ui/ui_enemy_name, 0x71007d5374).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIEnemyName::~UIEnemyName() {}

const UIType* UIEnemyName::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
