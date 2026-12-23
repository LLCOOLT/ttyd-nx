// The display of the timed press on a swinging gauge (unit wld/btl/ui/ui_pendulum_crane_timing).

#include "wld/btl/ui/ui_pendulum_crane_timing.h"

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIPendulumCraneTiming::~UIPendulumCraneTiming() {}

/** Loads the gauge, the button and the check mark. */
void UIPendulumCraneTiming::entry() {
    if (isEntried()) {
        return;
    }
    m_State = PENDULUM_CRANE_TIMING_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_NOKT3");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UIPendulumCraneTiming::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display once it is loaded, and hides it when its closing animation is over. */
void UIPendulumCraneTiming::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == PENDULUM_CRANE_TIMING_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_State = PENDULUM_CRANE_TIMING_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

/** Draws the pendulum on the gauge; the button goes down while it is in one of the two marks. */
void UIPendulumCraneTiming::draw() {
    if (m_State == PENDULUM_CRANE_TIMING_STATE_SHOWN || m_State == PENDULUM_CRANE_TIMING_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            m_Gauge->setAnimeFrame(30.0f, 2);
            m_Gauge->setAnimeFrame(20.0f, 3);
            m_Gauge->setAnimeFrame(5.0f, 4);
            m_Gauge->setAnimeFrame(ac->m_PendulumFrame, 1);
            if (ac->m_OutputParams[0] == 1) {
                m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                m_Button->changeAnime("AC_Parts_Key_Glow", 5, 0, 0.0f);
            } else {
                // The button goes down while the gauge is in either of its two marks.
                f32 frame = m_Gauge->getAnimeFrame(1);
                if ((frame >= 45.0f && frame <= 55.0f) || (frame >= 145.0f && frame <= 155.0f)) {
                    m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                } else {
                    m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                }
            }
            if (ac->m_Result == AC_RESULT_MISS || ac->m_Result == AC_RESULT_SUCCESS) {
                m_Check->isShow();
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIPendulumCraneTiming::show() {}

/** Hides the display. */
void UIPendulumCraneTiming::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Button->hide();
    m_Check->hide();
}

/** Opens the display when the command starts. */
void UIPendulumCraneTiming::start() {
    if (!(g_BattleWork->m_AC->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        m_Gauge->changeAnime("AC_NOKT3_Bar_Move", 1, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 1);
        m_Gauge->setAnimeSpeed(0.0f, 1);
        m_Gauge->changeAnime("AC_NOKT3_Meter1", 2, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 2);
        m_Gauge->setAnimeSpeed(0.0f, 2);
        m_Gauge->changeAnime("AC_NOKT3_Meter2", 3, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 3);
        m_Gauge->setAnimeSpeed(0.0f, 3);
        m_Gauge->changeAnime("AC_NOKT3_Meter3", 4, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 4);
        m_Gauge->setAnimeSpeed(0.0f, 4);
        m_Gauge->show();
        m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
        m_Button->setAnimeFrame(0.0f, 0);
        m_Button->setAnimeSpeed(0.0f, 0);
        m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
        m_Button->changeAnime("AC_Parts_Key_Glow_Off", 5, 0, 0.0f);
        m_Button->show();
        m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
        m_Check->hide();
        // The gauge goes behind when the partner stands left of Mario.
        unit::BTLUNIT* mario = g_BattleWork->getMario();
        unit::BTLUNIT* party = g_BattleWork->getParty();
        if (party != nullptr && mario != nullptr) {
            bool left = party->m_Position.get_x() < mario->m_Position.get_x();
            if (g_BattleWork->m_Units[static_cast<u32>(g_BattleWork->m_AttackUnitId)]->m_KindId != unit::KIND_ID_MARIO &&
                left) {
                m_Base->setFollow("Lct_NOKT3_Back", m_Gauge, false);
            } else {
                m_Base->setFollow("Lct_NOKT3_Front", m_Gauge, false);
            }
        } else {
            m_Base->setFollow("Lct_NOKT3_Front", m_Gauge, false);
        }
        m_Gauge->setFollow("Lct_Key", m_Button, false);
        m_Button->setFollow("Lct_Check", m_Check, false);
    }
    m_State = PENDULUM_CRANE_TIMING_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIPendulumCraneTiming::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Button->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_NOKT3_Front");
        m_Base->createLocator("Lct_NOKT3_Back");
        m_Gauge->createLocator("Lct_Key");
        m_Button->createLocator("Lct_Check");
        m_Base->hide();
        m_Gauge->hide();
        m_Button->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIPendulumCraneTiming::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
