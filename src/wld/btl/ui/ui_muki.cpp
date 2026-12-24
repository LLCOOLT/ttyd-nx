// The display of Power Lift.

#include "wld/btl/ui/ui_muki.h"

#include <cstring>

#include "pouch/pouch.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"

namespace wld {
namespace btl {
namespace ui {

UIMuki::~UIMuki() {}

/** Loads the two gauges, the nine squares, the cursor and the button. */
void UIMuki::entry() {
    if (isEntried()) {
        return;
    }
    m_State = MUKI_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill4_Layout");
    m_Panels[0] = new UILayer(m_Manager);
    addChild(m_Panels[0]);
    m_Panels[0]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[1] = new UILayer(m_Manager);
    addChild(m_Panels[1]);
    m_Panels[1]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[2] = new UILayer(m_Manager);
    addChild(m_Panels[2]);
    m_Panels[2]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[3] = new UILayer(m_Manager);
    addChild(m_Panels[3]);
    m_Panels[3]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[4] = new UILayer(m_Manager);
    addChild(m_Panels[4]);
    m_Panels[4]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[5] = new UILayer(m_Manager);
    addChild(m_Panels[5]);
    m_Panels[5]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[6] = new UILayer(m_Manager);
    addChild(m_Panels[6]);
    m_Panels[6]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[7] = new UILayer(m_Manager);
    addChild(m_Panels[7]);
    m_Panels[7]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Panels[8] = new UILayer(m_Manager);
    addChild(m_Panels[8]);
    m_Panels[8]->load("panel", "ui/battle", "AC_SpSkill4_TargetStar");
    m_Cursor = new UILayer(m_Manager);
    addChild(m_Cursor);
    m_Cursor->load("cursor", "ui/battle", "AC_SpSkill4_Cursor");
    m_Button = new UILayer(m_Manager);
    addChild(m_Button);
    m_Button->load("button", "ui/battle", "AC_Parts_Key");
    UIBase::entry();
}

/** Frees the display. */
void UIMuki::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Readies the display once it is loaded, and hides it when its closing animation is over. */
void UIMuki::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == MUKI_STATE_CLOSING && m_Base->isAnimeLooped(1) && m_Base->isAnimeLooped(2)) {
        hide();
        m_State = MUKI_STATE_CLOSED;
        if (isDeleteRequested()) {
            release();
        }
    }
}

/** Does nothing: start opens the display. */
void UIMuki::show() {}

/** Hides the display. */
void UIMuki::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Panels[0]->hide();
    m_Panels[1]->hide();
    m_Panels[2]->hide();
    m_Panels[3]->hide();
    m_Panels[4]->hide();
    m_Panels[5]->hide();
    m_Panels[6]->hide();
    m_Panels[7]->hide();
    m_Panels[8]->hide();
    m_Cursor->hide();
    m_Button->hide();
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIMuki::setup() {
    if (m_Base->isReady() && m_Panels[0]->isReady() && m_Panels[1]->isReady() && m_Panels[2]->isReady() && m_Panels[3]->isReady() && m_Panels[4]->isReady() && m_Panels[5]->isReady() && m_Panels[6]->isReady() && m_Panels[7]->isReady() && m_Panels[8]->isReady() && m_Cursor->isReady() && m_Button->isReady()) {
        m_Base->createLocator("Lct_TargetPoint_1");
        m_Base->createLocator("Lct_TargetPoint_2");
        m_Base->createLocator("Lct_TargetPoint_3");
        m_Base->createLocator("Lct_TargetPoint_4");
        m_Base->createLocator("Lct_TargetPoint_5");
        m_Base->createLocator("Lct_TargetPoint_6");
        m_Base->createLocator("Lct_TargetPoint_7");
        m_Base->createLocator("Lct_TargetPoint_8");
        m_Base->createLocator("Lct_TargetPoint_9");
        m_Base->createLocator("Lct_Key");
        m_Base->hide();
        m_Panels[0]->hide();
        m_Panels[1]->hide();
        m_Panels[2]->hide();
        m_Panels[3]->hide();
        m_Panels[4]->hide();
        m_Panels[5]->hide();
        m_Panels[6]->hide();
        m_Panels[7]->hide();
        m_Panels[8]->hide();
        m_Cursor->hide();
        m_Button->hide();
        m_Ready = true;
    }
}

/** Plays a sound effect. A function of its own: its Fade then shares a place on the stack, as in the original. */
inline void PlaySe(const char* name) {
    snd::se::Play("", name, snd::Fade(0.0f), 0.0f, 1.0f);
}

/** Draws the counts of the two gauges, the panels on their target points and the cursor. */
void UIMuki::draw() {
    if (static_cast<u32>(m_State - 1) < 2) {
        ACWork* ac = g_BattleWork->m_AC;
        static const char* const s_Points[MUKI_TARGET_POINT_MAX] = {
            "Lct_TargetPoint_1", "Lct_TargetPoint_2", "Lct_TargetPoint_3", "Lct_TargetPoint_4", "Lct_TargetPoint_5",
            "Lct_TargetPoint_6", "Lct_TargetPoint_7", "Lct_TargetPoint_8", "Lct_TargetPoint_9",
        };
        for (s32 i = 0; i < MUKI_TARGET_POINT_MAX; i++) {
            m_TargetPoints[i] = m_Base->getLocatorWorldPos(s_Points[i]);
        }
        // The counts change only while their gauge is still.
        f32 attack = m_Base->getAnimeFrame(0);
        f32 defense = m_Base->getAnimeFrame(3);
        if (attack <= 0.0f || m_Base->getAnimeEndFrame(0) <= attack) {
            m_Base->setText("AC_SpSkill4_Num_Attack", static_cast<s32>(ac->m_MukiPow), m_AttackText, 0x100,
                            "Txt_Num_Attack", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
        }
        if (defense <= 0.0f || m_Base->getAnimeEndFrame(3) <= defense) {
            m_Base->setText("AC_SpSkill4_Num_Defense", static_cast<s32>(ac->m_MukiDef), m_DefenseText, 0x100,
                            "Txt_Num_Defense", TEXT_FLAG_BLACK | TEXT_FLAG_CENTER, 1.0f);
        }
        // The gauges (attack on channels 0 and 4, defence on 3 and 5) run up to the quarter of the value and
        // count up once full.
        {
            s32 quarter = static_cast<s32>(ac->m_MukiPow * 4.0f) % 4;
            f32 step = static_cast<f32>(quarter);
            f32 frame = m_Base->getAnimeFrame(0);
            f32 end = m_Base->getAnimeEndFrame(0);
            if (frame < step || (quarter == 0 && frame > 0.0f)) {
                m_Base->setAnimeSpeed(0.2f, 0);
            } else {
                m_Base->setAnimeFrame(step, 0);
                m_Base->setAnimeSpeed(0.0f, 0);
            }
            if (frame >= end) {
                m_Base->changeAnime("AC_SpSkill4_Layout_Gauge_Attack_Countup", 4, 0, 0.0f);
                if (m_Base->getAnimeFrame(4) >= m_Base->getAnimeEndFrame(4)) {
                    m_Base->deleteAnime(4);
                    m_Base->setAnimeFrame(0.0f, 0);
                    m_Base->setAnimeSpeed(0.0f, 0);
                }
            }
        }
        {
            s32 quarter = static_cast<s32>(ac->m_MukiDef * 4.0f) % 4;
            f32 step = static_cast<f32>(quarter);
            f32 frame = m_Base->getAnimeFrame(3);
            f32 end = m_Base->getAnimeEndFrame(3);
            if (frame < step || (quarter == 0 && frame > 0.0f)) {
                m_Base->setAnimeSpeed(0.2f, 3);
            } else {
                m_Base->setAnimeFrame(step, 3);
                m_Base->setAnimeSpeed(0.0f, 3);
            }
            if (frame >= end) {
                m_Base->changeAnime("AC_SpSkill4_Layout_Gauge_Defense_Countup", 5, 0, 0.0f);
                if (m_Base->getAnimeFrame(5) >= m_Base->getAnimeEndFrame(5)) {
                    m_Base->deleteAnime(5);
                    m_Base->setAnimeFrame(0.0f, 3);
                    m_Base->setAnimeSpeed(0.0f, 3);
                }
            }
        }
        if (m_State == MUKI_STATE_SHOWN) {
            for (s32 i = 0; i < SAC_MUKI_PANEL_MAX; i++) {
                SacMukiPanel& panel = ac->m_MukiPanels[i];
                // Taken before the state check, as in the original.
                UILayer*& layer = m_Panels[panel.m_DispPanel];
                if (static_cast<u32>(panel.m_State - SAC_MUKI_PANEL_IN_START) >= SAC_MUKI_PANEL_FADE) {
                    continue;
                }
                // The panel's leaving or coming animation starts once, at the speed of its parameter.
                const char* frames = nullptr;
                switch (panel.m_State) {
                case SAC_MUKI_PANEL_IN_START:
                case SAC_MUKI_PANEL_IN:
                    if (std::strcmp(layer->getAnimeName(1), "AC_SpSkill4_TargetStar_In") != 0) {
                        PlaySe("SE_BTL_CMN_Sp_Mukimuki_Flip");
                        layer->changeAnime("AC_SpSkill4_TargetStar_In", 1, 1, 0.0f);
                        frames = "SAC_MUKI_PANEL_APPEAR_FRAME";
                    }
                    break;
                case SAC_MUKI_PANEL_OUT_START:
                case SAC_MUKI_PANEL_OUT:
                    if (std::strcmp(layer->getAnimeName(1), "AC_SpSkill4_TargetStar_Hit") != 0 &&
                        std::strcmp(layer->getAnimeName(1), "AC_SpSkill4_TargetStar_Out") != 0) {
                        layer->changeAnime("AC_SpSkill4_TargetStar_Out", 1, 1, 0.0f);
                        frames = "SAC_MUKI_PANEL_GOODBY_FRAME";
                    }
                    break;
                }
                if (frames != nullptr) {
                    // The panel's layer is read after the parameter is looked up.
                    f32 speed = 30.0f / sac::GetParam(frames);
                    layer->setAnimeSpeed(speed, 1);
                }
                // The icon of the panel's kind, at its point.
                switch (panel.m_Kind) {
                case SAC_MUKI_KIND_POWER:
                    layer->setAnimeFrame(0.0f, 0);
                    break;
                case SAC_MUKI_KIND_DEFENSE:
                    layer->setAnimeFrame(1.0f, 0);
                    break;
                case SAC_MUKI_KIND_POISON:
                    layer->setAnimeFrame(2.0f, 0);
                    break;
                default:
                    goto show;
                }
                // One copy after the frame switch; written as a call, so that the left side comes first.
                layer->m_Position.operator=(m_TargetPoints[panel.m_Point]);
            show:
                layer->show();
            }
            if (static_cast<u32>(ac->m_MukiCursorStep - SAC_MUKI_CURSOR_READY) < 5) {
                // The cursor is read before the sum and used again for the hide below.
                UILayer* cursor = m_Cursor;
                cursor->m_Position = ac->m_MukiCursor.m_Pos + math::Vec3(0.0f, 0.0f, 5.0f);
                m_Cursor->show();
                m_Button->show();
                if ((ac->m_MukiFlags & SAC_MUKI_FLAG_WEAK)) {
                    m_Cursor->changeAnime("AC_SpSkill4_Cursor_Weak", 2, 0, 0.0f);
                } else {
                    m_Cursor->changeAnime("AC_SpSkill4_Cursor_Default", 2, 0, 0.0f);
                }
                if (ac->m_MukiCursorStep == SAC_MUKI_CURSOR_PRESS &&
                    ac->m_MukiHits[ac->m_MukiCursorHit].m_Panel != nullptr) {
                    m_Panels[ac->m_MukiHits[ac->m_MukiCursorHit].m_Panel->m_DispPanel]->changeAnime(
                        "AC_SpSkill4_TargetStar_Hit", 1, 0, 0.0f);
                }
                if (static_cast<u32>(ac->m_MukiCursorStep - SAC_MUKI_CURSOR_PRESS) <= 1) {
                    if (ac->m_MukiHits[ac->m_MukiCursorHit].m_Panel == nullptr) {
                        // A press on nothing.
                        m_Cursor->changeAnime("AC_SpSkill4_Cursor_Glow_Off", 6, 0, 0.0f);
                        m_Button->changeAnime("AC_Parts_Key_Pressed", 2, 0, 0.0f);
                        m_Button->changeAnime("AC_Parts_Key_Glow_Off", 6, 0, 0.0f);
                    } else {
                        m_PressTimer = 14.0f;
                        m_Cursor->changeAnime("AC_SpSkill4_Cursor_Glow", 6, 0, 0.0f);
                        m_Button->changeAnime("AC_Parts_Key_Pressed", 2, 0, 0.0f);
                        m_Button->changeAnime("AC_Parts_Key_Glow", 6, 0, 0.0f);
                    }
                } else if (m_PressTimer <= 0.0f) {
                    m_Cursor->changeAnime("AC_SpSkill4_Cursor_Glow_Off", 6, 0, 0.0f);
                    m_Button->changeAnime("AC_Parts_Key_Default", 2, 0, 0.0f);
                    m_Button->changeAnime("AC_Parts_Key_Glow_Off", 6, 0, 0.0f);
                } else {
                    m_PressTimer -= pouch::g_PouchData->fieldTimeStep;
                }
            } else {
                m_Cursor->hide();
            }
        }
    }
    UIBase::draw();
}

/** Opens the display when the game starts, and sends the panels out when it ends. */
void UIMuki::start() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    snd::se::Play("", "SE_BTL_CMN_Sp_Mukimuki_Meter_In", snd::Fade(0.0f), 0.0f, 1.0f);
    m_Base->changeAnime("AC_SpSkill4_Layout_Gauge_In", 1, 0, 0.0f);
    m_Base->changeAnime("AC_SpSkill4_Layout_Point_In", 2, 0, 0.0f);
    m_Base->changeAnime("AC_SpSkill4_Layout_Gauge_Attack_Up", 0, 0, 0.0f);
    m_Base->setAnimeFrame(0.0f, 0);
    m_Base->setAnimeSpeed(0.0f, 0);
    m_Base->changeAnime("AC_SpSkill4_Layout_Gauge_Defense_Up", 3, 0, 0.0f);
    m_Base->setAnimeFrame(0.0f, 3);
    m_Base->setAnimeSpeed(0.0f, 3);
    m_Base->show();
    for (s32 i = 0; i < MUKI_TARGET_POINT_MAX; i++) {
        m_Panels[i]->changeAnime("AC_SpSkill4_TargetStar_Icon_Type", 0, 0, 0.0f);
        m_Panels[i]->setAnimeFrame(0.0f, 0);
        m_Panels[i]->setAnimeSpeed(0.0f, 0);
        m_Panels[i]->hide();
    }
    m_Cursor->changeAnime("AC_SpSkill4_Cursor_Default", 2, 0, 0.0f);
    m_Cursor->hide();
    m_Base->setFollow("Lct_Key", m_Button, false);
    m_Button->changeAnime("AC_Parts_Key_Type", 0, 0, 0.0f);
    m_Button->setAnimeFrame(0.0f, 0);
    m_Button->setAnimeSpeed(0.0f, 0);
    m_Button->changeAnime("AC_Parts_Key_Default", 2, 0, 0.0f);
    m_Button->changeAnime("AC_Parts_Key_Glow_Off", 6, 0, 0.0f);
    m_Button->show();
    m_State = MUKI_STATE_SHOWN;
}

/** Ends the game: the squares close (except one that was just hit) and the cursor disappears. */
void UIMuki::end() {
    m_Base->changeAnime("AC_SpSkill4_Layout_Point_Out", 2, 0, 0.0f);
    for (s32 i = 0; i < MUKI_TARGET_POINT_MAX; i++) {
        if (std::strcmp(m_Panels[i]->getAnimeName(1), "AC_SpSkill4_TargetStar_Hit") != 0) {
            m_Panels[i]->changeAnime("AC_SpSkill4_TargetStar_Out", 1, 0, 0.0f);
        }
    }
    m_Cursor->hide();
    m_State = MUKI_STATE_END;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIMuki::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
