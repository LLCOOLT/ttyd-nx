// The aiming display of Goombella's Tattle.

#include "wld/btl/ui/ui_monosiri_target.h"

#include <cmath>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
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

UIMonosiriTarget::~UIMonosiriTarget() {}

/** Loads the button, the target mark, the cursor and the check mark. */
void UIMonosiriTarget::entry() {
    if (isEntried()) {
        return;
    }
    m_State = MONOSIRI_TARGET_STATE_NONE;
    m_Aim = new UILayer(m_Manager);
    addChild(m_Aim);
    m_Aim->load("aim", "ui/battle", "AC_KURS2_Aimicon");
    m_Point = new UILayer(m_Manager);
    addChild(m_Point);
    m_Point->load("point", "ui/battle", "AC_KURS2_Cursor");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_ButtonBase = new UILayer(m_Manager);
    addChild(m_ButtonBase);
    m_ButtonBase->load("buttonBase", "ui/battle", "AC_Key_Base");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    UIBase::entry();
}

/** Frees the display. */
void UIMonosiriTarget::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display, and hides it a moment after the aiming ends. */
void UIMonosiriTarget::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == MONOSIRI_TARGET_STATE_END) {
        m_EndTimer -= pouch::g_PouchData->fieldTimeStep;
        if (!(m_EndTimer > 0.0f)) {
            hide();
            m_State = MONOSIRI_TARGET_STATE_NONE;
            m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
            if (isDeleteRequested()) {
                release();
            }
        }
    }
}

/** The part of draw that follows the action command. */
void UIMonosiriTarget::drawAC() {
    if (m_State == MONOSIRI_TARGET_STATE_SHOWN || m_State == MONOSIRI_TARGET_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            math::Vec2 cursor(GetScreenPosition(g_DispScale * math::Vec3(ac->m_MonosiriCursorPos._v)));
            m_Point->m_Position = math::Vec3(cursor.get_x(), cursor.get_y(), 1.0f);
            if (ac->m_Timer >= AC_STEP_WAIT) {
                m_Point->show();
                if (!m_Sound.isValid() && ac->m_Result == ac::ACSTATUS_WAIT) {
                    m_Sound = snd::se::Play("cursor_move", "SE_BTL_SYS_KURS_Target", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            } else {
                m_Point->hide();
                if (m_Sound.isValid()) {
                    snd::se::Stop(m_Sound, snd::Fade(0.0f));
                }
            }
            if (ac->m_Result != ac::ACSTATUS_WAIT) {
                if (m_Sound.isValid()) {
                    snd::se::Stop(m_Sound, snd::Fade(0.0f));
                }
            }
            // The cursor's sound follows it across the screen.
            if (m_Sound.isValid()) {
                snd::se::SetPan(m_Sound, cursor.get_x() / 960.0f, 0.0f);
            }
            if (ac->m_MonosiriTargetEffect) {
                m_Aim->changeAnime("AC_KURS2_Aimicon_Effect", 1, 0, 0.0f);
            }
            m_Aim->m_Position =
                math::Vec3(math::Vec2(GetScreenPosition(g_DispScale * math::Vec3(ac->m_MonosiriTargetPos._v))));
            if (ac->m_Timer >= AC_STEP_WAIT) {
                m_Aim->show();
            } else {
                m_Aim->hide();
            }
            // The button is pressed while the cursor is over the target.
            s32 range = ac->m_Params[3];
            f32 cursor_x = ac->m_MonosiriCursorPos.get_x();
            f32 target_x = ac->m_MonosiriTargetPos.get_x();
            f32 distance = std::fabs(cursor_x - target_x);
            if (distance < static_cast<f32>(range) && m_Button->isShow()) {
                m_Pressed = true;
                m_Button->changeAnime("AC_Parts_Key_1Push", 1, 0, 0.0f);
                m_Button->changeAnime("AC_Parts_Key_Pressed", 2, 0, 0.0f);
                if (distance > 0.0f && !m_OnTarget) {
                    m_OnTarget = true;
                    snd::VoiceHandle sound =
                        snd::se::Play("target_in", "SE_BTL_SYS_KURS_Target_In", snd::Fade(0.0f), 0.0f, 1.0f);
                    if (sound.isValid()) {
                        snd::se::SetPan(sound, m_Aim->m_Position.get_x() / 960.0f, 0.0f);
                    }
                }
            } else {
                if (distance < static_cast<f32>(range - 4)) {
                    m_Button->changeAnime("AC_Parts_Key_PressMotion", 2, 0, 0.0f);
                } else {
                    m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                    if (m_Pressed) {
                        m_Button->changeAnime("AC_Parts_Key_ReleaseMotion", 2, 0, 0.0f);
                    } else {
                        m_Button->deleteAnime(2);
                    }
                }
                m_OnTarget = false;
            }
            if (ac->m_Timer >= AC_STEP_WAIT) {
                m_Button->show();
                m_ButtonBase->show();
            } else {
                m_Button->hide();
                m_ButtonBase->hide();
            }
            if (ac->m_Result == ac::ACSTATUS_SUCCESS) {
                if (!m_ResultShown) {
                    m_ResultShown = true;
                }
                m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                m_Aim->changeAnime("AC_KURS2_Aimicon_Glow", 3, 0, 0.0f);
                m_Point->changeAnime("AC_KURS2_Cursor_Glow", 3, 0, 0.0f);
                m_Check->show();
            } else if (ac->m_Result == ac::ACSTATUS_FAILED) {
                if (!m_ResultShown) {
                    m_ResultShown = true;
                    snd::se::Play("ng", "SE_BTL_SYS_KURS_Target_Miss", snd::Fade(0.0f), 0.0f, 1.0f);
                }
            }
        }
    }
}

/** Draws the display as the action command stands. */
void UIMonosiriTarget::draw() {
    drawAC();
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIMonosiriTarget::show() {}

/** Hides the display and stops its sound. */
void UIMonosiriTarget::hide() {
    m_Button->hide();
    m_ButtonBase->hide();
    m_Aim->hide();
    m_Point->hide();
    m_Check->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

/** Opens the display when the command starts. */
void UIMonosiriTarget::start() {
    if (!(g_BattleWork->m_AC->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
        m_Button->setAnimeFrame(0.0f, 0);
        m_Button->setAnimeSpeed(0.0f, 0);
        m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
        m_Aim->changeAnime("AC_KURS2_Aimicon_Default", 0, 0, 0.0f);
        m_Aim->changeAnime("AC_KURS2_Aimicon_Glow_Off", 3, 0, 0.0f);
        m_Point->changeAnime("AC_KURS2_Cursor_Glow_Off", 3, 0, 0.0f);
        m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        m_Check->hide();
        m_Aim->setFollow("Lct_Key", m_ButtonBase, false);
        m_ButtonBase->setFollow("Lct_Key", m_Button, false);
        m_Button->setFollow("Lct_Check", m_Check, false);
    }
    m_EndTimer = 0.0f;
    m_Pressed = false;
    m_ResultShown = false;
    m_State = MONOSIRI_TARGET_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIMonosiriTarget::setup() {
    if (m_Button->isReady() && m_ButtonBase->isReady() && m_Aim->isReady() && m_Point->isReady() &&
        m_Check->isReady()) {
        m_Aim->createLocator("Lct_Key");
        m_ButtonBase->createLocator("Lct_Key");
        m_Button->hide();
        m_ButtonBase->hide();
        m_Aim->hide();
        m_Point->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIMonosiriTarget::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
