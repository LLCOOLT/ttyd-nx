// The button the audience attack shows (unit wld/btl/ui/ui_audience_attack, 0x710086b8c8).

#include <string.h>

#include "snd/snd.h"
#include "wld/btl/ui/ui.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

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

// Shows the button over the first audience member about to throw something, and sounds the
// caution as the button appears: "Bad" when the thrown item is of kind 12, else "Good".
// 0x710086bb8c
void UIAudienceAttack::draw() {
    UIBase::draw();
    if (m_State != 1) {
        return;
    }
    // TODO: the search of 0x710086bb8c over the 200 audience members of the battle's audience
    // work (wld::btl's work at 0x2570, members of 0xd0 bytes from 0x450): the first member whose
    // flags & 0x103 are 1, whose unit kind (the unit table at 0x29b50, 0xe0 bytes each) is below 5
    // or 7, and whose unit has bit 1 of its flags. Its index and position (y + 3) are written to
    // the work at 0x2f648, and the thrown item's data (looked up by name and CRC in the item
    // data) gives `bad`. None of these are declared yet.
    bool found = false;
    math::Vec3 memberPos(0.0f, 0.0f, 0.0f);
    bool bad = false;
    if (!found) {
        m_Button->hide();
        return;
    }
    math::Vec3 at = math::Vec3(memberPos.get_x(), memberPos.get_y() + 60.0f, memberPos.get_z() + 3.0f) * g_DispScale;
    math::Vec3 screen;
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, at)) {
        pos = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    m_Button->m_Position = pos;
    if (strcmp(m_Button->getAnimeName(0), "Action_XY_Xin") != 0) {
        snd::se::Play("", bad ? "SE_BTL_SYS_Caution_Throw_Bad" : "SE_BTL_SYS_Caution_Throw_Good", snd::Fade(0.0f),
                      0.0f, 1.0f);
        m_Button->changeAnime("Action_XY_Xon", 1, 0, 0.0f);
    }
    m_Button->changeAnime("Action_XY_Xin", 0, 0, 0.0f);
    m_Button->show();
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
