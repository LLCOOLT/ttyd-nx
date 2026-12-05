// The button the audience attack shows (unit wld/btl/ui/ui_audience_attack, 0x710086b8c8).

#include <string.h>

#include "snd/fnd/crc32.h"
#include "snd/snd.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui.h"
#include "wld/fld/data/item_data.h"
#include "wld/fld/item/data.h"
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
    AudienceWork* audience = g_BattleWork->m_Audience;
    bool found = false;
    math::Vec3 memberPos(0.0f, 0.0f, 0.0f);
    bool bad = false;
    for (s32 i = 0; i < AUDIENCE_MAX; i++) {
        const AudienceMember& member = audience->m_Members[i];
        if ((member.m_Flags & 0x103) != 1 || member.m_ItemOnIndex == -1) {
            continue;
        }
        const AudienceItem& item = audience->m_Items[member.m_ItemOnIndex];
        if ((item.m_Seq >= 5 && item.m_Seq != 7) || !(item.m_Flags & 2)) {
            continue;
        }
        audience->m_AttackAudienceNo = i;
        audience->m_AttackAudienceX = member.m_Position.get_x();
        audience->m_AttackAudienceY = member.m_Position.get_y();
        audience->m_AttackAudienceZ = member.m_Position.get_z() + 3.0f;
        memberPos = member.m_Position;
        found = true;

        const fld::item::ItemData* itemData = fld::data::GetItemData(item.m_ItemNo);
        if (itemData != nullptr && itemData->kind == 12) {
            bad = true;
        }
        break;
    }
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
        if (bad) {
            snd::se::Play("", "SE_BTL_SYS_Caution_Throw_Bad", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            snd::se::Play("", "SE_BTL_SYS_Caution_Throw_Good", snd::Fade(0.0f), 0.0f, 1.0f);
        }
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
