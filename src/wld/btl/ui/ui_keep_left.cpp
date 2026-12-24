// The display of an action command that holds the stick to the left.

#include "wld/btl/ui/ui_keep_left.h"

#include <cstring>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIKeepLeft::~UIKeepLeft() {}

/** Loads the hammer, the row of lights, the star, the stick and the check mark. */
void UIKeepLeft::entry() {
    if (isEntried()) {
        return;
    }
    m_State = KEEP_LEFT_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Hammer = new UILayer(m_Manager);
    addChild(m_Hammer);
    m_Hammer->load("button", "ui/battle", "AC_Hammer");
    m_Points[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[0].m_Layer);
    m_Points[0].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[1].m_Layer);
    m_Points[1].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[2].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[2].m_Layer);
    m_Points[2].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[3].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[3].m_Layer);
    m_Points[3].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[4].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[4].m_Layer);
    m_Points[4].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[5].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[5].m_Layer);
    m_Points[5].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[6].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[6].m_Layer);
    m_Points[6].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[7].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[7].m_Layer);
    m_Points[7].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[8].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[8].m_Layer);
    m_Points[8].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Star = new UILayer(m_Manager);
    addChild(m_Star);
    m_Star->load("star", "ui/battle", "AC_Parts_Redstar");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UIKeepLeft::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Finds the last light that is lit, and hides the display when its closing animation is over. */
void UIKeepLeft::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == KEEP_LEFT_STATE_SHOWN) {
        // No light before the stick is held; while it is held, the last one the command has lit.
        s32 point = -1;
        s32 timer = g_BattleWork->m_AC->m_Step;
        if (!(timer == AC_STEP_READY || timer == AC_STEP_START || timer == AC_STEP_WAIT)) {
            if (timer != AC_STEP_HOLD) {
                return;
            }
            point = g_BattleWork->m_AC->m_KeepLeftLights - 1;
        }
        m_LitPoint = point;
    } else if (m_State == KEEP_LEFT_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = KEEP_LEFT_STATE_NONE;
        }
    }
}

/** The part of draw that follows the action command. */
void UIKeepLeft::drawAC() {
    if (m_State == KEEP_LEFT_STATE_SHOWN || m_State == KEEP_LEFT_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            s32 count = ac->m_Params[0];
            s32 lights = ac->m_KeepLeftLights;
            m_Hammer->show();

            switch (ac->m_Step) {
            case AC_STEP_INIT:
            case AC_STEP_READY:
            case AC_STEP_START:
                m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                m_HoldTime = 0.0f;
                break;
            case AC_STEP_WAIT:
                m_HoldTime += pouch::g_PouchData->fieldTimeStep;
                m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
                break;
            default:
                if (lights > count) {
                    m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                    m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
                } else {
                    m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                    m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
                }
                break;
            }
            s32 lastLit = lights - 1;
            m_Stick->show();

            // The small lights; the last light of the row is the star.
            for (s32 i = 0; i < count - 1; i++) {
                if (i < lastLit) {
                    if (std::strcmp(m_Points[i].m_Layer->getAnimeName(0), "AC_Parts_Smalllight_On") != 0) {
                        snd::se::Play("small", "SE_BTL_SYS_Count_Ready", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    m_Points[i].m_Layer->changeAnime("AC_Parts_Smalllight_On", 0, 0, 0.0f);
                } else {
                    m_Points[i].m_Layer->changeAnime("AC_Parts_Smalllight_Off", 0, 0, 0.0f);
                }
                m_Points[i].m_Layer->show();
            }
            // Kept (possibly original): __builtin_expect: marks the case as rare.
            if (lights > count && __builtin_expect(lights - 1 <= count, 0)) {
                UILayer* star = m_Star;
                if (!(static_cast<f32>(ac->m_Params[5]) - ac->m_KeepLeftStarTime < 0.0f)) {
                    if (std::strcmp(star->getAnimeName(0), "AC_Parts_Redstar_On") != 0) {
                        snd::se::Play("big", "SE_BTL_SYS_Count_Go", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    m_Star->changeAnime("AC_Parts_Redstar_On", 0, 0, 0.0f);
                } else {
                    star->changeAnime("AC_Parts_Redstar_Off", 0, 0, 0.0f);
                }
            } else {
                m_Star->changeAnime("AC_Parts_Redstar_Off", 0, 0, 0.0f);
            }
            m_Star->show();

            if (ac->m_Result == ac::ACSTATUS_SUCCESS) {
                m_Check->isShow();
                m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
            } else if (ac->m_Result == ac::ACSTATUS_FAILED) {
                m_Check->isShow();
                m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
            }
        }
    }
}

/** Draws the display as the action command stands. */
void UIKeepLeft::draw() {
    drawAC();
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIKeepLeft::show() {}

/** The locators of the lights and the star for each length of the row. */
static const char* const s_PointLocators3[] = {
    "Lct_Smalllight_3_1",
    "Lct_Smalllight_3_2",
    "Lct_Smalllight_3_3",
    "Lct_Redstar_3",
};
static const char* const s_PointLocators4[] = {
    "Lct_Smalllight_4_1",
    "Lct_Smalllight_4_2",
    "Lct_Smalllight_4_3",
    "Lct_Smalllight_4_4",
    "Lct_Redstar_4",
};
static const char* const s_PointLocators6[] = {
    "Lct_Smalllight_6_1",
    "Lct_Smalllight_6_2",
    "Lct_Smalllight_6_3",
    "Lct_Smalllight_6_4",
    "Lct_Smalllight_6_5",
    "Lct_Smalllight_6_6",
    "Lct_Redstar_6",
};
static const char* const s_PointLocators9[] = {
    "Lct_Smalllight_9_1",
    "Lct_Smalllight_9_2",
    "Lct_Smalllight_9_3",
    "Lct_Smalllight_9_4",
    "Lct_Smalllight_9_5",
    "Lct_Smalllight_9_6",
    "Lct_Smalllight_9_7",
    "Lct_Smalllight_9_8",
    "Lct_Smalllight_9_9",
    "Lct_Redstar_9",
};

/** Shows the display for a new command. */
void UIKeepLeft::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT) {
        return;
    }
    m_Position = math::Vec3();
    m_Base->m_Position = math::Vec3();
    m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
    m_Base->show();
    m_Hammer->changeAnime("AC_Hammer_Type", 0, 0, 0.0f);
    m_Hammer->setAnimeSpeed(0.0f, 0);
    // The hammer's frame and the row of lights follow the length of the command.
    s32 count = ac->m_Params[0];
    s32 last = count - 1;
    const char* const* locators;
    switch (count) {
    case 4:
        m_Hammer->setAnimeFrame(0.0f, 0);
        locators = s_PointLocators3;
        break;
    case 5:
        m_Hammer->setAnimeFrame(1.0f, 0);
        locators = s_PointLocators4;
        break;
    case 7:
        m_Hammer->setAnimeFrame(2.0f, 0);
        locators = s_PointLocators6;
        break;
    case 10:
        m_Hammer->setAnimeFrame(3.0f, 0);
        locators = s_PointLocators9;
        break;
    default:
        m_Hammer->setAnimeFrame(0.0f, 0);
        locators = s_PointLocators3;
        break;
    }
    m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
    m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
    m_Check->hide();
    m_Base->setFollow("Lct_Hammer", m_Hammer, false);
    m_Hammer->setFollow("Lct_Stick", m_Stick, false);
    for (s32 i = 0; i < last; i++) {
        m_Hammer->setFollow(locators[i], m_Points[i].m_Layer, false);
    }
    m_Hammer->setFollow(locators[last], m_Star, false);
    m_Star->setFollow("Export", m_Check, false);
    m_State = KEEP_LEFT_STATE_SHOWN;
}

/** Hides the display. */
void UIKeepLeft::hide() {
    m_Base->clearFollowAll();
    m_Hammer->clearFollowAll();
    m_Points[0].m_Layer->clearFollowAll();
    m_Points[1].m_Layer->clearFollowAll();
    m_Points[2].m_Layer->clearFollowAll();
    m_Points[3].m_Layer->clearFollowAll();
    m_Points[4].m_Layer->clearFollowAll();
    m_Points[5].m_Layer->clearFollowAll();
    m_Points[6].m_Layer->clearFollowAll();
    m_Points[7].m_Layer->clearFollowAll();
    m_Points[8].m_Layer->clearFollowAll();
    m_Base->hide();
    m_Hammer->hide();
    m_Points[0].m_Layer->hide();
    m_Points[1].m_Layer->hide();
    m_Points[2].m_Layer->hide();
    m_Points[3].m_Layer->hide();
    m_Points[4].m_Layer->hide();
    m_Points[5].m_Layer->hide();
    m_Points[6].m_Layer->hide();
    m_Points[7].m_Layer->hide();
    m_Points[8].m_Layer->hide();
    m_Star->hide();
    m_Stick->hide();
    m_Check->hide();
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIKeepLeft::setup() {
    if (m_Base->isReady() && m_Hammer->isReady() && m_Points[0].m_Layer->isReady() &&
        m_Points[1].m_Layer->isReady() && m_Points[2].m_Layer->isReady() && m_Points[3].m_Layer->isReady() &&
        m_Points[4].m_Layer->isReady() && m_Points[5].m_Layer->isReady() && m_Points[6].m_Layer->isReady() &&
        m_Points[7].m_Layer->isReady() && m_Points[8].m_Layer->isReady() && m_Star->isReady() &&
        m_Stick->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Hammer");
        m_Hammer->createLocator("Lct_Smalllight_3_1");
        m_Hammer->createLocator("Lct_Smalllight_3_2");
        m_Hammer->createLocator("Lct_Smalllight_3_3");
        m_Hammer->createLocator("Lct_Redstar_3");
        m_Hammer->createLocator("Lct_Smalllight_4_1");
        m_Hammer->createLocator("Lct_Smalllight_4_2");
        m_Hammer->createLocator("Lct_Smalllight_4_3");
        m_Hammer->createLocator("Lct_Smalllight_4_4");
        m_Hammer->createLocator("Lct_Redstar_4");
        m_Hammer->createLocator("Lct_Smalllight_6_1");
        m_Hammer->createLocator("Lct_Smalllight_6_2");
        m_Hammer->createLocator("Lct_Smalllight_6_3");
        m_Hammer->createLocator("Lct_Smalllight_6_4");
        m_Hammer->createLocator("Lct_Smalllight_6_5");
        m_Hammer->createLocator("Lct_Smalllight_6_6");
        m_Hammer->createLocator("Lct_Redstar_6");
        m_Hammer->createLocator("Lct_Smalllight_9_1");
        m_Hammer->createLocator("Lct_Smalllight_9_2");
        m_Hammer->createLocator("Lct_Smalllight_9_3");
        m_Hammer->createLocator("Lct_Smalllight_9_4");
        m_Hammer->createLocator("Lct_Smalllight_9_5");
        m_Hammer->createLocator("Lct_Smalllight_9_6");
        m_Hammer->createLocator("Lct_Smalllight_9_7");
        m_Hammer->createLocator("Lct_Smalllight_9_8");
        m_Hammer->createLocator("Lct_Smalllight_9_9");
        m_Hammer->createLocator("Lct_Redstar_9");
        m_Hammer->createLocator("Lct_Stick");
        m_Star->createLocator("Export");
        m_Base->hide();
        m_Hammer->hide();
        m_Points[0].m_Layer->hide();
        m_Points[1].m_Layer->hide();
        m_Points[2].m_Layer->hide();
        m_Points[3].m_Layer->hide();
        m_Points[4].m_Layer->hide();
        m_Points[5].m_Layer->hide();
        m_Points[6].m_Layer->hide();
        m_Points[7].m_Layer->hide();
        m_Points[8].m_Layer->hide();
        m_Star->hide();
        m_Stick->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIKeepLeft::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
