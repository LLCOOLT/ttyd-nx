// The display of Earth Tremor (layouts AC_SpSkill2).

#include "wld/btl/ui/ui_deka.h"

#include "snd/fade.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"

namespace wld {
namespace btl {
namespace ui {

namespace {

/** The gauge sound of each plate opened, one level higher each time. */
const char* const s_GaugeSe[DEKA_GAUGE_SE_MAX] = {
    "SE_BTL_CMN_Sp_Dekaku_Gauge_Lv1", "SE_BTL_CMN_Sp_Dekaku_Gauge_Lv2", "SE_BTL_CMN_Sp_Dekaku_Gauge_Lv3",
    "SE_BTL_CMN_Sp_Dekaku_Gauge_Lv4", "SE_BTL_CMN_Sp_Dekaku_Gauge_Lv5",
};

}  // namespace

UIDeka::UIDeka(Manager* manager)
    : UIBase(manager), m_Base(nullptr), m_DispStep(0), m_Plate(0), m_GaugeSeLv(0), m_State(DEKA_STATE_NONE) {}

UIDeka::~UIDeka() {}

// The gauge sound starts silent (the meter's frames raise it).
// FAKE: macros instead of inline functions: the original keeps the Fades in the calling function's own order on
// the stack.
#define MUTE_GAUGE_SE(handle)                                                                                  \
    do {                                                                                                       \
        snd::Voice* voice = static_cast<snd::Voice*>((handle).GetPtr());                                       \
        voice->SetVolume(0.0f, snd::Fade(0.0f));                                                               \
    } while (0)

// Stops the gauge sound of the plate while it plays.
#define STOP_GAUGE_SE(plate)                                    \
    do {                                                        \
        if ((plate).m_GaugeSe.isValid()) {                      \
            snd::se::Stop((plate).m_GaugeSe, snd::Fade(0.0f));  \
        }                                                       \
    } while (0)

/**
 * Follows ACWork::m_DekaDispStep: opens a plate and its meter, fills the meter, closes it and opens the
 * other, and places each button of the plate on its meter by its timing.
 */
void UIDeka::draw() {
    if (m_State == DEKA_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        f32 span = sac::GetParam("SAC_DEKA_TIME_SPAN");
        f32 lead = sac::GetParam("SAC_DEKA_BUTTON_DISP_OFFSET_FRAME") * (ac->m_DekaResult * 0.1f + 0.8f);
        s32 step = ac->m_DekaDispStep;
        if (static_cast<u32>(step - SAC_DEKA_DISP_IN) <= SAC_DEKA_DISP_OUT - SAC_DEKA_DISP_IN) {
            UIDekaPlate& plate = m_Plates[m_Plate];
            bool full = false;
            switch (step) {
            case SAC_DEKA_DISP_IN:
                if (m_DispStep != SAC_DEKA_DISP_IN) {
                    m_DispStep = SAC_DEKA_DISP_IN;
                    m_Base->setFollow("Lct_SpSkill2_In", plate.m_Layer, false);
                    m_Base->changeAnime("AC_Layout_SpSkill2_In", 1, 1, 0.0f);
                    // The plate's meter starts from empty with the next gauge sound.
                    plate.m_Layer->changeAnime("AC_SpSkill2_Meter_Up", 0, 0, 0.0f);
                    plate.m_Layer->setAnimeSpeed(0.0f, 0);
                    plate.m_Layer->setAnimeFrame(0.0f, 0);
                    plate.m_Layer->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
                    plate.m_Layer->show();
                    plate.m_GaugeSe = snd::se::Play("", s_GaugeSe[m_GaugeSeLv], snd::Fade(0.0f), 0.0f, 1.0f);
                    MUTE_GAUGE_SE(plate.m_GaugeSe);
                    m_GaugeSeLv++;
                }
                break;
            case SAC_DEKA_DISP_SHOWN:
                m_DispStep = SAC_DEKA_DISP_SHOWN;
                break;
            case SAC_DEKA_DISP_NEXT_ROUND: {
                if (m_DispStep == SAC_DEKA_DISP_NEXT_ROUND) {
                    break;
                }
                m_DispStep = SAC_DEKA_DISP_NEXT_ROUND;
                // The full plate goes out and the other comes in.
                m_Base->setFollow("Lct_SpSkill2_Out", plate.m_Layer, false);
                m_Base->changeAnime("AC_Layout_SpSkill2_Out", 2, 1, 0.0f);
                m_Plate = (m_Plate + 1) % DEKA_PLATE_MAX;
                UIDekaPlate& next = m_Plates[m_Plate];
                m_Base->setFollow("Lct_SpSkill2_In", next.m_Layer, false);
                m_Base->changeAnime("AC_Layout_SpSkill2_In", 1, 1, 0.0f);
                next.m_Layer->changeAnime("AC_SpSkill2_Meter_Up", 0, 0, 0.0f);
                next.m_Layer->setAnimeSpeed(0.0f, 0);
                next.m_Layer->setAnimeFrame(0.0f, 0);
                next.m_Layer->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
                next.m_Layer->show();
                STOP_GAUGE_SE(plate);
                next.m_GaugeSe = snd::se::Play("", s_GaugeSe[m_GaugeSeLv], snd::Fade(0.0f), 0.0f, 1.0f);
                MUTE_GAUGE_SE(next.m_GaugeSe);
                m_GaugeSeLv++;
                full = true;
                break;
            }
            case SAC_DEKA_DISP_OUT_START:
            case SAC_DEKA_DISP_OUT:
                m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
                if (m_DispStep != SAC_DEKA_DISP_OUT_START) {
                    m_DispStep = SAC_DEKA_DISP_OUT_START;
                    m_Base->clearFollow(m_Plates[0].m_Layer);
                    m_Base->clearFollow(m_Plates[1].m_Layer);
                    m_Base->setFollow("Lct_SpSkill2_Out", plate.m_Layer, false);
                    m_Base->changeAnime("AC_Layout_SpSkill2_Out", 2, 1, 0.0f);
                    m_Base->deleteAnime(1);
                }
                // fallthrough
            case SAC_DEKA_DISP_BLINK:
                STOP_GAUGE_SE(plate);
                break;
            }
            // The meter shows the gauge, a little ahead.
            if (m_DispStep == SAC_DEKA_DISP_NEXT_ROUND && full) {
                plate.m_Layer->setAnimeFrame(100.0f, 0);
            } else if (m_DispStep == SAC_DEKA_DISP_NEXT_ROUND || ac->m_DekaGauge / ac->m_DekaGaugeLen == 0.0f) {
                plate.m_Layer->setAnimeFrame(0.0f, 0);
            } else {
                f32 rate = (lead + ac->m_DekaGauge) / ac->m_DekaGaugeLen;
                if (rate <= 1.0f) {
                    plate.m_Layer->setAnimeFrame(rate * 100.0f, 0);
                    if (plate.m_GaugeSe.isValid()) {
                        snd::se::SetVolume(plate.m_GaugeSe, 1.0f, snd::Fade(0.0f));
                        snd::se::SetPitch(plate.m_GaugeSe, rate, snd::Fade(0.0f));
                    }
                }
            }
        }
        if (static_cast<u32>(ac->m_DekaDispStep - SAC_DEKA_DISP_IN) < SAC_DEKA_DISP_OUT - SAC_DEKA_DISP_IN) {
            for (s32 i = 0; i < DEKA_PLATE_KEY_MAX; i++) {
                UIDekaPlate& plate = m_Plates[m_Plate];
                UIDekaKey& key = m_Keys[m_Plate * DEKA_PLATE_KEY_MAX + i];
                SacDekaTiming& timing = ac->m_DekaTimings[i];
                f32 left = plate.m_Layer->getLocatorWorldPos("Lct_KeyBase_Leftmost").get_x();
                f32 right = plate.m_Layer->getLocatorWorldPos("Lct_Key_Rightmost").get_x();
                f32 width = (timing.m_Pos / ac->m_DekaGaugeLen) * ((right + 61.0f) - (left + -200.0f));
                // The layers are read before the offset is added.
                UILayer* layer = plate.m_Layer;
                UILayer* base = key.m_Base;
                f32 offset = width + timing.m_DispOffset;
                layer->setFollow("Lct_KeyBase_Leftmost", base, false);
                key.m_Base->show();
                key.m_Button->show();
                key.m_Base->m_FollowOffset = math::Vec3(offset + -200.0f, 0.0f, 0.0f);
                if (timing.m_Pos == (ac->m_DekaGaugeLen - span * 0.5f) + -2.0f) {
                    // The last button sits at the right end of the plate.
                    key.m_Base->clearFollow(key.m_Button);
                    plate.m_Layer->setFollow("Lct_Key_Rightmost", key.m_Button, false);
                    key.m_Base->hide();
                } else {
                    plate.m_Layer->clearFollow(key.m_Button);
                    key.m_Base->setFollow("Lct_Key", key.m_Button, false);
                }
                if (timing.m_Type != SAC_DEKA_TIMING_TYPE_BUTTON) {
                    key.m_Base->hide();
                    key.m_Button->hide();
                    continue;
                }
                if (static_cast<u32>(timing.m_State - SAC_DEKA_TIMING_WAIT) < 4) {
                    if (ac->m_DekaGauge >= (timing.m_Pos - span * 0.5f) - lead) {
                        key.m_Button->changeAnime("AC_Parts_Key_Pressed", 2, 0, 0.0f);
                    } else {
                        key.m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
                        key.m_Button->setAnimeFrame(0.0f, 0);
                        key.m_Button->setAnimeSpeed(0.0f, 0);
                        key.m_Button->changeAnime("AC_Parts_Key_Glow_Off", 1, 0, 0.0f);
                        key.m_Button->changeAnime("AC_Parts_Key_Default", 2, 0, 0.0f);
                        key.m_Button->setFollow("Lct_Check", key.m_Check, false);
                    }
                }
                switch (timing.m_Hit) {
                case SAC_DEKA_TIMING_HIT_NONE:
                    key.m_Check->changeAnime("AC_Parts_Check_Off", 0, 0, 0.0f);
                    key.m_Check->hide();
                    break;
                case SAC_DEKA_TIMING_HIT_GOOD:
                    if (!key.m_Check->isShow()) {
                        snd::se::Play("ok", "SE_BTL_SYS_OK", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    key.m_Button->changeAnime("AC_Parts_Key_Glow", 1, 0, 0.0f);
                    key.m_Check->changeAnime("AC_Parts_Check_Maru", 0, 0, 0.0f);
                    key.m_Check->show();
                    break;
                case SAC_DEKA_TIMING_HIT_MISS:
                    if (!key.m_Check->isShow()) {
                        snd::se::Play("ok", "SE_BTL_SYS_NG", snd::Fade(0.0f), 0.0f, 1.0f);
                    }
                    key.m_Check->changeAnime("AC_Parts_Check_Batsu", 0, 0, 0.0f);
                    key.m_Check->show();
                    break;
                }
            }
        }
    }
    UIBase::draw();
}

/** Loads the two plates and their buttons with check marks. */
void UIDeka::entry() {
    if (isEntried()) {
        return;
    }
    m_State = DEKA_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("AC_Layout", "ui/battle", "AC_Layout");
    m_Plates[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Plates[0].m_Layer);
    m_Plates[0].m_Layer->load("plate", "ui/battle", "AC_SpSkill2");
    m_Plates[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Plates[1].m_Layer);
    m_Plates[1].m_Layer->load("plate", "ui/battle", "AC_SpSkill2");
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        m_Keys[i].m_Base = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Base);
        m_Keys[i].m_Base->load("base", "ui/battle", "AC_SpSkill2_KeyBase");
        m_Keys[i].m_Button = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Button);
        m_Keys[i].m_Button->load("button", "ui/battle", "AC_Parts_Key");
        m_Keys[i].m_Check = new UILayer(m_Manager);
        addChild(m_Keys[i].m_Check);
        m_Keys[i].m_Check->load("check", "ui/battle", "AC_Parts_Check");
    }
    UIBase::entry();
}

/** Frees the display. */
void UIDeka::release() {
    if (isEntried()) {
        UIBase::release();
        m_Base = nullptr;
        m_Plates[0].m_Layer = nullptr;
        m_Plates[1].m_Layer = nullptr;
        for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
            m_Keys[i].m_Base = nullptr;
            m_Keys[i].m_Button = nullptr;
            m_Keys[i].m_Check = nullptr;
        }
    }
}

/** Readies the display once it is loaded. */
void UIDeka::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

/** Does nothing: start opens the display. */
void UIDeka::show() {}

/** Hides the display. */
void UIDeka::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Plates[0].m_Layer->hide();
    m_Plates[1].m_Layer->hide();
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        m_Keys[i].m_Base->hide();
        m_Keys[i].m_Button->hide();
        m_Keys[i].m_Check->hide();
    }
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIDeka::setup() {
    if (!m_Base->isReady() || !m_Plates[0].m_Layer->isReady() || !m_Plates[1].m_Layer->isReady()) {
        return;
    }
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        if (!m_Keys[i].m_Base->isReady() || !m_Keys[i].m_Button->isReady() || !m_Keys[i].m_Check->isReady()) {
            return;
        }
    }
    m_Base->createLocator("Lct_SpSkill2_In");
    m_Base->createLocator("Lct_SpSkill2_Out");
    m_Base->hide();
    m_Plates[0].m_Layer->createLocator("Lct_KeyBase_Leftmost");
    m_Plates[0].m_Layer->createLocator("Lct_Key_Rightmost");
    m_Plates[0].m_Layer->hide();
    m_Plates[1].m_Layer->createLocator("Lct_KeyBase_Leftmost");
    m_Plates[1].m_Layer->createLocator("Lct_Key_Rightmost");
    m_Plates[1].m_Layer->hide();
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        m_Keys[i].m_Base->createLocator("Lct_Key");
        m_Keys[i].m_Button->createLocator("Lct_Check");
        m_Keys[i].m_Base->hide();
        m_Keys[i].m_Button->hide();
        m_Keys[i].m_Check->hide();
    }
    m_Ready = true;
}

/** Opens the display when the game starts. */
void UIDeka::start() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->show();
    for (s32 i = 0; i < DEKA_KEY_MAX; i++) {
        m_Keys[i].m_Base->setFollow("Lct_Key", m_Keys[i].m_Button, false);
    }
    m_DispStep = 0;
    m_GaugeSeLv = 0;
    m_State = DEKA_STATE_SHOWN;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIDeka::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
