// The audience window of the command menu (unit wld/btl/ui/ui_audience, 0x71007dbdf8).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIAudience::~UIAudience() {}

void UIAudience::release() {
    UIBase::release();
    m_Glow = nullptr;
}

void UIAudience::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Glow->show();
}

void UIAudience::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Glow->hide();
}

void UIAudience::setup() {
    if (m_Glow->isReady()) {
        m_Glow->createLocator("Num_Audience");
        m_Glow->hide();
        m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        m_Glow->show();
        m_Glow->changeAnime("Command_Layout_Wdw_Audience_Out", 0, 0, 0.0f);
        m_Glow->changeAnime("Command_Layout_Audience_Glow_Off", 1, 0, 0.0f);
        m_Glow->setAnimeFrame(999.0f, 0);
        m_State = 1;
        m_Ready = true;
    }
}

const UIType* UIAudience::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
