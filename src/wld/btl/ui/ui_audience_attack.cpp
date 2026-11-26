// The button the audience attack shows (unit wld/btl/ui/ui_audience_attack, 0x710086b8c8).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIAudienceAttack::~UIAudienceAttack() {}

void UIAudienceAttack::entry() {
    m_State = 0;
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("attackButton", "ui/battle", "Action_XY");
    UIBase::entry();
}

void UIAudienceAttack::release() {
    UIBase::release();
}

void UIAudienceAttack::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

void UIAudienceAttack::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Button->hide();
}

void UIAudienceAttack::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Button->hide();
    m_Button->deleteAnime(0);
}

void UIAudienceAttack::setup() {
    if (m_Button->isReady()) {
        m_Button->hide();
        m_Ready = true;
    }
}

const UIType* UIAudienceAttack::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
