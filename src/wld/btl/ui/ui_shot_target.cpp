// The aiming display of Koops's and Bobbery's shots (unit wld/btl/ui/ui_shot_target).

#include "wld/btl/ui/ui_shot_target.h"

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

/**
 * Where the battle position `world` is on the screen, in the UI's units from the centre; the centre when it
 * is not in view.
 */
static inline math::Vec3 GetScreenPosition(const math::Vec3& world) {
    math::Vec3 screen;
    math::Vec3 pos;
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        pos.set_x(1920.0f * screen.get_x() * 0.5f);
        pos.set_y(1080.0f * screen.get_y() * 0.5f);
    }
    return pos;
}

UIShotTarget::~UIShotTarget() {}

/** Loads the aim, the target mark, the stick and the check mark. */
void UIShotTarget::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SHOT_TARGET_STATE_NONE;
    m_Aim = new UILayer(m_Manager);
    addChild(m_Aim);
    m_Aim->load("aim", "ui/battle", "AC_CLDA1_Cursor");
    m_Target = new UILayer(m_Manager);
    addChild(m_Target);
    m_Target->load("target", "ui/battle", "AC_CLDA1_Aimicon");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill5_Layout");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    UIBase::entry();
}

/** Frees the display. */
void UIShotTarget::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Notes whether the stick is being pushed, and hides the display a moment after the aiming ends. */
void UIShotTarget::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == SHOT_TARGET_STATE_SHOWN) {
        u32 hold = g_BtlPads[0].m_Hold[0];
        m_StickPushed = false;
        if (hold & BTLPAD_STICK_RIGHT) {
            m_StickPushed = true;
        }
        if (hold & BTLPAD_STICK_LEFT) {
            m_StickPushed = true;
        }
        if (hold & BTLPAD_STICK_UP) {
            m_StickPushed = true;
        }
        if (hold & BTLPAD_STICK_DOWN) {
            m_StickPushed = true;
        }
    } else if (m_State == SHOT_TARGET_STATE_END) {
        m_StickPushed = false;
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (m_EndTimer <= 0.0f) {
            hide();
            m_State = SHOT_TARGET_STATE_DONE;
            if (isDeleteRequested()) {
                release();
            }
        }
    }
}

/** The part of draw that follows the action command. */
void UIShotTarget::drawAC() {
    if (m_State == SHOT_TARGET_STATE_SHOWN || m_State == SHOT_TARGET_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            m_Aim->m_Position =
                math::Vec3(math::Vec2(GetScreenPosition(g_DispScale * math::Vec3(ac->m_ShotCursorPos._v))));
            m_Aim->show();
            math::Vec2 target(GetScreenPosition(g_DispScale * math::Vec3(ac->m_ShotTargetPos._v)));
            m_Target->m_Position = math::Vec3(target);
            m_Target->show();
            // The cursor's sound follows the target across the screen.
            if (!m_Sound.isValid()) {
                m_Sound = snd::se::Play("cursor_move", "SE_BTL_SYS_CLDA_Target", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            if (m_Sound.isValid()) {
                snd::se::SetPan(m_Sound, target.get_x() / 960.0f, 0.0f);
            }
            if (ac->m_ShotOnTarget) {
                if (!m_OnTarget) {
                    m_OnTarget = true;
                    snd::VoiceHandle sound =
                        snd::se::Play("target_in", "SE_BTL_SYS_CLDA_Target_In", snd::Fade(0.0f), 0.0f, 1.0f);
                    if (sound.isValid()) {
                        snd::se::SetPan(sound, m_Aim->m_Position.get_x() / 960.0f, 0.0f);
                    }
                }
                m_Target->changeAnime("AC_CLDA1_Aimicon_Glow", 2, 0, 0.0f);
                m_Aim->changeAnime("AC_CLDA1_Cursor_Glow", 2, 0, 0.0f);
            } else {
                m_OnTarget = false;
                m_Target->changeAnime("AC_CLDA1_Aimicon_Glow_Off", 2, 0, 0.0f);
                m_Aim->changeAnime("AC_CLDA1_Cursor_Glow_Off", 2, 0, 0.0f);
            }
            // The stick moves only while it can be pushed.
            switch (ac->m_Timer) {
            case 1000:
                if (m_StickPushed) {
                    m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
                } else {
                    m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
                }
                m_Stick->setAnimeSpeed(0.5f, 1);
                break;
            default:
                m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
                m_Stick->setAnimeSpeed(0.0f, 1);
                break;
            }
            if (ac->m_Result == AC_RESULT_SUCCESS) {
                m_Check->isShow();
                m_Check->m_FollowOffset = math::Vec3(0.0f, 200.0f, 0.0f);
                m_Check->show();
                m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
            } else if (ac->m_Result == AC_RESULT_MISS) {
                m_Check->isShow();
                m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
            }
        }
    }
}

/** Draws the display as the action command stands. */
void UIShotTarget::draw() {
    drawAC();
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIShotTarget::show() {}

/** Hides the display and stops its sound. */
void UIShotTarget::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Aim->hide();
    m_Target->hide();
    m_Check->hide();
    m_Base->hide();
    m_Stick->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

/** Opens the display when the command starts. */
void UIShotTarget::start() {
    if (!(g_BattleWork->m_AC->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Target->changeAnime("AC_CLDA1_Aimicon_Default", 0, 0, 0.0f);
        m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        m_Check->hide();
        m_Aim->setFollow("Export", m_Check, false);
        m_Base->m_Position = math::Vec3();
        m_Base->show();
        m_Base->setFollow("Lct_Stick", m_Stick, false);
        m_Stick->changeAnime("AC_Parts_Stick_Roll", 1, 0, 0.0f);
        m_Stick->setAnimeSpeed(0.5f, 1);
        m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
        m_Stick->show();
    }
    m_StickPushed = false;
    m_State = SHOT_TARGET_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIShotTarget::setup() {
    if (m_Aim->isReady() && m_Target->isReady() && m_Check->isReady() && m_Base->isReady() && m_Stick->isReady()) {
        m_Aim->createLocator("Export");
        m_Base->createLocator("Lct_Stick");
        m_Aim->hide();
        m_Target->hide();
        m_Check->hide();
        m_Base->hide();
        m_Stick->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIShotTarget::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
