// The display of an action command that presses buttons in time with a gauge.

#include "wld/btl/ui/ui_gauge_timing2.h"

#include <cmath>

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/ac/constants.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIGaugeTiming2::~UIGaugeTiming2() {}

/** Loads the gauge and its four buttons with check marks. */
void UIGaugeTiming2::entry() {
    if (isEntried()) {
        return;
    }
    m_State = GAUGE_TIMING2_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_YOSB3");
    m_Keys[0].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Button);
    m_Keys[0].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[0].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Check);
    m_Keys[0].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[1].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Button);
    m_Keys[1].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[1].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Check);
    m_Keys[1].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[2].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Button);
    m_Keys[2].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[2].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Check);
    m_Keys[2].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    m_Keys[3].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[3].m_Button);
    m_Keys[3].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[3].m_Check = new UILayer(m_Manager);
    addChild(m_Keys[3].m_Check);
    m_Keys[3].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

/** Frees the display. */
void UIGaugeTiming2::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display once it is loaded, and hides it when its closing animation is over. */
void UIGaugeTiming2::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == GAUGE_TIMING2_STATE_END && m_Base->isAnimeLooped(0)) {
        hide();
        m_State = GAUGE_TIMING2_STATE_NONE;
        if (isDeleteRequested()) {
            release();
        }
    }
}

/** The buttons used with three and with four presses. */
static const s32 s_KeyOrder3[] = {0, 1, 3};
static const s32 s_KeyOrder4[] = {0, 1, 2, 3};

/** The part of draw that follows the action command. */
void UIGaugeTiming2::drawAC() {
    if (m_State == GAUGE_TIMING2_STATE_SHOWN || m_State == GAUGE_TIMING2_STATE_END) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_Unit != nullptr && !(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
            // The gauge is drawn one step ahead of the command.
            f32 count = static_cast<f32>(ac->m_Params[3]);
            f32 unit = 100.0f / static_cast<f32>(ac->m_Params[1]);
            f32 gauge = ac->m_TimingGauge;
            bool run = gauge > 0.0f;
            f32 step = unit * count;
            if (run) {
                gauge += step;
            }
            m_Gauge->setAnimeFrame(gauge, 1);
            if (gauge <= 0.0f || ac->m_Result != ac::ACSTATUS_WAIT) {
                if (m_Sound.isValid()) {
                    snd::se::Stop(m_Sound, snd::Fade(0.0f));
                }
            } else {
                if (!m_Sound.isValid()) {
                    m_Sound = snd::se::Play("gauge", "SE_BTL_SYS_Power_Gauge_lp", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                if (m_Sound.isValid()) {
                    snd::se::SetPitch(m_Sound, gauge / 100.0f, snd::Fade(0.0f));
                }
            }
            f32 pos = ac->m_TimingGauge;
            if (pos > 0.0f) {
                pos = step + pos;
            }
            s32 num = ac->m_Params[2];
            const s32* order = num > 3 ? s_KeyOrder4 : s_KeyOrder3;
            for (s32 i = 0; i < num; i++) {
                UIGaugeTiming2Key* key = &m_Keys[order[i]];
                if (ac->m_TimingKeyPos[i] <= pos &&
                    std::fabs(pos - ac->m_TimingKeyPos[i]) <= static_cast<f32>(ac->m_Params[4]) * 0.1f) {
                    key->m_Button->changeAnime("AC_Parts_Key_Pressed", 1, 0, 0.0f);
                }
                if (ac->m_TimingKeyResult[i] == 1) {
                    key->m_Button->changeAnime("AC_Parts_Key_Glow", 0, 0, 0.0f);
                } else {
                    key->m_Button->changeAnime("AC_Parts_Key_Glow_Off", 0, 0, 0.0f);
                }
                key->m_Button->setAnimeFrame(0.0f, 0);
                key->m_Button->setAnimeSpeed(0.0f, 0);
                key->m_Button->show();
            }
            num = ac->m_Params[2];
            order = num > 3 ? s_KeyOrder4 : s_KeyOrder3;
            for (s32 i = 0; i < num; i++) {
                UIGaugeTiming2Key* key = &m_Keys[order[i]];
                s32 result = ac->m_TimingKeyResult[i];
                if (result != -1) {
                    if (result == 1) {
                        if (!key->m_Check->isShow()) {
                            snd::se::Play("ok", "SE_BTL_SYS_OK", snd::Fade(0.0f), 0.0f, 1.0f);
                        }
                        key->m_Check->changeAnime("AC_Parts_Check_Maru", 0, 0, 0.0f);
                        key->m_Check->show();
                        continue;
                    }
                    if (ac->m_TimingKeyMissed[i] != 1) {
                        continue;
                    }
                }
                if (!key->m_Check->isShow()) {
                    snd::se::Play("ok", "SE_BTL_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                }
                key->m_Check->changeAnime("AC_Parts_Check_Batsu", 0, 0, 0.0f);
                key->m_Check->show();
            }
        }
    }
}

/** Draws the display as the action command stands. */
void UIGaugeTiming2::draw() {
    drawAC();
    UIBase::draw();
}

/** Does nothing: start opens the display. */
void UIGaugeTiming2::show() {}

/** Hides the display and stops its sound. */
void UIGaugeTiming2::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Keys[0].m_Button->hide();
    m_Keys[0].m_Check->hide();
    m_Keys[1].m_Button->hide();
    m_Keys[1].m_Check->hide();
    m_Keys[2].m_Button->hide();
    m_Keys[2].m_Check->hide();
    m_Keys[3].m_Button->hide();
    m_Keys[3].m_Check->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

/** Opens the display when the command starts. */
void UIGaugeTiming2::start() {
    ACWork* ac = g_BattleWork->m_AC;
    if (!(ac->m_Unit->m_Token & unit::UNITTOKEN_CONFUSE_ACT)) {
        m_Position = math::Vec3();
        m_Base->m_Position = math::Vec3();
        m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
        m_Base->show();
        m_Gauge->changeAnime("AC_YOSB3_Meter_Up", 1, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 1);
        m_Gauge->setAnimeSpeed(0.0f, 1);
        m_Gauge->show();
        // Three keys or four (m_Params[2]).
        if (ac->m_Params[2] == 3) {
            m_Gauge->changeAnime("AC_YOSB3_3key", 0, 0, 0.0f);
        } else {
            m_Gauge->changeAnime("AC_YOSB3_4key", 0, 0, 0.0f);
        }
        for (s32 i = 0; i < 4; i++) {
            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
            m_Keys[i].m_Button->setAnimeFrame(0.0f, 0);
            m_Keys[i].m_Button->setAnimeSpeed(0.0f, 0);
            m_Keys[i].m_Button->changeAnime("AC_Parts_Key_Default", 1, 0, 0.0f);
            m_Keys[i].m_Button->hide();
            m_Keys[i].m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
            m_Keys[i].m_Check->hide();
        }
        m_Base->setFollow("Lct_YOSB3", m_Gauge, false);
        m_Gauge->setFollow("Lct_Key_1", m_Keys[0].m_Button, false);
        m_Gauge->setFollow("Lct_Key_2", m_Keys[1].m_Button, false);
        m_Gauge->setFollow("Lct_Key_3", m_Keys[2].m_Button, false);
        m_Gauge->setFollow("Lct_Key_Rightmost", m_Keys[3].m_Button, false);
        m_Keys[0].m_Button->setFollow("Lct_Check", m_Keys[0].m_Check, false);
        m_Keys[1].m_Button->setFollow("Lct_Check", m_Keys[1].m_Check, false);
        m_Keys[2].m_Button->setFollow("Lct_Check", m_Keys[2].m_Check, false);
        m_Keys[3].m_Button->setFollow("Lct_Check", m_Keys[3].m_Check, false);
    }
    m_State = GAUGE_TIMING2_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIGaugeTiming2::setup() {
    if (m_Base->isReady() && m_Gauge->isReady() && m_Keys[0].m_Button->isReady() &&
        m_Keys[0].m_Check->isReady() && m_Keys[1].m_Button->isReady() && m_Keys[1].m_Check->isReady() &&
        m_Keys[2].m_Button->isReady() && m_Keys[2].m_Check->isReady() && m_Keys[3].m_Button->isReady() &&
        m_Keys[3].m_Check->isReady()) {
        m_Base->createLocator("Lct_YOSB3");
        m_Base->hide();
        m_Gauge->createLocator("Lct_Key_1");
        m_Gauge->createLocator("Lct_Key_2");
        m_Gauge->createLocator("Lct_Key_3");
        m_Gauge->createLocator("Lct_Key_Rightmost");
        m_Gauge->hide();
        m_Keys[0].m_Button->createLocator("Lct_Check");
        m_Keys[0].m_Button->hide();
        m_Keys[0].m_Check->hide();
        m_Keys[1].m_Button->createLocator("Lct_Check");
        m_Keys[1].m_Button->hide();
        m_Keys[1].m_Check->hide();
        m_Keys[2].m_Button->createLocator("Lct_Check");
        m_Keys[2].m_Button->hide();
        m_Keys[2].m_Check->hide();
        m_Keys[3].m_Button->createLocator("Lct_Check");
        m_Keys[3].m_Button->hide();
        m_Keys[3].m_Check->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIGaugeTiming2::getType() {
    return GetStaticType();
}

}  // namespace ui

namespace ac {

/**
 * The part of ac::GaugeTiming2Main that tests the buttons: whether the gauge is in a button's window, and with a key
 * pressed (`pressed`) which of the `count` buttons it hits or misses. `keyCount` is the same count.
 */
// FAKE: always_inline, and in this file rather than gauge_timing2.cpp: only then does the step count come out as in
// the original.
[[gnu::always_inline]] void GaugeTiming2StepLoops(ACWork* ac, s64 count, u64 keyCount, u32 pressed) {
    s64 negStep = (ac->m_Timer == ui::AC_STEP_WAIT ? -1 : 1);
    f32 gauge = ac->m_TimingGauge;
    ac->m_TimingInWindow = false;
    for (s64 i = 0; i < count; i -= negStep) {
        if (ac->m_TimingKeyResult[i] == 0 && gauge >= ac->m_TimingKeyPos[i] &&
            fabsf(gauge - ac->m_TimingKeyPos[i]) <= static_cast<f32>(ac->m_Params[4]) * 0.1f) {
            ac->m_TimingInWindow = true;
        }
    }
    if (pressed == 0) {
        return;
    }
    bool done = false;
    for (s64 i = 0; i < count; i -= negStep) {
        if (ac->m_TimingKeyResult[i] != 0 || done) {
            continue;
        }
        f32 pos = ac->m_TimingKeyPos[i];
        if (gauge >= pos && fabsf(gauge - pos) <= static_cast<f32>(ac->m_Params[4]) * 0.1f) {
            if (ac->m_TimingKeyMissed[i] == 0) {
                done = true;
                ac->m_TimingKeyResult[i] = 1;
                ac->m_ResultAC = ACRESULT_SUCCESS;
                ac->m_OutputParams[0]++;
            } else {
                ac->m_TimingKeyResult[i] = -1;
                done = true;
            }
        } else if (gauge < pos &&
                   fabsf(gauge - pos) < fabsf(ac->m_TimingKeyPos[1] - ac->m_TimingKeyPos[0]) &&
                   ac->m_TimingKeyMissed[i] == 0) {
            ac->m_TimingKeyMissed[i] = 1;
            if (i == static_cast<u32>(static_cast<s32>(keyCount) - 1)) {
                ac->m_TimingKeyResult[i] = -1;
                ac->m_ResultAC = ACRESULT_FAILED_EARLY;
                done = true;
            } else {
                ac->m_ResultAC = ACRESULT_FAILED_EARLY;
                done = false;
            }
        } else {
            done = false;
        }
    }
}

}  // namespace ac
}  // namespace btl
}  // namespace wld
