// The battle UI's empty object (unit wld/btl/ui/ui_none, 0x71007cb230).

#include "wld/btl/ui/ui_none.h"

namespace wld {
namespace btl {
namespace ui {

UINone::~UINone() {}

void UINone::entry() {
    UIBase::entry();
}

void UINone::release() {
    UIBase::release();
}

void UINone::update() {
    UIBase::update();
}

void UINone::draw() {
    UIBase::draw();
}

const UIType* UINone::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
