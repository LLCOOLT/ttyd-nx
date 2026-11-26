// The ring of commands (unit wld/btl/ui/ui_ring_command, 0x71007cb49c).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIRingCommand::~UIRingCommand() {}

const UIType* UIRingCommand::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
