// The display of Clock Out.

#include "wld/btl/ui/ui_bakugame.h"

#include <cstring>

#include "snd/fade.h"
#include "snd/snd.h"
#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/constants.h"
#include "wld/btl/ui/btl_pad.h"

/** Instantiated in src/wld/fld/mobj/mobj.cpp, as in the original. */
// Kept (possibly original): instantiated in another file, as in the original.
extern template class gfx::Handle<wld::base::Model>;

namespace wld {
namespace btl {
namespace ui {

UIBakugame::~UIBakugame() {}

/** Loads the gauge, the bomb, and the buttons of both sides and the audience. */
void UIBakugame::entry() {
    if (isEntried()) {
        return;
    }
    m_State = BAKUGAME_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill3_Layout");
    m_Keys[0].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Button);
    m_Keys[0].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[0].m_Mash = new UILayer(m_Manager);
    addChild(m_Keys[0].m_Mash);
    m_Keys[0].m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Keys[1].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Button);
    m_Keys[1].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[1].m_Mash = new UILayer(m_Manager);
    addChild(m_Keys[1].m_Mash);
    m_Keys[1].m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Keys[2].m_Button = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Button);
    m_Keys[2].m_Button->load("button", "ui/battle", "AC_Parts_Key");
    m_Keys[2].m_Mash = new UILayer(m_Manager);
    addChild(m_Keys[2].m_Mash);
    m_Keys[2].m_Mash->load("mash", "ui/battle", "AC_Parts_Mash");
    m_Gauge = new UILayer(m_Manager);
    addChild(m_Gauge);
    m_Gauge->load("gauge", "ui/battle", "AC_Gauge_Meter");
    m_Bomb = new UIModel(m_Manager);
    addChild(m_Bomb);
    m_Bomb->load("bomb", "mobj/battle", "Mobj_StarBomb_btl");
    UIBase::entry();
}

/** Frees the display. */
void UIBakugame::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Does nothing: start opens the display. */
void UIBakugame::show() {}

/** Hides the display and stops its sound. */
void UIBakugame::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Keys[0].m_Mash->hide();
    m_Keys[0].m_Button->hide();
    m_Keys[1].m_Mash->hide();
    m_Keys[1].m_Button->hide();
    m_Keys[2].m_Mash->hide();
    m_Keys[2].m_Button->hide();
    m_Gauge->hide();
    m_Bomb->hide();
    if (m_Sound.isValid()) {
        snd::se::Stop(m_Sound, snd::Fade(0.0f));
    }
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIBakugame::setup() {
    if (m_Base->isReady() && m_Keys[0].m_Mash->isReady() && m_Keys[0].m_Button->isReady() && m_Keys[1].m_Mash->isReady() && m_Keys[1].m_Button->isReady() && m_Keys[2].m_Mash->isReady() && m_Keys[2].m_Button->isReady() && m_Bomb->isReady()) {
        m_Base->createLocator("Lct_Key_Enemy");
        m_Base->createLocator("Lct_Key_Party");
        m_Base->createLocator("Lct_Key_Audience");
        m_Base->createLocator("Lct_Mash_Enemy");
        m_Base->createLocator("Lct_Mash_Party");
        m_Base->createLocator("Lct_Mash_Audience");
        m_Base->hide();
        m_Keys[0].m_Mash->hide();
        m_Keys[0].m_Button->hide();
        m_Keys[1].m_Mash->hide();
        m_Keys[1].m_Button->hide();
        m_Keys[2].m_Mash->hide();
        m_Keys[2].m_Button->hide();
        m_Gauge->hide();
        m_Bomb->hide();
        m_Ready = true;
    }
}

namespace {

// One grow step of the bomb: inside the ten frames from `at`, the bomb grows from one size to the next once
// (with its sound at the bomb) and then loops the new size.
// FAKE: a macro instead of an inline function: the original has the four steps written out, each with a Fade of
// its own on the stack.
#define GROW_BOMB(ui, ac, at, stage, grow, loop, sound)                                                             \
    do {                                                                                                          \
        s32 startFrame = (at);                                                                                    \
        s32 fuse = static_cast<s32>((ac)->m_BakuFuse);                                                            \
        if (fuse >= startFrame && fuse < startFrame + 10) {                                                       \
            if ((ui)->m_BombStage == (stage)) {                                                                   \
                (ui)->m_BombStage = (stage) + 1;                                                                  \
                (ui)->m_Bomb->changeAnime(grow, 0, 0, 0.0f);                                                      \
                math::Vec4 pos = (ac)->m_BakuBombPos * g_DispScale;                                               \
                snd::se::PlayPos("", sound, pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(0.0f), 0.0f, 1.0f);   \
            }                                                                                                     \
            if (std::strcmp((ui)->m_Bomb->getAnimeName(0), grow) == 0 && (ui)->m_Bomb->isAnimeLooped(0)) {        \
                (ui)->m_Bomb->changeAnime(loop, 0, 0, 0.0f);                                                      \
            }                                                                                                     \
        }                                                                                                         \
    } while (0)

}  // namespace

/** The bomb grows as its fuse burns down, and a press of a button that throws restarts the press glow. */
void UIBakugame::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == BAKUGAME_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if (ac->m_BakuState < SAC_BAKU_STATE_PLAY) {
            return;
        }
        if (ac->m_BakuPhase < SAC_BAKU_PHASE_EXPLODE) {
            GROW_BOMB(this, ac, static_cast<s32>(ac->m_BakuFuseStart * 4.0f / 5.0f), 0, "C1_Grow_C2", "C2",
                     "SE_BTL_CMN_Sp_Jikan_Bomb_Grow1");
            GROW_BOMB(this, ac, static_cast<s32>(ac->m_BakuFuseStart * 3.0f / 5.0f), 1, "C2_Grow_C3", "C3",
                     "SE_BTL_CMN_Sp_Jikan_Bomb_Grow2");
            GROW_BOMB(this, ac, static_cast<s32>((ac->m_BakuFuseStart + ac->m_BakuFuseStart) / 5.0f), 2, "C3_Grow_C4",
                     "C4", "SE_BTL_CMN_Sp_Jikan_Bomb_Grow3");
            GROW_BOMB(this, ac, static_cast<s32>(ac->m_BakuFuseStart / 5.0f), 3, "C4_Grow_C5", "C5",
                     "SE_BTL_CMN_Sp_Jikan_Bomb_Grow4");
            // The bomb's light: brighter as the fuse runs down.
            s32 fuse = static_cast<s32>(ac->m_BakuFuse);
            f32 total = ac->m_BakuFuseStart;
            if (fuse <= static_cast<s32>(total / 3.0f)) {
                m_Bomb->changeAnime("Light_C3", 1, 0, 0.0f);
            } else if (fuse <= static_cast<s32>((total + total) / 3.0f)) {
                m_Bomb->changeAnime("Light_C2", 1, 0, 0.0f);
            } else if (fuse <= static_cast<s32>(total + -1.0f)) {
                m_Bomb->changeAnime("Light_C1", 1, 0, 0.0f);
            }
        }
        if (ac->m_BakuState > SAC_BAKU_STATE_START && ac->m_BakuPhase < SAC_BAKU_PHASE_EXPLODE) {
            for (s32 i = 0; i < SAC_BAKU_BUTTON_MAX; i++) {
                SacBakuButton& button = ac->m_BakuButtons[i];
                if (button.m_Target != SAC_BAKU_SIDE_ENEMY) {
                    continue;
                }
                if (button.m_Key & g_BtlPads[0].m_Trigger[0]) {
                    m_PressTimer = 10.0f;
                    snd::se::Play("push", "SE_BTL_SYS_Button_Push_Rush", snd::Fade(0.0f), 0.0f, 1.0f);
                } else {
                    m_PressTimer -= pouch::g_PouchData->fieldTimeStep;
                }
            }
        }
    } else if (m_State == BAKUGAME_STATE_END) {
        if (!m_Base->isAnimeLooped(0)) {
            return;
        }
        hide();
        m_State = BAKUGAME_STATE_CLOSED;
        if (isDeleteRequested()) {
            release();
        }
    }
}

/**
 * The names of the sides, each button's key on its side's icon, the gauge of the throw (with its sound and a
 * level sound as it passes a third, two thirds and full) and the bomb at its place.
 */
void UIBakugame::drawAC() {
    if (m_State == BAKUGAME_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        m_Base->setText("AC_SpSkill3_Enemy", "Txt_Enemy", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
        m_Base->setText("AC_SpSkill3_Enemy", "Txt_Enemy_Thickness", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
        m_Base->setText("AC_SpSkill3_Party", "Txt_Party", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
        m_Base->setText("AC_SpSkill3_Party", "Txt_Party_Thickness", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
        m_Base->setText("AC_SpSkill3_Audience", "Txt_Audience", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
        m_Base->setText("AC_SpSkill3_Audience", "Txt_Audience_Thickness", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
        for (s32 i = 0; i < SAC_BAKU_BUTTON_MAX; i++) {
            SacBakuButton& button = ac->m_BakuButtons[i];
            UIBakugameKey& key = m_Keys[button.m_Target];
            // The key's picture: A, B or X.
            if (button.m_Key == BTLPAD_A) {
                key.m_Button->setAnimeFrame(0.0f, 0);
            } else if (button.m_Key == BTLPAD_B) {
                key.m_Button->setAnimeFrame(1.0f, 0);
            } else if (button.m_Key == BTLPAD_X) {
                key.m_Button->setAnimeFrame(2.0f, 0);
            }
            if (button.m_Target == SAC_BAKU_SIDE_ENEMY) {
                if (m_PressTimer > 0.0f) {
                    key.m_Button->changeAnime("AC_Parts_Key_Glow", 10, 0, 0.0f);
                } else {
                    key.m_Button->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                }
            }
            if (ac->m_BakuPhase > SAC_BAKU_PHASE_NEW_HOLDER) {
                key.m_Button->changeAnime("AC_Parts_Key_Default", 2, 0, 0.0f);
                key.m_Button->changeAnime("AC_Parts_Key_Glow_Off", 10, 0, 0.0f);
                if (button.m_Target == SAC_BAKU_SIDE_ENEMY) {
                    key.m_Mash->changeAnime("AC_Parts_Mash_Off", 2, 0, 0.0f);
                }
            }
        }
        f32 rate = ac->m_BakuGauge / 100.0f;
        if (rate <= 0.0f || ac->m_BakuPhase > SAC_BAKU_PHASE_NEW_HOLDER) {
            if (m_Sound.isValid()) {
                snd::se::Stop(m_Sound, snd::Fade(0.0f));
            }
        } else {
            if (!m_Sound.isValid()) {
                m_Sound = snd::se::Play("gauge", "SE_BTL_SYS_Power_Gauge_lp", snd::Fade(0.0f), 0.0f, 1.0f);
            }
            if (m_Sound.isValid()) {
                snd::se::SetPitch(m_Sound, rate, snd::Fade(0.0f));
            }
        }
        if (rate >= 1.0f) {
            m_Gauge->changeAnime("AC_Gauge_Meter_Max", 9, 0, 0.0f);
            m_Gauge->setAnimeSpeed(1.0f, 9);
        } else {
            m_Gauge->changeAnime("AC_Gauge_Meter_Up3", 9, 0, 0.0f);
            m_Gauge->changeAnime("AC_Gauge_Meter_Glow", 10, 0, 0.0f);
        }
        if (m_PressTimer > 0.0f) {
            if (std::strcmp(m_Gauge->getAnimeName(9), "AC_Gauge_Meter_Max") == 0) {
                m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 10, 0, 0.0f);
            } else {
                m_Gauge->changeAnime("AC_Gauge_Meter_Glow", 10, 0, 0.0f);
            }
        } else {
            m_Gauge->changeAnime("AC_Gauge_Meter_Glow_Off", 10, 0, 0.0f);
        }
        m_Gauge->setAnimeFrame(0.0f, 6);
        m_Gauge->setAnimeFrame(0.0f, 7);
        m_Gauge->setAnimeFrame(0.0f, 8);
        if (rate < 1.0f) {
            m_Gauge->setAnimeFrame(0.0f, 9);
        }
        // The marks at a third and two thirds.
        m_Gauge->setAnimeFrame(0.0f, 3);
        m_Gauge->setAnimeFrame(33.0f, 4);
        m_Gauge->setAnimeFrame(66.0f, 5);
        if (rate < 0.0f) {
            m_Gauge->setAnimeFrame(0.0f, 11);
            m_Gauge->setAnimeFrame(rate * 100.0f, 6);
        } else if (rate < 0.33f) {
            m_Gauge->setAnimeFrame(1.0f, 11);
            m_Gauge->setAnimeFrame(1.0f, 6);
            m_Gauge->setAnimeFrame(rate * 100.0f, 7);
        } else if (rate < 0.66f) {
            m_Gauge->setAnimeFrame(2.0f, 11);
            m_Gauge->setAnimeFrame(1.0f, 6);
            m_Gauge->setAnimeFrame(33.0f, 7);
            m_Gauge->setAnimeFrame(rate * 100.0f, 8);
            if (m_LastRate < 0.33f) {
                snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv1", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        } else {
            m_Gauge->setAnimeFrame(3.0f, 11);
            m_Gauge->setAnimeFrame(1.0f, 6);
            m_Gauge->setAnimeFrame(33.0f, 7);
            m_Gauge->setAnimeFrame(66.0f, 8);
            if (rate < 1.0f) {
                m_Gauge->setAnimeFrame(rate * 100.0f, 9);
            }
            if (m_LastRate < 1.0f && rate >= 1.0f) {
                snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv3", snd::Fade(0.0f), 0.0f, 1.0f);
            } else if (m_LastRate < 0.66f) {
                snd::se::Play("lv", "SE_BTL_SYS_Gauge_Lv2", snd::Fade(0.0f), 0.0f, 1.0f);
            }
        }
        m_LastRate = rate;
        if (ac->m_BakuPhase < SAC_BAKU_PHASE_EXPLODE) {
            f32 scale = g_DispScale;
            math::Vec4 pos = ac->m_BakuBombPos * scale;
            m_Bomb->m_Position = math::Vec3(pos._v);
            m_Bomb->show();
        } else {
            m_Bomb->hide();
        }
    }
}

/** Draws the display as the game stands. */
void UIBakugame::draw() {
    drawAC();
    UIBase::draw();
}

/** Opens the display when the game starts. */
void UIBakugame::start() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->changeAnime("AC_SpSkill3_Layout_Gauge_In", 0, 0, 0.0f);
    m_Base->show();
    m_Keys[0].m_Button->changeAnime("AC_Parts_Key_Mash", 2, 0, 0.0f);
    m_Keys[0].m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    m_Keys[0].m_Button->setAnimeFrame(0.0f, 0);
    m_Keys[0].m_Button->setAnimeSpeed(0.0f, 0);
    m_Keys[0].m_Button->show();
    m_Keys[1].m_Mash->changeAnime("AC_Parts_Mash_Loop", 2, 0, 0.0f);
    m_Keys[1].m_Mash->changeAnime("AC_Parts_Mash_Type", 0, 0, 0.0f);
    m_Keys[1].m_Mash->setAnimeFrame(0.0f, 0);
    m_Keys[1].m_Mash->setAnimeSpeed(0.0f, 0);
    m_Keys[1].m_Mash->show();
    m_Keys[1].m_Button->changeAnime("AC_Parts_Key_Mash", 2, 0, 0.0f);
    m_Keys[1].m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    m_Keys[1].m_Button->setAnimeFrame(0.0f, 0);
    m_Keys[1].m_Button->setAnimeSpeed(0.0f, 0);
    m_Keys[1].m_Button->show();
    m_Keys[2].m_Button->changeAnime("AC_Parts_Key_Mash", 2, 0, 0.0f);
    m_Keys[2].m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    m_Keys[2].m_Button->setAnimeFrame(0.0f, 0);
    m_Keys[2].m_Button->setAnimeSpeed(0.0f, 0);
    m_Keys[2].m_Button->show();
    m_Gauge->changeAnime("AC_Gauge_Meter_Type_Glow", 11, 0, 0.0f);
    m_Gauge->setAnimeFrame(0.0f, 11);
    m_Gauge->setAnimeSpeed(0.0f, 11);
    m_Gauge->changeAnime("AC_Gauge_Meter_SpSkill3", 0, 0, 0.0f);
    static const char* const s_Points[3] = {"AC_Gauge_Meter_Point1", "AC_Gauge_Meter_Point2", "AC_Gauge_Meter_Point3"};
    for (s32 i = 0; i < 3; i++) {
        m_Gauge->changeAnime(s_Points[i], 3 + i, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 3 + i);
        m_Gauge->setAnimeSpeed(0.0f, 3 + i);
    }
    static const char* const s_Ups[4] = {"AC_Gauge_Meter_Up0", "AC_Gauge_Meter_Up1", "AC_Gauge_Meter_Up2",
                                         "AC_Gauge_Meter_Up3"};
    for (s32 i = 0; i < 4; i++) {
        m_Gauge->changeAnime(s_Ups[i], 6 + i, 0, 0.0f);
        m_Gauge->setAnimeFrame(0.0f, 6 + i);
        m_Gauge->setAnimeSpeed(0.0f, 6 + i);
    }
    m_Gauge->setText("AC_KURS4_OK", "Txt_OK", TEXT_FLAG_WHITE | TEXT_FLAG_CENTER, 1.0f);
    m_Gauge->show();
    m_Base->setFollow("Lct_Mash_Enemy", m_Keys[1].m_Mash, false);
    m_Base->setFollow("Lct_Key_Enemy", m_Keys[1].m_Button, false);
    m_Base->setFollow("Lct_Mash_Party", m_Keys[0].m_Mash, false);
    m_Base->setFollow("Lct_Key_Party", m_Keys[0].m_Button, false);
    m_Base->setFollow("Lct_Mash_Audience", m_Keys[2].m_Mash, false);
    m_Base->setFollow("Lct_Key_Audience", m_Keys[2].m_Button, false);
    m_Base->setFollow("Lct_Gauge_Meter", m_Gauge, false);
    m_Bomb->changeAnime("Spark", 2, 0, 0.0f);
    m_Bomb->changeAnime("Light_C1", 1, 0, 0.0f);
    m_BombStage = 0;
    m_PressTimer = 0.0f;
    m_State = BAKUGAME_STATE_SHOWN;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIBakugame::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
