// The guard and counter button display (unit wld/btl/ui/ui_guard, 0x7100abd0f0).

#include "wld/btl/ui/ui_guard.h"

#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

// Where the button sits relative to the player (UITIMINGA_OFFSET_POS_X, _Y of the battle data).
static f32 s_OffsetPosX = -150.0f;
static f32 s_OffsetPosY = 100.0f;

// Where the battle position `world` is on the screen, in the UI's units from the centre; the
// centre when it is not in view.
static inline math::Vec3 GetScreenPosition(const math::Vec3& world) {
    math::Vec3 screen;
    math::Vec3 pos;
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        pos.set_x(1920.0f * screen.get_x() * 0.5f);
        pos.set_y(1080.0f * screen.get_y() * 0.5f);
    }
    return pos;
}

UIGuard::~UIGuard() {}

void UIGuard::entry() {
    if (isEntried()) {
        return;
    }
    m_State = UIGUARD_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_ButtonBase = new UILayer(m_Manager);
    addChild(m_ButtonBase);
    m_ButtonBase->load("buttonBase", "ui/battle", "AC_Key_Base");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    UIBase::entry();
}

void UIGuard::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIGuard::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == UIGUARD_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if (!(ac->m_GuardFlags & ac::AC_TIMING_FLAG_PUSH_END) && m_GlowTimer > 0.0f) {
            m_GlowTimer -= pouch::g_PouchData->fieldTimeStep;
        }
        switch (ac->m_ResultACDefence) {
        case 4:
            if (ac->m_GuardLectureMode || ac->m_GuardButtonMode) {
                m_GlowTimer = 20.0f;
            }
            break;
        case 5:
            if (ac->m_CounterLectureMode || ac->m_CounterButtonMode) {
                m_GlowTimer = 20.0f;
            }
            break;
        }
    } else if (m_State == UIGUARD_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = UIGUARD_STATE_NONE;
        }
    }
}

void UIGuard::draw() {
    if (m_State == UIGUARD_STATE_SHOWN || m_State == UIGUARD_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (!ac->m_GuardLectureMode && !ac->m_GuardButtonMode && !ac->m_CounterLectureMode &&
            !ac->m_CounterButtonMode) {
            m_GlowTimer = 0.0f;
            m_Button->changeAnime("AC_Parts_Key_Glow_Off", 2, 0, 0.0f);
            m_Button->hide();
            m_ButtonBase->hide();
            m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            ac->m_GuardFlags &= ~(ac::AC_TIMING_FLAG_PUSH_TRG | ac::AC_TIMING_FLAG_PUSH_PRETRG |
                                  ac::AC_TIMING_FLAG_PUSH_END);
        } else {
            if (ac->m_GuardLectureMode || ac->m_GuardButtonMode) {
                m_Button->setAnimeFrame(0.0f, 0);
            } else {
                m_Button->setAnimeFrame(1.0f, 0);
            }
            // Beside the partner's place when there is a partner, at Mario otherwise.
            f32 x = -140.0f;
            f32 y = 0.0f;
            f32 z = 5.0f;
            if (g_BattleWork->getParty() == nullptr) {
                unit::BTLUNIT* mario = g_BattleWork->getMario();
                x = mario->m_Position.get_x();
                y = mario->m_Position.get_y();
                z = mario->m_Position.get_z();
            }
            math::Vec3 screen = GetScreenPosition(math::Vec3(x, y, z) * g_DispScale);
            math::Vec3 pos(screen.get_x() + s_OffsetPosX, screen.get_y() + s_OffsetPosY, 0.0f);
            m_Button->m_Position = pos;
            m_Button->show();
            m_ButtonBase->m_Position = pos;
            m_ButtonBase->show();
            if ((ac->m_GuardFlags & ac::AC_TIMING_FLAG_PUSH_PRETRG) || m_GlowTimer > 0.0f) {
                m_Button->changeAnime("AC_Parts_Key_PressMotion", 1, 0, 0.0f);
            } else {
                m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            }
            m_Button->changeAnime(m_GlowTimer > 0.0f ? "AC_Parts_Key_Glow" : "AC_Parts_Key_Glow_Off", 2, 0, 0.0f);
        }
    }
    UIBase::draw();
}

void UIGuard::show() {}

void UIGuard::hide() {
    m_Base->hide();
    m_Button->hide();
    m_ButtonBase->hide();
}

void UIGuard::start() {
    m_Position = math::Vec3();
    m_Base->m_Position = math::Vec3();
    m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
    m_Base->show();
    m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    m_Button->setAnimeFrame(0.0f, 0);
    m_Button->setAnimeSpeed(0.0f, 0);
    m_Base->clearFollow(m_Button);
    m_Base->clearFollow(m_ButtonBase);
    m_Button->hide();
    m_ButtonBase->hide();
    m_ButtonBase->setFollow("Lct_Key", m_Button, false);
    m_Pressed = false;
    m_State = UIGUARD_STATE_SHOWN;
}

void UIGuard::setup() {
    if (m_Base->isReady() && m_Button->isReady() && m_ButtonBase->isReady()) {
        m_Base->createLocator("Lct_Gauge");
        m_Base->hide();
        m_Button->hide();
        m_ButtonBase->hide();
        m_ButtonBase->createLocator("Lct_Key");
        s_OffsetPosX = data::GetParamData("UITIMINGA_OFFSET_POS_X", 0)->m_Value;
        s_OffsetPosY = data::GetParamData("UITIMINGA_OFFSET_POS_Y", 0)->m_Value;
        m_Ready = true;
    }
}

const UIType* UIGuard::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
