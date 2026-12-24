// The explanation window of the action commands.

#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIHelpAC::~UIHelpAC() {}

/** Loads the window. */
void UIHelpAC::entry() {
    m_State = HELP_AC_STATE_NONE;
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
    m_Explain = new UILayer(m_Manager);
    addChild(m_Explain);
    m_Explain->load("Command_Explain", "ui/battle", "Command_Explain");
    UIBase::entry();
}

/** Frees the window. */
void UIHelpAC::release() {
    UIBase::release();
    m_Layout = nullptr;
    m_Explain = nullptr;
}

/** Closes the window when its time is over, and hides it once it has slid out. */
void UIHelpAC::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == HELP_AC_STATE_TIMED) {
        if (m_Timer > 0.0f) {
            m_Timer -= pouch::g_PouchData->fieldTimeStep;
        } else {
            m_Explain->changeAnime("Command_Explain_Out", 0, 0, 0.0f);
            m_State = HELP_AC_STATE_END;
        }
    } else if (m_State == HELP_AC_STATE_END) {
        if (m_Explain->isAnimeLooped(0)) {
            hide();
            m_State = HELP_AC_STATE_NONE;
        }
    }
}

/** Prints the explanation g_ACHelpDisp holds, with the action command master's title while he teaches. */
void UIHelpAC::draw() {
    if (m_State == HELP_AC_STATE_END) {
        if (g_ACHelpDisp.m_Message != nullptr) {
            m_Explain->show();
            m_Explain->setTextLines(g_ACHelpDisp.m_Message, "Txt_Explan", TEXT_FLAG_BLACK | TEXT_FLAG_TOP_LEFT, 1.0f);
            if ((g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) &&
                g_ACHelpDisp.m_State != ACHELP_STATE_LIST_PARTY) {
                m_Explain->setText("ACtatsujin_Explain_00", "Txt_Explain_ACmaster", TEXT_FLAG_BLACK | TEXT_FLAG_LEFT,
                                   1.0f);
            }
        }
    } else if (m_State == HELP_AC_STATE_SHOWN) {
        if (g_ACHelpDisp.m_Message != nullptr) {
            m_Explain->show();
            m_Explain->setTextLines(g_ACHelpDisp.m_Message, "Txt_Explan", TEXT_FLAG_BLACK | TEXT_FLAG_TOP_LEFT, 1.0f);
            if ((g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER) &&
                g_ACHelpDisp.m_State != ACHELP_STATE_LIST_PARTY) {
                m_Explain->setText("ACtatsujin_Explain_00", "Txt_Explain_ACmaster", TEXT_FLAG_BLACK | TEXT_FLAG_LEFT,
                                   1.0f);
            }
        }
    }
    UIBase::draw();
}

/** Shows the window. */
void UIHelpAC::show() {
    UIBase::show();
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
    m_Explain->show();
}

/** Hides the window. */
void UIHelpAC::hide() {
    UIBase::hide();
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
    m_Explain->hide();
}

/** Opens the window (BattleAcHelpMain). */
void UIHelpAC::start() {
    m_Visible = true;
    m_Position = math::Vec3();
    m_Layout->m_Position = math::Vec3();
    m_Layout->show();
    m_Layout->hideLocator("Num_Audience");
    m_Layout->changeAnime("Command_Layout_Wdw_Audience_Out", 0, 0, 0.0f);
    m_Layout->setAnimeFrame(999.0f, 0);
    m_Layout->setFollow("Lct_Explain", m_Explain, false);
    // The action command master's explanation, except in the lists of partners and special moves.
    if (!(g_BattleWork->m_BattleFlags & BATTLE_FLAG_AC_MASTER)) {
        m_Explain->changeAnime("Command_Explain_Type_Default", 1, 0, 0.0f);
    } else if (g_ACHelpDisp.m_State == ACHELP_STATE_LIST_PARTY) {
        m_Explain->changeAnime("Command_Explain_Type_Default", 1, 0, 0.0f);
    } else if (g_ACHelpDisp.m_State == ACHELP_STATE_LIST_SPECIAL) {
        m_Explain->changeAnime("Command_Explain_Type_Default", 1, 0, 0.0f);
    } else {
        m_Explain->changeAnime("Command_Explain_Type_ACmaster", 1, 0, 0.0f);
    }
    m_Explain->changeAnime("Command_Explain_In", 0, 0, 0.0f);
    m_Explain->show();
    m_State = HELP_AC_STATE_SHOWN;
}

/** Once the layouts are loaded, creates their locators and hides them. */
void UIHelpAC::setup() {
    if (m_Layout->isReady() && m_Explain->isReady()) {
        m_Layout->createLocator("Lct_Explain");
        m_Layout->createLocator("Num_Audience");
        m_Layout->hide();
        m_Explain->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIHelpAC::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
