// The display of an action command that answers signal lights (unit wld/btl/ui/ui_signal_timing, 0x7100812154).

#include "wld/btl/ui/ui_signal_timing.h"

#include <cstring>

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UISignalTiming::~UISignalTiming() {}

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

void UISignalTiming::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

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

// The display's kinds (ACWork::m_Params[4]): the bomb's keys, the stick, or one key.
static const s32 SIGNAL_TIMING_TYPE_KEYS = 0;
static const s32 SIGNAL_TIMING_TYPE_STICK = 1;

// Whether `ac`'s time is in the window of signal `index` (m_Params[2] frames apart; m_Params[9]
// holds the window's two edges, in ten-thousands and units).
static inline bool IsInSignalWindow(const ACWork* ac, s32 index, s32 early, s32 late) {
    s32 base = ac->m_Params[2] * index;
    s32 now = static_cast<s32>(ac->m_SignalTime);
    return base - early <= now && now <= base - late;
}

// Plays the sound of an answered signal (a helper of its own in the game: its Fade temporary shares
// one stack slot between the sites).
// FAKE: always_inline (docs/FAKES.md): main inlines it at every site; plain `static` keeps one call.
__attribute__((always_inline)) static inline void PlayAnswerSe(const char* name, const char* sound) {
    snd::se::Play(name, sound, snd::Fade(0.0f), 0.0f, 1.0f);
}

// Lights small light `layer` once `count` signals have come, playing the ready sound as it
// lights; hides it when the command has fewer than `need` signals.
// FAKE: always_inline, as the game has it inlined at its three calls.
__attribute__((always_inline)) static inline void DrawSmallLight(UILayer* const& layer, const ACWork* ac, s32 need) {
    // FAKE: branch weights (docs/FAKES.md): main keeps the hide and Off blocks after the On path in all
    // three inlined copies; without them the second and third copies fall into hide/Off.
    if (__builtin_expect_with_probability(ac->m_Params[6] < need, 1, 0.45)) {
        layer->hide();
        return;
    }
    if (__builtin_expect_with_probability(ac->m_SignalIndex < need, 1, 0.45)) {
        layer->changeAnime("AC_Parts_Smalllight_Off", 0, 0, 0.0f);
    } else {
        if (std::strcmp(layer->getAnimeName(0), "AC_Parts_Smalllight_On") != 0) {
            snd::se::Play("small", "SE_BTL_SYS_Count_Ready", snd::Fade(0.0f), 0.0f, 1.0f);
        }
        layer->changeAnime("AC_Parts_Smalllight_On", 0, 0, 0.0f);
    }
    layer->show();
}

// Stays U (same size): the Fade/handle temporaries of the se::Play sites share stack slots in other
// groups than ours (main: the three signal loops share one Fade slot, the small lights another).
// 0x7100813bcc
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
                if (!(ac->m_Flag & 2)) {
                    for (s32 i = 0; i < count; i++) {
                        switch (ac->m_SignalKeys[i]) {
                        case BTLPAD_STICK_UP:
                            m_Keys[i].m_Stick->changeAnime("AC_Parts_Stick_Up", 1, 0, 0.0f);
                            break;
                        case BTLPAD_STICK_DOWN:
                            m_Keys[i].m_Stick->changeAnime("AC_Parts_Stick_Down", 1, 0, 0.0f);
                            break;
                        case BTLPAD_STICK_LEFT:
                            m_Keys[i].m_Stick->changeAnime("AC_Parts_Stick_Left", 1, 0, 0.0f);
                            break;
                        case BTLPAD_STICK_RIGHT:
                            m_Keys[i].m_Stick->changeAnime("AC_Parts_Stick_Right", 1, 0, 0.0f);
                            break;
                        }
                        m_Keys[i].m_Stick->show();
                        s32 index = i + ac->m_Params[6];
                        if (ac->m_SignalIndex > index &&
                            std::strcmp(m_Keys[i].m_Stick->getAnimeName(0), "AC_Parts_Stick_Light") != 0) {
                            m_Keys[i].m_Stick->changeAnime("AC_Parts_Stick_Light", 0, 0, 0.0f);
                            snd::se::Play("big", "SE_BTL_SYS_Count_Go", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    }
                }
            } else if (ac->m_Params[4] == SIGNAL_TIMING_TYPE_KEYS) {
                if (!(ac->m_Flag & 2)) {
                    s32 window = ac->m_Params[9];
                    s32 early = window / 10000;
                    s32 late = window % 10000;
                    for (s32 i = 0; i < count; i++) {
                        m_Keys[i].m_Button->show();
                        s32 index = ac->m_Params[6] + i;
                        if (index == ac->m_SignalIndex && IsInSignalWindow(ac, index, early, late)) {
                            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                        }
                        s32 at = ac->m_Params[2] * (i + ac->m_Params[6]);
                        if (at > static_cast<s32>(m_PrevTime) && at <= static_cast<s32>(ac->m_SignalTime)) {
                            snd::se::Play("big", "SE_BTL_SYS_Count_Go", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                    }
                }
            } else if (ac->m_Flag & 2) {
                s32 window = ac->m_Params[9];
                s32 early = window / 10000;
                s32 late = window % 10000;
                for (s32 i = 0; i < count; i++) {
                    s32 index = i + ac->m_Params[6];
                    if (index == ac->m_SignalIndex && IsInSignalWindow(ac, index, early, late)) {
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
                    } else if (ac->m_SignalIndex > index &&
                               std::strcmp(m_Button->getAnimeName(1), "AC_Parts_Key_Pressed") != 0) {
                        m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                        snd::se::Play("big", "SE_BTL_SYS_Count_Go", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                }
                m_Button->show();
            }
            m_PrevTime = ac->m_SignalTime;
            DrawSmallLight(m_Signals[0].m_Layer, ac, 1);
            DrawSmallLight(m_Signals[1].m_Layer, ac, 2);
            DrawSmallLight(m_Signals[2].m_Layer, ac, 3);
            // Each signal's mark once it is answered.
            if (ac->m_Params[4] == SIGNAL_TIMING_TYPE_KEYS) {
                for (s32 i = 0; i < count; i++) {
                    UISignalTimingKey& key = m_Keys[i];
                    if (ac->m_SignalResults[i] == 1) {
                        if (!key.m_Check->isShow()) {
                            PlayAnswerSe("ok", "SE_BTL_SYS_OK");
                        }
                            key.m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                            key.m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Maru", 1, 0, 0.0f);
                        key.m_Check->show();
                    } else if (ac->m_SignalResults[i] == -1) {
                        if (!key.m_Check->isShow()) {
                            PlayAnswerSe("ok", "SE_BTL_SYS_NG");
                        }
                            key.m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Batsu", 1, 0, 0.0f);
                        key.m_Check->show();
                    }
                }
            } else if (ac->m_Params[4] == SIGNAL_TIMING_TYPE_STICK) {
                for (s32 i = 0; i < count; i++) {
                    UISignalTimingKey& key = m_Keys[i];
                    if (ac->m_SignalResults[i] == 1) {
                        if (!key.m_Check->isShow()) {
                            PlayAnswerSe("ok", "SE_BTL_SYS_OK");
                        }
                            key.m_Stick->changeAnime("AC_Parts_Stick_Glow", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Maru", 1, 0, 0.0f);
                        key.m_Check->show();
                    } else if (ac->m_SignalResults[i] == -1) {
                        if (!key.m_Check->isShow()) {
                            PlayAnswerSe("ok", "SE_BTL_SYS_NG");
                        }
                            key.m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 3, 0, 0.0f);
                        key.m_Check->changeAnime("AC_Parts_Check_Batsu", 1, 0, 0.0f);
                        key.m_Check->show();
                    }
                }
            } else if (ac->m_Result == 2) {
                m_Check->isShow();
                m_Button->changeAnime("AC_Parts_Key_Glow", 3, 0, 0.0f);
                m_Check->changeAnime("AC_Parts_Check_Maru", 1, 0, 0.0f);
                m_Check->show();
            } else if (ac->m_Result == 0) {
                if (!m_Check->isShow()) {
                    PlayAnswerSe("ok", "SE_BTL_SYS_NG");
                }
                m_Button->changeAnime("AC_Parts_Key_Glow_Off", 3, 0, 0.0f);
                m_Check->changeAnime("AC_Parts_Check_Batsu", 1, 0, 0.0f);
                m_Check->show();
            }
        }
    }
    UIBase::draw();
}

void UISignalTiming::show() {}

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

// 0x7100814a7c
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

void UISignalTiming::setup() {
    if (m_Base->isReady() && m_Plate->isReady() && m_Clda->isReady() && m_Bomb->isReady() && m_Button->isReady() && m_Check->isReady() && m_Signals[0].m_Layer->isReady() && m_Signals[1].m_Layer->isReady() && m_Signals[2].m_Layer->isReady() && m_Keys[0].m_Stick->isReady() && m_Keys[0].m_Button->isReady() && m_Keys[0].m_Check->isReady() && m_Keys[1].m_Stick->isReady() && m_Keys[1].m_Button->isReady() && m_Keys[1].m_Check->isReady() && m_Keys[2].m_Stick->isReady() && m_Keys[2].m_Button->isReady() && m_Keys[2].m_Check->isReady()) {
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

const UIType* UISignalTiming::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
