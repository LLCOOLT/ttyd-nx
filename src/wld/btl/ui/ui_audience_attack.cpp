// The button the audience attack shows (unit wld/btl/ui/ui_audience_attack, 0x710086b8c8).

#include <string.h>

#include "fake.h"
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

// Plays the sound of the throw's warning.
static inline void PlayThrowSe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

// The screen position of the point above `pos`, where the button is shown.
static inline bool ProjectAbove(math::Vec3* screen, const math::Vec3& pos) {
    return g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(
        screen, math::Vec3(pos.get_x(), pos.get_y() + 60.0f, pos.get_z() + 3.0f) * g_DispScale);
}

// Shows the button over the first audience member about to throw something, and sounds the
// caution as the button appears: "Bad" when item 0 (see below) is of kind 12, else "Good".
// 0x710086bb8c
// FAKE: disable_tail_calls keeps hide() as a blr so show() shares its epilogue (ConsumeItem precedent).
__attribute__((disable_tail_calls)) void UIAudienceAttack::draw() {
    UIBase::draw();
    if (m_State != 1) {
        return;
    }
    AudienceWork* audience = g_BattleWork->m_Audience;
    bool found = false;
    math::Vec3 memberPos(0.0f, 0.0f, 0.0f);
    bool bad = false;
    const AudienceMember* member = audience->m_Members;
    s32 i = 0;
    while (i != AUDIENCE_MAX) {
        if ((member->m_Flags & 0x103) == 1 && member->m_ItemOnIndex != -1) {
            const AudienceItem& item = audience->m_Items[member->m_ItemOnIndex];
            if ((item.m_Seq < 5 || item.m_Seq == 7) && (item.m_Flags & 2)) {
                const f32* p = reinterpret_cast<const f32*>(&member->m_Position);
                audience->m_AttackAudienceNo = i;
                f32 x = p[0];
                audience->m_AttackAudienceX = x;
                f32 y = p[1];
                audience->m_AttackAudienceY = y;
                f32 z = p[2];
                audience->m_AttackAudienceZ = z + 3.0f;
                memberPos = math::Vec3(x, y, z);
                found = true;

                // The game reads the id of item 0 here, not of the item this member throws.
                const fld::item::ItemData* itemData =
                    fld::data::GetItemData(g_BattleWork->m_Audience->m_Items[0].m_ItemNo);
                if (itemData != nullptr && itemData->kind == 12) {
                    bad = true;
                }
                break;
            }
        }
        i++;
        // FAKE: keeps the loop counter counting up instead of down.
        FAKE_VALUE(i);
        member++;
    }
    if (!found) {
        m_Button->hide();
        // FAKE: prevent SimplifyCFG from merging hide() and show() vtable loads.
        FAKE_BARRIER();
        return;
    }
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    {
        math::Vec3 screen;
        math::Vec3 at =
            math::Vec3(memberPos.get_x(), memberPos.get_y() + 60.0f, memberPos.get_z() + 3.0f) *
            g_DispScale;
        if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, at)) {
            pos = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
        }
    }
    m_Button->m_Position = math::Vec3(pos.get_x(), pos.get_y(), 10.0f);
    if (strcmp(m_Button->getAnimeName(0), "Action_XY_Xin") != 0) {
        if (bad) {
            PlayThrowSe("SE_BTL_SYS_Caution_Throw_Bad");
        } else {
            PlayThrowSe("SE_BTL_SYS_Caution_Throw_Good");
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
