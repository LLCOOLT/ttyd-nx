// The display of an action command that answers signal lights.

#include "wld/btl/ui/ui_signal_timing.h"

#include <cstring>

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UISignalTiming::~UISignalTiming() {}

/** Loads the plates, the signal lights, the buttons and sticks, and the check marks. */
void UISignalTiming::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SIGNAL_TIMING_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Plate = new UILayer(m_Manager);
    addChild(m_Plate);
    m_Plate->load("plate", "ui/battle", "AC_VVA1");
    m_Clda = new UILayer(m_Manager);
    addChild(m_Clda);
    m_Clda->load("clda4", "ui/battle", "AC_CLDA4");
    m_Bomb = new UILayer(m_Manager);
    addChild(m_Bomb);
    m_Bomb->load("bomb3", "ui/battle", "AC_BOMB3");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Signals[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Signals[0].m_Layer);
    m_Signals[0].m_Layer->load("signal", "ui/battle", "AC_Parts_Smalllight");
    m_Signals[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Signals[1].m_Layer);
    m_Signals[1].m_Layer->load("signal", "ui/battle", "AC_Parts_Smalllight");
    m_Signals[2].m_Layer = new UILayer(m_Manager);
    addChild(m_Signals[2].m_Layer);
    m_Signals[2].m_Layer->load("signal", "ui/battle", "AC_Parts_Smalllight");
    m_Keys[0].m_Stick = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Stick);
    m_Keys[0].m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Keys[0].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Button);
    m_Keys[0].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[0].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Check);
    m_Keys[0].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[1].m_Stick = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Stick);
    m_Keys[1].m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Keys[1].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Button);
    m_Keys[1].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[1].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Check);
    m_Keys[1].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[2].m_Stick = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Stick);
    m_Keys[2].m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Keys[2].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Button);
    m_Keys[2].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[2].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Check);
    m_Keys[2].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UISignalTiming::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display once it is loaded, and hides it when its closing animation is over. */
void UISignalTiming::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == SIGNAL_TIMING_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_Clda->clearFollows();
        m_Bomb->clearFollows();
        m_Plate->clearFollows();
        m_Keys[0].m_Button->clearFollows();
        m_Keys[1].m_Button->clearFollows();
        m_Keys[2].m_Button->clearFollows();
        m_State = SIGNAL_TIMING_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

/** The display's kinds (ACWork::m_Params[4]): the bomb's keys, the stick, or one key. */
static const s32 SIGNAL_TIMING_TYPE_KEYS = 0;
static const s32 SIGNAL_TIMING_TYPE_STICK = 1;

/** ACWork::m_SignalResults (0 while the signal is not answered). */
static const s32 SIGNAL_RESULT_GOOD = 1;
static const s32 SIGNAL_RESULT_MISS = -1;

/**
 * Whether `ac`'s time is in the window of signal `index` (m_Params[2] frames apart; m_Params[9] holds the
 * window's two edges, in ten-thousands and units).
 */
static inline bool IsInSignalWindow(const ACWork* ac, s32 index, s32 early, s32 late) {
    s32 now = static_cast<s32>(ac->m_SignalTime);
    s32 base = ac->m_Params[2] * index;
    return base - early <= now && now <= base - late;
}

/** Draws the signal lights in turn, the buttons or stick directions to answer them with, and the result. */
void UISignalTiming::draw() {
    if (m_State == SIGNAL_TIMING_STATE_SHOWN || m_State == SIGNAL_TIMING_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            s32 count = ac->m_Params[0];
            switch (ac->m_Params[4]) {
            case SIGNAL_TIMING_TYPE_STICK:
                m_Clda->show();
                break;
            case SIGNAL_TIMING_TYPE_KEYS:
                m_Bomb->show();
                break;
            default:
                m_Plate->show();
                break;
            }
            if (ac->m_Params[4] == SIGNAL_TIMING_TYPE_STICK) {
                if (!(ac->m_Flag & ac::ACFLAG_SIGNALTIMING_BUTTON_DISP_OKTIMINGAFTER)) {
                    for (s32 i = 0; i < count; i++) {
                        UISignalTimingKey& key = m_Keys[i];
                        switch (ac->m_SignalKeys[i]) {
                        case BTLPAD_STICK_UP:
                            key.m_Stick->changeAnime("AC_Parts_Stick_Up", 1, 0, 0.0f);
                            break;
                        case BTLPAD_STICK_DOWN:
                            key.m_Stick->changeAnime("AC_Parts_Stick_Down", 1, 0, 0.0f);
                            break;
                        case BTLPAD_STICK_LEFT:
                            key.m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                            break;
                        case BTLPAD_STICK_RIGHT:
                            key.m_Stick->changeAnime("AC_Parts_Stick_Right", 1, 0, 0.0f);
                            break;
                        }
                        key.m_Stick->show();
                        if (ac->m_SignalIndex > i + ac->m_Params[6] &&
                            std::strcmp(key.m_Stick->getAnimeName(0), "AC_Parts_Stick_Light") != 0) {
                            key.m_Stick->changeAnime("AC_Parts_Stick_Light", 0, 0, 0.0f);
                            snd::se::Play("big", "SE_BTL_SYS_Count_Go", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    }
                }
            } else if (ac->m_Params[4] == SIGNAL_TIMING_TYPE_KEYS) {
                if (!(ac->m_Flag & ac::ACFLAG_SIGNALTIMING_BUTTON_DISP_OKTIMINGAFTER)) {
                    s32 window = ac->m_Params[9];
                    s32 early = window / 10000;
                    s32 late = window % 10000;
                    for (s32 i = 0; i < count; i++) {
                        m_Keys[i].m_Button->show();
                        s32 signal = ac->m_SignalIndex;
                        s32 index = ac->m_Params[6] + i;
                        // IsInSignalWindow written out: the time is compared with each edge here.
                        bool pressed = false;
                        if (index == signal) {
                            s32 now = static_cast<s32>(ac->m_SignalTime);
                            s32 base = ac->m_Params[2] * index;
                            pressed = now >= base - early && now <= base - late;
                        }
                        if (pressed) {
                            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                        }
                        s32 prev = static_cast<s32>(m_PrevTime);
                        s32 at = ac->m_Params[2] * (i + ac->m_Params[6]);
                        if (at > prev && at <= static_cast<s32>(ac->m_SignalTime)) {
                            snd::se::Play("big", "SE_BTL_SYS_Count_Go", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    }
                }
            } else if (ac->m_Flag & ac::ACFLAG_SIGNALTIMING_BUTTON_DISP_OKTIMINGAFTER) {
                s32 window = ac->m_Params[9];
                s32 early = window / 10000;
                s32 late = window % 10000;
                for (s32 i = 0; i < count; i++) {
                    s32 signal = ac->m_SignalIndex;
                    s32 index = i + ac->m_Params[6];
                    if (index == signal && IsInSignalWindow(ac, index, early, late)) {
                        m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
                        // The face of the key to press.
                        switch (ac->m_SignalKeys[i]) {
                        case BTLPAD_A:
                            m_Button->setAnimeFrame(0.0f, 0);
                            break;
                        case BTLPAD_B:
                            m_Button->setAnimeFrame(1.0f, 0);
                            break;
                        case BTLPAD_X:
                            m_Button->setAnimeFrame(2.0f, 0);
                            break;
                        case BTLPAD_Y:
                            m_Button->setAnimeFrame(3.0f, 0);
                            break;
                        case BTLPAD_TRIGGERLEFT:
                            m_Button->setAnimeFrame(4.0f, 0);
                            break;
                        case BTLPAD_TRIGGERRIGHT:
                            m_Button->setAnimeFrame(5.0f, 0);
                            break;
                        }
                    } else if (signal > index &&
                               std::strcmp(m_Button->getAnimeName(1), "AC_Parts_Key_Pressed") != 0) {
                        m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                        snd::se::Play("big", "SE_BTL_SYS_Count_Go", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                m_Button->show();
            }
            m_PrevTime = ac->m_SignalTime;
            // The small lights: off until the signal has come, with the ready sound as one lights.
            for (s32 i = 0; i < 3; i++) {
                if (ac->m_Params[6] > i) {
                    if (ac->m_SignalIndex > i) {
                        if (std::strcmp(m_Signals[i].m_Layer->getAnimeName(0), "AC_Parts_Smalllight_On") != 0) {
                            snd::se::Play("small", "SE_BTL_SYS_Count_Ready", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                        m_Signals[i].m_Layer->changeAnime("AC_Parts_Smalllight_On", 0, 0, 0.0f);
                    } else {
                        m_Signals[i].m_Layer->changeAnime("AC_Parts_Smalllight_Off", 0, 0, 0.0f);
                    }
                    m_Signals[i].m_Layer->show();
                } else {
                    m_Signals[i].m_Layer->hide();
                }
            }
            // Each signal's mark once it is answered.
            if (ac->m_Params[4] == SIGNAL_TIMING_TYPE_KEYS) {
                for (s32 i = 0; i < count; i++) {
                    // FAKE: always `i`; written so for the original's order of its uses.
                    s32 index = __builtin_constant_p(i) ? 0 : i;
                    UISignalTimingKey& key = m_Keys[index];
                    if (ac->m_SignalResults[i] == SIGNAL_RESULT_GOOD) {
                        if (!key.m_Check->isShow()) {
                            snd::se::Play("ok", "SE_BTL_SYS_OK", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                        key.m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                        key.m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Maru", 1, 0, 0.0f);
                        key.m_Check->show();
                    } else if (ac->m_SignalResults[i] == SIGNAL_RESULT_MISS) {
                        if (!key.m_Check->isShow()) {
                            snd::se::Play("ok", "SE_BTL_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                        key.m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Batsu", 1, 0, 0.0f);
                        key.m_Check->show();
                    }
                }
            } else if (ac->m_Params[4] == SIGNAL_TIMING_TYPE_STICK) {
                for (s32 i = 0; i < count; i++) {
                    // FAKE: always `i`; written so for the original's order of its uses.
                    s32 index = __builtin_constant_p(i) ? 0 : i;
                    UISignalTimingKey& key = m_Keys[index];
                    if (ac->m_SignalResults[i] == SIGNAL_RESULT_GOOD) {
                        if (!key.m_Check->isShow()) {
                            snd::se::Play("ok", "SE_BTL_SYS_OK", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                        key.m_Stick->changeAnime("AC_Parts_Stick_Glow", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Maru", 1, 0, 0.0f);
                        key.m_Check->show();
                    } else if (ac->m_SignalResults[i] == SIGNAL_RESULT_MISS) {
                        if (!key.m_Check->isShow()) {
                            snd::se::Play("ok", "SE_BTL_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                        key.m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Batsu", 1, 0, 0.0f);
                        key.m_Check->show();
                    }
                }
            } else if (ac->m_Result == ac::ACSTATUS_SUCCESS) {
                m_Check->isShow();
                m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                m_Check->changeAnime("AC_Parts_Check_Maru", 1, 0, 0.0f);
                m_Check->show();
            } else if (ac->m_Result == ac::ACSTATUS_FAILED) {
                if (!m_Check->isShow()) {
                    snd::se::Play("ok", "SE_BTL_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                m_Check->changeAnime("AC_Parts_Check_Batsu", 1, 0, 0.0f);
                m_Check->show();
            }
        }
    }
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UISignalTiming::show() {}

/** Hides the display. */
void UISignalTiming::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plate->hide();
    m_Clda->hide();
    m_Bomb->hide();
    m_Button->hide();
    m_Check->hide();
    m_Signals[0].m_Layer->hide();
    m_Signals[1].m_Layer->hide();
    m_Signals[2].m_Layer->hide();
    m_Keys[0].m_Stick->hide();
    m_Keys[0].m_Check->hide();
    m_Keys[1].m_Stick->hide();
    m_Keys[1].m_Check->hide();
    m_Keys[2].m_Stick->hide();
    m_Keys[2].m_Check->hide();
}

/** Opens the display when the command starts. */
void UISignalTiming::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        s32 type = ac->m_Params[4];
        if (type == SIGNAL_TIMING_TYPE_KEYS) {
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
            }
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Button->setAnimeFrame(0.0f, 0);
            }
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Button->setAnimeSpeed(0.0f, 0);
            }
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            }
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Light", 2, 0, 0.0f);
            }
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
            }
            m_Base->setFollow("Lct_BOMB3", m_Bomb, false);
            m_Bomb->setFollow("Lct_Key_1", m_Keys[0].m_Button, false);
            m_Bomb->setFollow("Lct_Key_2", m_Keys[1].m_Button, false);
            m_Bomb->setFollow("Lct_Key_3", m_Keys[2].m_Button, false);
            m_Bomb->setFollow("Lct_Smalllight_1", m_Signals[0].m_Layer, false);
            m_Bomb->setFollow("Lct_Smalllight_2", m_Signals[1].m_Layer, false);
            m_Keys[0].m_Button->setFollow("Lct_Check", m_Keys[0].m_Check, false);
            m_Keys[1].m_Button->setFollow("Lct_Check", m_Keys[1].m_Check, false);
            m_Keys[2].m_Button->setFollow("Lct_Check", m_Keys[2].m_Check, false);
        } else if (type == SIGNAL_TIMING_TYPE_STICK) {
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Stick->changeAnime("AC_Parts_Stick_Dark", 0, 0, 0.0f);
            }
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Stick->changeAnime("AC_Parts_Stick_Default", 1, 0, 0.0f);
            }
            for (s32 i = 0; i < 3; i++) {
                m_Keys[i].m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 3, 0, 0.0f);
            }
            m_Base->setFollow("Lct_CLDA4", m_Clda, false);
            m_Clda->setFollow("Lct_Stick_1", m_Keys[0].m_Stick, false);
            m_Clda->setFollow("Lct_Stick_2", m_Keys[1].m_Stick, false);
            m_Clda->setFollow("Lct_Stick_3", m_Keys[2].m_Stick, false);
            m_Clda->setFollow("Lct_Smalllight_1", m_Signals[0].m_Layer, false);
            m_Clda->setFollow("Lct_Smalllight_2", m_Signals[1].m_Layer, false);
            m_Keys[0].m_Stick->setFollow("Lct_Check", m_Keys[0].m_Check, false);
            m_Keys[1].m_Stick->setFollow("Lct_Check", m_Keys[1].m_Check, false);
            m_Keys[2].m_Stick->setFollow("Lct_Check", m_Keys[2].m_Check, false);
        } else {
            m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
            m_Button->setAnimeFrame(6.0f, 0);
            m_Button->setAnimeSpeed(0.0f, 0);
            m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
            m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
            m_Check->hide();
            m_Base->setFollow("Lct_VVA1", m_Plate, false);
            m_Plate->setFollow("Lct_Key", m_Button, false);
            m_Plate->setFollow("Lct_Smalllight_1", m_Signals[0].m_Layer, false);
            m_Plate->setFollow("Lct_Smalllight_2", m_Signals[1].m_Layer, false);
            m_Plate->setFollow("Lct_Smalllight_3", m_Signals[2].m_Layer, false);
            m_Button->setFollow("Lct_Check", m_Check, false);
        }
    }
    m_PrevTime = 0.0f;
    m_State = SIGNAL_TIMING_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UISignalTiming::setup() {
    if (m_Base->isReady() && m_Plate->isReady() && m_Clda->isReady() && m_Bomb->isReady() &&
        m_Button->isReady() && m_Check->isReady() && m_Signals[0].m_Layer->isReady() &&
        m_Signals[1].m_Layer->isReady() && m_Signals[2].m_Layer->isReady() && m_Keys[0].m_Stick->isReady() &&
        m_Keys[0].m_Button->isReady() && m_Keys[0].m_Check->isReady() && m_Keys[1].m_Stick->isReady() &&
        m_Keys[1].m_Button->isReady() && m_Keys[1].m_Check->isReady() && m_Keys[2].m_Stick->isReady() &&
        m_Keys[2].m_Button->isReady() && m_Keys[2].m_Check->isReady()) {
        m_Base->createLocator("Lct_VVA1");
        m_Base->createLocator("Lct_CLDA4");
        m_Base->createLocator("Lct_BOMB3");
        m_Base->hide();
        m_Plate->createLocator("AC_Parts_Key");
        m_Plate->createLocator("Lct_Smalllight_1");
        m_Plate->createLocator("Lct_Smalllight_2");
        m_Plate->createLocator("Lct_Smalllight_3");
        m_Clda->createLocator("Lct_Stick_1");
        m_Clda->createLocator("Lct_Stick_2");
        m_Clda->createLocator("Lct_Stick_3");
        m_Clda->createLocator("Lct_Smalllight_1");
        m_Clda->createLocator("Lct_Smalllight_2");
        m_Bomb->createLocator("Lct_Key_1");
        m_Bomb->createLocator("Lct_Key_2");
        m_Bomb->createLocator("Lct_Key_3");
        m_Bomb->createLocator("Lct_Smalllight_1");
        m_Bomb->createLocator("Lct_Smalllight_2");
        m_Button->createLocator("Lct_Check");
        m_Button->hide();
        m_Keys[0].m_Stick->createLocator("Lct_Check");
        m_Keys[0].m_Stick->hide();
        m_Keys[0].m_Button->createLocator("Lct_Check");
        m_Keys[0].m_Button->hide();
        m_Keys[0].m_Check->hide();
        m_Keys[1].m_Stick->createLocator("Lct_Check");
        m_Keys[1].m_Stick->hide();
        m_Keys[1].m_Button->createLocator("Lct_Check");
        m_Keys[1].m_Button->hide();
        m_Keys[1].m_Check->hide();
        m_Keys[2].m_Stick->createLocator("Lct_Check");
        m_Keys[2].m_Stick->hide();
        m_Keys[2].m_Button->createLocator("Lct_Check");
        m_Keys[2].m_Button->hide();
        m_Keys[2].m_Check->hide();
        m_Signals[0].m_Layer->hide();
        m_Signals[1].m_Layer->hide();
        m_Signals[2].m_Layer->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UISignalTiming::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
