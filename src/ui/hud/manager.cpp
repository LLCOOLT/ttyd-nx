// The HUD manager's unit (0x71006a1c94 onward, inside the code the unit list calls
// wld/btl/ui/ui_layer): the base of the HUD items. The manager itself is not decompiled yet.

#include "ui/hud/item.h"

namespace ui {
namespace hud {

bool Item::isBusy() { return false; }

void Item::draw() {}

Item::~Item() {}

bool Item::prepare() { return true; }

}  // namespace hud
}  // namespace ui
