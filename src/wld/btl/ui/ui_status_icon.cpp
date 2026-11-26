// The balloons of the units' statuses (unit wld/btl/ui/ui_status_icon, 0x710078aed4).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIStatusIcon::~UIStatusIcon() {}

void UIStatusIcon::release() {
    UIBase::release();
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        m_Balloons[i].m_Layer = nullptr;
    }
}

void UIStatusIcon::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

void UIStatusIcon::show() {}

void UIStatusIcon::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < STATUS_ICON_BALLOON_MAX; i++) {
        m_Balloons[i].m_Layer->hide();
    }
}

const UIType* UIStatusIcon::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
