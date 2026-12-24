// The button the audience attack shows.

#include <string.h>

#include "fake.h"
#include "snd/fnd/crc32.h"
#include "snd/snd.h"
#include "wld/btl/audience.h"
#include "wld/btl/audience/constants.h"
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

/** Loads the button that tells Mario can attack the audience. */
void UIAudienceAttack::entry() {
    m_State = AUDIENCE_ATTACK_STATE_NONE;
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("attackButton", "ui/battle", "Action_XY");
    UIBase::entry();
}

/** Frees the button. */
void UIAudienceAttack::release() {
    UIBase::release();
}

/** Readies the button once it is loaded. */
void UIAudienceAttack::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

/** Sets `pos` to the place of the world position `at` on the screen, if it is in view. */
static inline void SetScreenPos(math::Vec3* pos, const math::Vec3& at) {
    math::Vec3 screen;
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, at)) {
        *pos = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
}

/**
 * Shows the button over the first audience member about to throw something, and sounds the caution as the
 * button appears: "Bad" for trash, else "Good" (but see the BUG below).
 */
static inline void DrawButton(UIAudienceAttack* self) {
    AudienceWork* audience = g_BattleWork->m_Audience;
    bool found = false;
    math::Vec3 memberPos(0.0f, 0.0f, 0.0f);
    bool bad = false;
    const AudienceMember* member = audience->m_Members;
    s32 i = 0;
    while (i != AUDIENCE_MAX) {
        if ((member->m_Flags & (audience::BATTLE_AUDIENCE_FLAG_ENABLE | audience::BATTLE_AUDIENCE_FLAG_YAKUTATAZU |
                                 audience::BATTLE_AUDIENCE_FLAG_NO_EMPTY_L_SIZED)) == audience::BATTLE_AUDIENCE_FLAG_ENABLE &&
            member->m_ItemOnIndex != -1) {
            const AudienceItem& item = audience->m_Items[member->m_ItemOnIndex];
            if ((item.m_Seq < 5 || item.m_Seq == 7) && (item.m_Flags & audience::BATTLE_AUDIENCEITEM_FLAG_DRAW)) {
                // FAKE: the coordinates are read as plain floats, one by one as in the original.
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

                // BUG: this reads the id of item 0, not of the item this member throws.
                const fld::item::ItemData* itemData =
                    fld::data::GetItemData(g_BattleWork->m_Audience->m_Items[0].m_ItemNo);
                if (itemData != nullptr && itemData->kind == fld::item::ITEM_KIND_TRASH) {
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
        self->m_Button->hide();
        return;
    }
    math::Vec3 pos(0.0f, 0.0f, 0.0f);
    SetScreenPos(&pos,
                 math::Vec3(memberPos.get_x(), memberPos.get_y() + 60.0f, memberPos.get_z() + 3.0f) *
                     g_DispScale);
    self->m_Button->m_Position = math::Vec3(pos.get_x(), pos.get_y(), 10.0f);
    if (strcmp(self->m_Button->getAnimeName(0), "Action_XY_Xin") != 0) {
        if (bad) {
            snd::se::Play("", "SE_BTL_SYS_Caution_Throw_Bad", snd::Fade(0.0f), 0.0f, 1.0f);
        } else {
            snd::se::Play("", "SE_BTL_SYS_Caution_Throw_Good", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        self->m_Button->changeAnime("Action_XY_Xon", 1, 0, 0.0f);
    }
    self->m_Button->changeAnime("Action_XY_Xin", 0, 0, 0.0f);
    self->m_Button->show();
}

/** Draws the button over an audience member about to throw something, while the display is on. */
void UIAudienceAttack::draw() {
    UIBase::draw();
    if (m_State != AUDIENCE_ATTACK_STATE_SHOWN) {
        return;
    }
    DrawButton(this);
}

/** Brings the display back, with the button hidden until it is needed. */
void UIAudienceAttack::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Button->hide();
}

/** Hides the button. */
void UIAudienceAttack::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Button->hide();
    m_Button->deleteAnime(0);
}

/** Once the layouts are loaded, readies the object. */
void UIAudienceAttack::setup() {
    if (m_Button->isReady()) {
        m_Button->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIAudienceAttack::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
