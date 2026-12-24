// The display of the wide timing action command: a key over each target, or the held stick.

#include "wld/btl/ui/ui_timing_wide.h"

#include <algorithm>
#include <cstring>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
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
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        return math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    return math::Vec3(0.0f, 0.0f, 0.0f);
}

/**
 * The number of targets the command shows keys for (ACWork::m_TargetPositionCount, at most
 * TIMING_WIDE_KEY_MAX).
 */
static inline s32 GetKeyCount(const ACWork* ac) {
    return std::min(ac->m_TargetPositionCount, TIMING_WIDE_KEY_MAX);
}

UITimingWide::~UITimingWide() {}

/** Loads a button for each target, the hammer fire and the stick. */
void UITimingWide::entry() {
    if (isEntried()) {
        return;
    }
    m_State = TIMING_WIDE_STATE_NONE;
    for (s32 i = 0; i < TIMING_WIDE_KEY_MAX; i++) {
        m_Keys[i].m_Plate = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Plate);
        m_Keys[i].m_Plate->load("plate", "ui/battle", "AC_VVA4");
        m_Keys[i].m_Button = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Button);
        m_Keys[i].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    }
    m_Fire = new UILayer(m_Manager);
    addChild(m_Fire);
    m_Fire->load("fire", "ui/battle", "AC_Hammer_Fire");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    UIBase::entry();
}

/** Frees the display. */
void UITimingWide::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display, and hides it once it has closed. */
void UITimingWide::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State != TIMING_WIDE_STATE_END) {
        return;
    }
    ACWork* ac = g_BattleWork->m_AC;
    if (ac->m_Params[4] < 0) {
        // The stick's display closes after m_CloseSpeed frames.
        m_CloseSpeed -= std::fmin(pouch::g_PouchData->fieldTimeStep, 1.0f);
        if (m_CloseSpeed > 0.0f) {
            return;
        }
        m_Fire->hide();
        m_Stick->hide();
    } else {
        s32 count = GetKeyCount(ac);
        for (s32 i = 0; i < count; i++) {
            if (!m_Keys[i].m_Plate->isAnimeLooped(1)) {
                return;
            }
        }
    }
    hide();
    m_State = TIMING_WIDE_STATE_NONE;
    if (isDeleteRequested()) {
        release();
    }
}

/** Draws the button over the target it is the turn of, or the stick to hold and let go. */
void UITimingWide::draw() {
    if (m_State == TIMING_WIDE_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            if (ac->m_Params[4] >= 0) {
                // A key over each target; the one for the current target (m_Params[4]) shows.
                s32 count = GetKeyCount(ac);
                for (s32 i = 0; i < count; i++) {
                    math::Vec3 pos = GetScreenPosition(g_DispScale * math::Vec3(ac->m_TargetPositions[i]._v));
                    m_Keys[i].m_Plate->m_Position = math::Vec3(pos.get_x() + 0.0f, pos.get_y() + 100.0f, 0.0f);
                    if (ac->m_Params[4] < TIMING_WIDE_KEY_MAX && i == ac->m_Params[4]) {
                        m_Keys[i].m_Plate->show();
                        m_Keys[i].m_Button->show();
                        if (ac->m_OutputParams[2] == 1 &&
                            std::strcmp(m_Keys[i].m_Plate->getAnimeName(1), "AC_VVA4_In") != 0) {
                            math::Vec3 target = g_DispScale * math::Vec3(ac->m_TargetPositions[i]._v);
                            snd::se::PlayPos("", "SE_BTL_VVA_Mero_Heart", target.get_x(), target.get_y(),
                                             target.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);
                            m_Keys[i].m_Plate->changeAnime("AC_VVA4_In", 1, 0, 0.0f);
                            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                        }
                    } else {
                        m_Keys[i].m_Plate->hide();
                        m_Keys[i].m_Button->hide();
                    }
                }
                UITimingWideKey* key = m_Keys;
                for (s64 i = 0; i < count; i++, key++) {
                    if (ac->m_Result == ac::ACSTATUS_SUCCESS) {
                        key->m_Plate->changeAnime("AC_VVA4_State_Success", 2, 0, 0.0f);
                        key->m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                    } else if (ac->m_Result == ac::ACSTATUS_WAIT) {
                        key->m_Plate->changeAnime("AC_VVA4_State_Default", 2, 0, 0.0f);
                        key->m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                    } else {
                        key->m_Plate->changeAnime("AC_VVA4_State_Fail", 2, 0, 0.0f);
                        key->m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                    }
                }
            } else {
                // The held stick: pushed left once 45 frames have passed, until the window
                // (m_Params[2] less m_Params[5]) opens.
                s32 start = ac->m_Params[5];
                s32 wide = static_cast<s32>(ac->m_TimingWideTime);
                if (ac->m_Params[2] - start > wide) {
                    if (ac->m_Timer <= AC_STEP_WAIT) {
                        m_StickTime += pouch::g_PouchData->fieldTimeStep;
                        if (m_StickTime <= 45.0f) {
                            m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                        } else {
                            m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                        }
                        m_Stick->changeAnime("AC_Parts_Stick_Glow_off", 3, 0, 0.0f);
                    } else if (ac->m_Timer == AC_STEP_HOLD) {
                        m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                        m_Stick->changeAnime("AC_Parts_Stick_Glow", 3, 0, 0.0f);
                    }
                } else {
                    m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
                    m_Stick->changeAnime("AC_Parts_Stick_Glow_off", 3, 0, 0.0f);
                }
                if (ac->m_Timer != AC_STEP_HOLD) {
                    if (ac->m_Result == ac::ACSTATUS_SUCCESS) {
                        m_Stick->changeAnime("AC_Parts_Stick_Glow", 3, 0, 0.0f);
                    } else {
                        m_Stick->changeAnime("AC_Parts_Stick_Glow_off", 3, 0, 0.0f);
                    }
                }
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UITimingWide::show() {}

/** Hides the display. */
void UITimingWide::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < TIMING_WIDE_KEY_MAX; i++) {
        m_Keys[i].m_Plate->hide();
        m_Keys[i].m_Button->hide();
    }
    m_Fire->hide();
    m_Stick->hide();
}

/** Starts the display for a new command. */
void UITimingWide::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        if (ac->m_Params[4] < 0) {
            m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
            m_Stick->changeAnime("AC_Parts_Stick_Glow_off", 3, 0, 0.0f);
            m_Fire->m_Position = math::Vec3();
            m_Fire->show();
            m_Stick->show();
            m_Fire->setFollow("Lct_Stick", m_Stick, false);
        } else {
            s32 count = GetKeyCount(ac);
            for (s32 i = 0; i < count; i++) {
                m_Keys[i].m_Plate->changeAnime("AC_VVA4_Off", 1, 0, 0.0f);
                m_Keys[i].m_Plate->changeAnime("AC_VVA4_State_Default", 2, 0, 0.0f);
                m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
                m_Keys[i].m_Button->setAnimeFrame(0.0f, 0);
                m_Keys[i].m_Button->setAnimeSpeed(0.0f, 0);
                m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                m_Keys[i].m_Plate->setFollow("Lct_Key", m_Keys[i].m_Button, false);
            }
        }
    }
    m_StickTime = 0.0f;
    m_CloseSpeed = 0.0f;
    m_State = TIMING_WIDE_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UITimingWide::setup() {
    for (s32 i = 0; i < TIMING_WIDE_KEY_MAX; i++) {
        if (!m_Keys[i].m_Plate->isReady() || !m_Keys[i].m_Button->isReady()) {
            return;
        }
    }
    if (!m_Fire->isReady() || !m_Stick->isReady()) {
        return;
    }
    for (s32 i = 0; i < TIMING_WIDE_KEY_MAX; i++) {
        m_Keys[i].m_Plate->createLocator("Lct_Key");
        m_Keys[i].m_Plate->hide();
        m_Keys[i].m_Button->hide();
    }
    m_Fire->createLocator("Lct_Stick");
    m_Fire->hide();
    m_Stick->hide();
    m_Ready = true;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UITimingWide::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
