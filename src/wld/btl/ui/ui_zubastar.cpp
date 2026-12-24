// The display of Supernova.

#include "wld/btl/ui/ui_zubastar.h"

#include <algorithm>
#include <cmath>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"
#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "math/angle.h"
#include "wld/base/model.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace ui {

UIZubastar::~UIZubastar() {}

/** Loads the gauge, the button to mash and the lines of the cuts. */
void UIZubastar::entry() {
    if (isEntried()) {
        return;
    }
    m_State = ZUBASTAR_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("AC_Layout", "ui/battle", "AC_Layout");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_Gauge_Meter");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Mash = new UILayer(m_Manager);
    addChild(m_Mash);
    m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Lines[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[0].m_Layer);
    m_Lines[0].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[1].m_Layer);
    m_Lines[1].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[2].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[2].m_Layer);
    m_Lines[2].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[3].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[3].m_Layer);
    m_Lines[3].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[4].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[4].m_Layer);
    m_Lines[4].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[5].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[5].m_Layer);
    m_Lines[5].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[6].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[6].m_Layer);
    m_Lines[6].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[7].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[7].m_Layer);
    m_Lines[7].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[8].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[8].m_Layer);
    m_Lines[8].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[9].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[9].m_Layer);
    m_Lines[9].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[10].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[10].m_Layer);
    m_Lines[10].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[11].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[11].m_Layer);
    m_Lines[11].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[12].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[12].m_Layer);
    m_Lines[12].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[13].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[13].m_Layer);
    m_Lines[13].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[14].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[14].m_Layer);
    m_Lines[14].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    m_Lines[15].m_Layer = new UILayer(m_Manager);
    addChild(m_Lines[15].m_Layer);
    m_Lines[15].m_Layer->load("starline", "ui/battle", "SpSkill8_Line");
    UIBase::entry();
}

/** Frees the display. */
void UIZubastar::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** The part of update that counts down the press glow; pressing A restarts it. */
void UIZubastar::updatePress() {
    f32 step = pouch::g_PouchData->fieldTimeStep;
    m_PressTimer = std::max(m_PressTimer - step, 0.0f);
    if (g_BtlPads[0].m_Trigger[0] & BTLPAD_A) {
        // FAKE: a volatile store keeps the two update arms apart, as in the original.
        *const_cast<volatile f32*>(&m_PressTimer) = 12.0f;
    }
}

/** Keeps the button lit for 12 frames after each press. */
void UIZubastar::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == ZUBASTAR_STATE_SHOWN) {
        updatePress();
    } else if (m_State == ZUBASTAR_STATE_END) {
        updatePress();
    }
}

/** Does nothing: start opens the display. */
void UIZubastar::show() {}

/** Hides the display. */
void UIZubastar::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Gauge->hide();
    m_Button->hide();
    m_Lines[0].m_Layer->hide();
    m_Lines[1].m_Layer->hide();
    m_Lines[2].m_Layer->hide();
    m_Lines[3].m_Layer->hide();
    m_Lines[4].m_Layer->hide();
    m_Lines[5].m_Layer->hide();
    m_Lines[6].m_Layer->hide();
    m_Lines[7].m_Layer->hide();
    m_Lines[8].m_Layer->hide();
    m_Lines[9].m_Layer->hide();
    m_Lines[10].m_Layer->hide();
    m_Lines[11].m_Layer->hide();
    m_Lines[12].m_Layer->hide();
    m_Lines[13].m_Layer->hide();
    m_Lines[14].m_Layer->hide();
    m_Lines[15].m_Layer->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIZubastar::setup() {
    if (m_Base->isReady() &&
        m_Gauge->isReady() && m_Button->isReady() && m_Mash->isReady() &&
        m_Lines[0].m_Layer->isReady() &&
        m_Lines[1].m_Layer->isReady() &&
        m_Lines[2].m_Layer->isReady() &&
        m_Lines[3].m_Layer->isReady() &&
        m_Lines[4].m_Layer->isReady() &&
        m_Lines[5].m_Layer->isReady() &&
        m_Lines[6].m_Layer->isReady() &&
        m_Lines[7].m_Layer->isReady() &&
        m_Lines[8].m_Layer->isReady() &&
        m_Lines[9].m_Layer->isReady() &&
        m_Lines[10].m_Layer->isReady() &&
        m_Lines[11].m_Layer->isReady() &&
        m_Lines[12].m_Layer->isReady() &&
        m_Lines[13].m_Layer->isReady() &&
        m_Lines[14].m_Layer->isReady() &&
        m_Lines[15].m_Layer->isReady()) {
        m_Base->createLocator("Lct_SpSkill8");
        m_Gauge->createLocator("Lct_Key");
        m_Gauge->createLocator("Lct_Mash");
        m_Base->hide();
        m_Gauge->hide();
        m_Button->hide();
        m_Mash->hide();
        for (s32 i = 0; i < ZUBASTAR_LINE_MAX; i++) {
            m_Lines[i].m_Layer->hide();
            m_Lines[i].m_Active = false;
            m_Lines[i].m_Step = ZUBASTAR_LINE_STEP_START;
        }
        m_Ready = true;
    }
}

namespace {

/** The gauge sound of each count of the star's cuts. */
const char* const s_GaugeSe[4] = {
    "SE_BTL_CMN_Sp_Zubato_Gauge_Lv1",
    "SE_BTL_CMN_Sp_Zubato_Gauge_Lv2",
    "SE_BTL_CMN_Sp_Zubato_Gauge_Lv3",
    "SE_BTL_CMN_Sp_Zubato_Gauge_Lv4",
};

/**
 * Where the battle position `world` is on the 1920x1080 screen, from the centre; zero when it is behind the
 * camera. Called with the battle's origin.
 */
inline math::Vec3 GetScreenPos(const math::Vec3& world) {
    math::Vec3 screen(0.0f, 0.0f, 0.0f);
    if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
        return math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
    }
    return math::Vec3(0.0f, 0.0f, 0.0f);
}

}  // namespace

/** The press glow, the gauge and its sound. */
void UIZubastar::drawGauge() {
    ACWork* ac = g_BattleWork->m_AC;
    if (m_PressTimer > 0.0f) {
        m_Button->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
    } else {
        m_Button->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
    }
    f32 rate = ac->m_ZubaStarGauge / 100.0f;
    if (rate <= 0.0f || m_State != ZUBASTAR_STATE_SHOWN) {
        if (m_Sound.isValid()) {
            snd::se::Stop(m_Sound, snd::Fade(0.0f));
        }
    } else {
        if (!m_Sound.isValid()) {
            m_Sound = snd::se::Play("gauge", s_GaugeSe[ac->m_ZubaStarACCount], snd::Fade(0.0f), 0.0f, 1.0f);
        }
        if (m_Sound.isValid()) {
            snd::se::SetPitch(m_Sound, rate, snd::Fade(0.0f));
        }
    }
    if (rate >= 1.0f) {
        m_Gauge->changeAnime("AC_Gauge_Meter_Max", 2, 0, 0.0f);
        m_Gauge->setAnimeSpeed(1.0f, 2);
        m_Gauge->deleteAnime(6);
        m_Gauge->deleteAnime(7);
        m_Gauge->deleteAnime(8);
        m_Gauge->deleteAnime(9);
    } else {
        if (m_PressTimer > 0.0f) {
            m_Gauge->changeAnime("AC_Gauge_Meter_Glow", 10, 0, 0.0f);
        } else {
            m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 10, 0, 0.0f);
        }
        m_Gauge->setAnimeFrame(rate * 100.0f, 6);
        m_Gauge->setAnimeFrame(0.0f, 11);
    }
    m_LastRate = rate;
}

/** The press glow, the gauge and its sound, and the star lines. */
void UIZubastar::draw() {
    if (static_cast<u32>(m_State - 1) < 2) {
        drawGauge();
        math::Vec3 origin = GetScreenPos(math::Vec3(0.0f, 0.0f, 0.0f)) - m_OriginScreenPos;
        for (s32 i = 0; i < ZUBASTAR_LINE_MAX; i++) {
            UIZubastarLine& line = m_Lines[i];
            if (!line.m_Active) {
                line.m_Layer->hide();
                continue;
            }
            math::Vec2 dir(line.m_ToX - line.m_FromX, line.m_ToY - line.m_FromY);
            f32 dist = dir.Length() * 1.1f;
            dir.Normalize();
            dir *= dist;  // now the step from the line's start to the layer
            math::Vec2 from(line.m_FromX, line.m_FromY);
            math::Vec2 to(line.m_ToX, line.m_ToY);
            f32 angle = math::CalcDir(to.x - from.x, to.y - from.y);
            if (line.m_Step == ZUBASTAR_LINE_STEP_START) {
                line.m_Layer->changeAnime("SpSkill8_Line_Glow", 0, 0, 0.0f);
                line.m_Step++;
            } else if (line.m_Step == ZUBASTAR_LINE_STEP_GLOW) {
                if (line.m_Layer->isAnimeLooped(0)) {
                    line.m_Layer->changeAnime("SpSkill8_Line_Loop", 0, 0, 0.0f);
                    line.m_Step++;
                }
            }
            line.m_Layer->m_Position = math::Vec3(origin.get_x() + (line.m_FromX + dir.x),
                                                  origin.get_y() + (line.m_FromY + dir.y), 0.0f);
            line.m_Layer->m_Rotate = math::Vec3(0.0f, 0.0f, angle + 180.0f);
            line.m_Layer->show();
        }
    }
    UIBase::draw();
}

/** Opens the display when the game starts. */
void UIZubastar::start() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->changeAnime("AC_Layout_Gauge_In", 0, 0, 0.0f);
    m_Base->show();
    m_Button->changeAnime("AC_Parts_Key_Mash", 2, 0, 0.0f);
    m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    m_Button->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
    m_Button->setAnimeFrame(0.0f, 0);
    m_Button->setAnimeSpeed(0.0f, 0);
    m_Button->show();
    m_Mash->changeAnime("AC_Parts_Mash_Loop", 2, 0, 0.0f);
    m_Mash->changeAnime("AC_Parts_Mash_Type", 0, 0, 0.0f);
    m_Mash->setAnimeFrame(0.0f, 0);
    m_Mash->setAnimeSpeed(0.0f, 0);
    m_Mash->show();
    m_Gauge->deleteAnime(2);
    m_Gauge->changeAnime("AC_Gauge_Meter_Type", 0, 0, 0.0f);
    m_Gauge->setAnimeFrame(0.0f, 0);
    m_Gauge->setAnimeSpeed(0.0f, 0);
    m_Gauge->changeAnime("AC_Gauge_Meter_Key", 12, 0, 0.0f);
    m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 10, 0, 0.0f);
    m_Gauge->changeAnime("AC_Gauge_Meter_Type_Glow", 11, 0, 0.0f);
    m_Gauge->setAnimeFrame(0.0f, 11);
    m_Gauge->setAnimeSpeed(0.0f, 11);
    // Once the gauge's model exists, its visibility animations scale the parts.
    if (m_Gauge->m_ModelCreated) {
        base::Model* model = m_Gauge->m_Model.operator->();
        model->m_Objs.data()[model->m_CurrentObj]->obj->m_VisibilityAnimToScale = true;
    }
    static const char* const s_Anims[7] = {"AC_Gauge_Meter_Point1", "AC_Gauge_Meter_Point2", "AC_Gauge_Meter_Point3",
                                           "AC_Gauge_Meter_Up0",    "AC_Gauge_Meter_Up1",    "AC_Gauge_Meter_Up2",
                                           "AC_Gauge_Meter_Up3"};
    for (s32 i = 0; i < 7; i++) {
        m_Gauge->changeAnime(s_Anims[i], 3 + i, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 3 + i);
        m_Gauge->setAnimeSpeed(0.0f, 3 + i);
    }
    m_Gauge->setText("AC_KURS4_OK", "Txt_OK", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
    m_Gauge->show();
    m_Gauge->setFollow("Lct_Key", m_Button, false);
    m_Gauge->setFollow("Lct_Mash", m_Mash, false);
    m_Base->setFollow("Lct_SpSkill8", m_Gauge, false);
    m_LastRate = 0.0f;
    m_OriginScreenPos = GetScreenPos(math::Vec3(0.0f, 0.0f, 0.0f));
    m_State = ZUBASTAR_STATE_SHOWN;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIZubastar::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
