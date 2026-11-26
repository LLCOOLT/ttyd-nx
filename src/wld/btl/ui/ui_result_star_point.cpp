// The star points shown at the battle's end (unit wld/btl/ui/ui_result_star_point, 0x71007dde28).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIResultStarPoint::~UIResultStarPoint() {}

void UIResultStarPoint::release() {
    UIBase::release();
    m_Layout = nullptr;
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = nullptr;
    }
}

void UIResultStarPoint::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

void UIResultStarPoint::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    for (s32 i = 0; i < RESULT_STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer->hide();
    }
    m_Hidden = 1;
}

const UIType* UIResultStarPoint::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
