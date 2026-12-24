// The display of Art Attack's drawing.

#include "wld/btl/ui/ui_scissor.h"

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"

namespace wld {
namespace btl {
namespace ui {

UIScissor::~UIScissor() {}

/** Loads the stick, the cursor and its trail. */
void UIScissor::entry() {
    if (isEntried()) {
        return;
    }
    m_State = SCISSOR_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_SpSkill5_Layout");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Cursors[0] = new UILayer(m_Manager);
    addChild(m_Cursors[0]);
    m_Cursors[0]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    m_Cursors[1] = new UILayer(m_Manager);
    addChild(m_Cursors[1]);
    m_Cursors[1]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    m_Cursors[2] = new UILayer(m_Manager);
    addChild(m_Cursors[2]);
    m_Cursors[2]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    m_Cursors[3] = new UILayer(m_Manager);
    addChild(m_Cursors[3]);
    m_Cursors[3]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    m_Cursors[4] = new UILayer(m_Manager);
    addChild(m_Cursors[4]);
    m_Cursors[4]->load("stick", "ui/battle", "AC_SpSkill5_Cursor");
    UIBase::entry();
}

/** Frees the display. */
void UIScissor::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

/** Shows the stick once the cursor can be moved. */
void UIScissor::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == SCISSOR_STATE_SHOWN) {
        // The stick is shown once the cursor can be moved.
        if (g_BattleWork->m_AC->m_ScissorStarStone.m_Step < SAC_SCISSOR_STAR_STONE_DRAW) {
            m_Base->hide();
            m_Stick->hide();
        } else {
            m_Base->show();
            m_Stick->show();
        }
    }
}

/** Draws the cursor with its trail behind it. */
void UIScissor::draw() {
    if (m_State == SCISSOR_STATE_SHOWN) {
        ACWork* ac = g_BattleWork->m_AC;
        if ((ac->m_ScissorStickX != 0.0f || ac->m_ScissorStickY != 0.0f) &&
            ac->m_ScissorStarStone.m_Step == SAC_SCISSOR_STAR_STONE_DRAW) {
            m_Stick->changeAnime("AC_Parts_Stick_Glow", 2, 0, 0.0f);
        } else {
            m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
        }
        if (ac->m_ResultAC != 0) {
            for (s32 i = 0; i < SCISSOR_CURSOR_COUNT; i++) {
                m_Cursors[i]->changeAnime("SpSkill5_Cursor_Glow_Off", 2, 0, 0.0f);
            }
        } else if (ac->m_ScissorStarStone.m_Step < SAC_SCISSOR_STAR_STONE_DRAW) {
            for (s32 i = 0; i < SCISSOR_CURSOR_COUNT; i++) {
                m_Cursors[i]->changeAnime("SpSkill5_Cursor_Glow_Off", 2, 0, 0.0f);
            }
        } else {
            UIModel* cursor0 = m_Cursors[0];
            // FAKE: changeAnime called through the vtable by hand, with an empty asm before it: the compiler would
            // share the lookup between the three arms.
            using ChangeAnimeFn = void (*)(UIModel*, const char*, s32, s32, f32);
            struct alignas(16) VTablePtr {
                ChangeAnimeFn* ptr;
            };
            ChangeAnimeFn fn = reinterpret_cast<VTablePtr*>(cursor0)->ptr[14];
            const char* s = "SpSkill5_Cursor_Glow";
            // FAKE: an empty asm hides `s` from the optimiser.
            asm("" : "+r"(s) : : "d0");
            fn(cursor0, s, 2, 0, 0.0f);
        }
        // The cursor, then the places behind it, each a step further back.
        for (s32 i = 0; i < SCISSOR_CURSOR_COUNT; i++) {
            f32 y;
            f32 x;
            if (i == 0) {
                x = ac->m_ScissorCursorX;
                y = ac->m_ScissorCursorY;
            } else {
                x = ac->m_ScissorTrailX[i - 1];
                y = ac->m_ScissorTrailY[i - 1];
            }
            m_Cursors[i]->m_Position = math::Vec3(x * 2.25f, y * 2.25f, 5.0f - i);
        }
    }
    UIBase::draw();
}

/** Each cursor's fade starts one frame later than the one before it, so the trail fades behind the cursor. */
void UIScissor::open() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->hide();
    m_Base->setFollow("Lct_Stick", m_Stick, false);
    m_Stick->changeAnime("AC_Parts_Stick_Roll", 0, 0, 0.0f);
    m_Stick->changeAnime("AC_Parts_Stick_Glow_Off", 2, 0, 0.0f);
    m_Stick->hide();
    for (s32 i = 0; i < SCISSOR_CURSOR_COUNT; i++) {
        m_Cursors[i]->changeAnime("SpSkill5_Cursor_Transparency", 1, 0, 0.0f);
        m_Cursors[i]->setAnimeSpeed(0.0f, 1);
        m_Cursors[i]->setAnimeFrame(static_cast<f32>(i), 1);
    }
    for (s32 i = 0; i < SCISSOR_CURSOR_COUNT; i++) {
        m_Cursors[i]->show();
    }
    m_State = SCISSOR_STATE_SHOWN;
}

/** Does nothing: open opens the display. */
void UIScissor::show() {}

/** Hides the display. */
void UIScissor::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Stick->hide();
    m_Cursors[0]->hide();
    m_Cursors[1]->hide();
    m_Cursors[2]->hide();
    m_Cursors[3]->hide();
    m_Cursors[4]->hide();
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIScissor::setup() {
    if (m_Base->isReady() && m_Stick->isReady() && m_Cursors[0]->isReady() && m_Cursors[1]->isReady() && m_Cursors[2]->isReady() && m_Cursors[3]->isReady() && m_Cursors[4]->isReady()) {
        m_Base->createLocator("Lct_Stick");
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIScissor::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
