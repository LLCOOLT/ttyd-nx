// The window that shows the battle's button assignment.

#include "wld/btl/audience/constants.h"
#include "wld/btl/ui/ui.h"

#include <cstring>

#include "pouch/pouch.h"
#include "wld/btl/audience.h"
#include "wld/btl/battle.h"
#include "wld/btl/battle_set_data.h"

namespace wld {
namespace btl {
namespace ui {

UIKeyAssign::~UIKeyAssign() {}

/** Loads the window. */
void UIKeyAssign::entry() {
    m_State = KEY_ASSIGN_STATE_NONE;
    m_Layout = new UILayer(m_Manager);
    addChild(m_Layout);
    m_Layout->load("Command_Layout", "ui/battle", "Command_Layout");
    UIBase::entry();
}

/** Frees the window. */
void UIKeyAssign::release() {
    UIBase::release();
    m_Layout = nullptr;
}

/** Hides the window once it has slid out. */
void UIKeyAssign::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == KEY_ASSIGN_STATE_END && m_Layout->isAnimeLooped(0)) {
        hide();
        m_State = KEY_ASSIGN_STATE_NONE;
    }
}

/**
 * Prints the button help of page m_Page. The first page names Tattle only where it can be used: not in the battle
 * with the fake Mario or in gra_00_01_off_1, not without Goombella in the party (unless Mario is in his shadow mode),
 * and not while the audience is away.
 */
void UIKeyAssign::draw() {
    if (static_cast<u32>(m_State - KEY_ASSIGN_STATE_SHOWN) < 2) {
        m_Layout->show();
        if (m_Page != 0) {
            m_Layout->setText("Battle_KeyAssign_2", "Txt_KeyAssign", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
        } else if (!g_BattleWork->m_UIManager->getUI<UIHelpAC>()->isShow()) {
            const char* group = g_BattleWork->m_FieldBattleInfo->m_SetData->m_Group->m_Id;
            if (std::strcmp(group, "jin_01_faker_mario") == 0 || std::strcmp(group, "gra_00_01_off_1") == 0 ||
                ((!pouch::g_PouchData->party[pouch::PARTY_CHRISTINE].joined ||
                  pouch::g_PouchData->party[pouch::PARTY_CHRISTINE].away) &&
                 !pouch::g_PouchData->kagemarioMode) ||
                (g_BattleWork->m_Audience->m_BaseFlags & (audience::BATTLE_AUDIENCEBASE_FLAG_SAC_LECTURE |
                                                          audience::BATTLE_AUDIENCEBASE_FLAG_AUDIENCE_LECTURE)) != 0) {
                m_Layout->setText("Battle_KeyAssign_1_MonosiriOff", "Txt_KeyAssign", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT,
                                  1.0f);
                m_Layout->changeAnime("Command_Layout_KeyAssign_S", 0, 0, 0.0f);
            } else {
                m_Layout->setText("Battle_KeyAssign_1", "Txt_KeyAssign", TEXT_FLAG_BLACK | TEXT_FLAG_RIGHT, 1.0f);
                m_Layout->changeAnime("Command_Layout_KeyAssign_L", 0, 0, 0.0f);
            }
        }
    }
    UIBase::draw();
}

/** Shows the window. */
void UIKeyAssign::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Layout->show();
}

/** Hides the window. */
void UIKeyAssign::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Layout->hide();
}

/** Once the layout is loaded, creates its locator and hides it. */
void UIKeyAssign::setup() {
    if (m_Layout->isReady()) {
        m_Layout->createLocator("Num_Audience");
        m_Layout->hide();
        m_Ready = true;
    }
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIKeyAssign::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
