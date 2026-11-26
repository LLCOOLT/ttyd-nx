// The action command texts (unit wld/btl/ui/uiac, 0x71007fe49c).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIAC::~UIAC() {}

void UIAC::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
}

void UIAC::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

const UIType* UIAC::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
