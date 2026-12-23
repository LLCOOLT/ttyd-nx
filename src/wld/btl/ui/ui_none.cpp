// The battle UI's empty object (unit wld/btl/ui/ui_none, 0x71007cb230).

#include "wld/btl/ui/ui_none.h"

namespace wld {
namespace btl {
namespace ui {

UINone::~UINone() {}

// Marks the object as entered; it shows nothing.
void UINone::entry() {
    UIBase::entry();
}

// Ends the object.
void UINone::release() {
    UIBase::release();
}

// Does nothing of its own.
void UINone::update() {
    UIBase::update();
}

// Draws nothing of its own.
void UINone::draw() {
    UIBase::draw();
}

const UIType* UINone::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
