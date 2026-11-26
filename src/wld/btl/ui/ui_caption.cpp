// The caption that opens a battle (unit wld/btl/ui/ui_caption, 0x7100800d60).

#include "wld/btl/ui/ui_caption.h"

#include "sys/time/manager.h"

namespace wld {
namespace btl {
namespace ui {

UICaption::~UICaption() {}

void UICaption::entry() {
    if (m_Entried) {
        return;
    }
    m_State = CAPTION_STATE_NONE;
    m_Layer = new UILayer(m_Manager);
    addChild(m_Layer);
    m_Layer->load("encount", "ui/cmn", "Trans_Battle_Firstmove");
    UIBase::entry();
}

void UICaption::release() {
    UIBase::release();
    m_Layer = nullptr;
}

void UICaption::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == CAPTION_STATE_READY) {
        switch (m_Step) {
        case CAPTION_STEP_IN:
            if (m_Layer->isAnimeLooped(1)) {
                m_Layer->changeAnime(m_WaitAnime, 1, 0, 0.0f);
                m_Step = CAPTION_STEP_WAIT;
            }
            break;
        case CAPTION_STEP_WAIT:
            m_Timer -= sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate;
            if (m_Timer <= 0.0f) {
                m_Layer->changeAnime("Trans_Battle_Firstmove_Out", 1, 0, 0.0f);
                m_Step = CAPTION_STEP_OUT;
            }
            break;
        case CAPTION_STEP_OUT:
            if (m_Layer->isAnimeLooped(1)) {
                m_Layer->hide();
                m_Step = CAPTION_STEP_NONE;
            }
            break;
        }
    }
}

void UICaption::draw() {
    if (m_State == CAPTION_STATE_READY &&
        (m_Step == CAPTION_STEP_IN || m_Step == CAPTION_STEP_WAIT || m_Step == CAPTION_STEP_OUT)) {
        m_Layer->setText(m_Text, "Txt_Firstmove", 0x10004, 1.0f);
    }
    UIBase::draw();
}

void UICaption::show() {
    UIBase::show();
}

void UICaption::hide() {
    UIBase::hide();
}

void UICaption::setup() {
    if (m_Layer->isReady()) {
        m_Layer->hide();
        m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
        show();
        m_Ready = true;
        m_State = CAPTION_STATE_READY;
    }
}

const UIType* UICaption::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
