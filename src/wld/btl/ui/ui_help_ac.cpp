// The explanation window of the action commands (unit wld/btl/ui/ui_help_ac, 0x71007ed4a0).

#include "pouch/pouch.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIHelpAC::~UIHelpAC() {}

void UIHelpAC::entry() {
    m_State = HELP_AC_STATE_NONE;
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
    m_Explain = new UILayer(m_Manager);
    addChild(m_Explain);
    m_Explain->load("Command_Explain", "ui/battle", "Command_Explain");
    UIBase::entry();
}

void UIHelpAC::release() {
    UIBase::release();
    m_Layout = nullptr;
    m_Explain = nullptr;
}

void UIHelpAC::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == HELP_AC_STATE_TIMED) {
        if (m_Timer > 0.0f) {
            m_Timer -= pouch::g_PouchData->fieldTimeStep;
        } else {
            m_Explain->changeAnime("Command_Explain_Out", 0, 0, 0.0f);
            m_State = HELP_AC_STATE_END;
        }
    } else if (m_State == HELP_AC_STATE_END) {
        if (m_Explain->isAnimeLooped(0)) {
            hide();
            m_State = HELP_AC_STATE_NONE;
        }
    }
}

void UIHelpAC::show() {
    UIBase::show();
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
    m_Explain->show();
}

void UIHelpAC::hide() {
    UIBase::hide();
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    m_Explain->hide();
}

void UIHelpAC::setup() {
    if (m_Layout->isReady() && m_Explain->isReady()) {
        m_Layout->createLocator("Lct_Explain");
        m_Layout->createLocator("Num_Audience");
        m_Layout->hide();
        m_Explain->hide();
        m_Ready = true;
    }
}

const UIType* UIHelpAC::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
