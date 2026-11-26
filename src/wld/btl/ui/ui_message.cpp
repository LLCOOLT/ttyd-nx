// The battle's message windows (unit wld/btl/ui/ui_message, 0x7100789440).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIMessage::~UIMessage() {}

void UIMessage::release() {
    UIBase::release();
    m_Layout = nullptr;
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        m_Explains[i].m_State = 0;
        m_Explains[i].m_Layer = nullptr;
    }
}

void UIMessage::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

void UIMessage::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    for (s32 i = 0; i < MESSAGE_EXPLAIN_MAX; i++) {
        m_Explains[i].m_Layer->hide();
        m_Explains[i].m_State = 0;
    }
}

const UIType* UIMessage::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
