// The effects of the action commands (unit wld/btl/ui/uiac_effect, 0x710083bb90).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIACEffect::~UIACEffect() {}

void UIACEffect::release() {
    UIBase::release();
    for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
        m_Effects[i].m_Layer = nullptr;
    }
}

void UIACEffect::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
}

void UIACEffect::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

void UIACEffect::setup() {
    for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
        if (!m_Effects[i].m_Layer->isReady()) {
            return;
        }
    }
    for (s32 i = 0; i < AC_EFFECT_MAX; i++) {
        m_Effects[i].m_Layer->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Ready = true;
    m_State = 1;
}

const UIType* UIACEffect::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
