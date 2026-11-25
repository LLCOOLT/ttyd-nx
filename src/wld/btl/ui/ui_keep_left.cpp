// The display of an action command that holds the stick to the left (unit wld/btl/ui/ui_keep_left, 0x71007e57dc).

#include "wld/btl/ui/ui_keep_left.h"

#include "wld/btl/ac.h"
#include "wld/btl/battle.h"

namespace wld {
namespace btl {
namespace ui {

UIKeepLeft::~UIKeepLeft() {}

void UIKeepLeft::entry() {
    if (isEntried()) {
        return;
    }
    m_State = KEEP_LEFT_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("base", "ui/battle", "AC_Layout");
    m_Hammer = new UILayer(m_Manager);
    addChild(m_Hammer);
    m_Hammer->load("button", "ui/battle", "AC_Hammer");
    m_Points[0].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[0].m_Layer);
    m_Points[0].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[1].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[1].m_Layer);
    m_Points[1].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[2].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[2].m_Layer);
    m_Points[2].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[3].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[3].m_Layer);
    m_Points[3].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[4].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[4].m_Layer);
    m_Points[4].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[5].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[5].m_Layer);
    m_Points[5].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[6].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[6].m_Layer);
    m_Points[6].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[7].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[7].m_Layer);
    m_Points[7].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Points[8].m_Layer = new UILayer(m_Manager);
    addChild(m_Points[8].m_Layer);
    m_Points[8].m_Layer->load("point", "ui/battle", "AC_Parts_Smalllight");
    m_Star = new UILayer(m_Manager);
    addChild(m_Star);
    m_Star->load("star", "ui/battle", "AC_Parts_Redstar");
    m_Stick = new UILayer(m_Manager);
    addChild(m_Stick);
    m_Stick->load("stick", "ui/battle", "AC_Parts_Stick");
    m_Check = new UILayer(m_Manager);
    addChild(m_Check);
    m_Check->load("check", "ui/battle", "AC_Parts_Check");
    UIBase::entry();
}

void UIKeepLeft::release() {
    if (isEntried()) {
        UIBase::release();
    }
}

void UIKeepLeft::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == KEEP_LEFT_STATE_SHOWN) {
        // No light before the stick is held; while it is held, the last one the work has lit.
        s32 point = -1;
        s32 timer = g_BattleWork->m_AC->m_Timer;
        if (!(timer == 99 || timer == 100 || timer == 1000)) {
            if (timer != 1001) {
                return;
            }
            point = g_BattleWork->m_AC->m_KeepLeftLights - 1;
        }
        m_LitPoint = point;
    } else if (m_State == KEEP_LEFT_STATE_END) {
        if (m_Base->isAnimeLooped(0)) {
            hide();
            m_State = KEEP_LEFT_STATE_NONE;
        }
    }
}

void UIKeepLeft::show() {}

void UIKeepLeft::hide() {
    m_Base->clearFollowAll();
    m_Hammer->clearFollowAll();
    m_Points[0].m_Layer->clearFollowAll();
    m_Points[1].m_Layer->clearFollowAll();
    m_Points[2].m_Layer->clearFollowAll();
    m_Points[3].m_Layer->clearFollowAll();
    m_Points[4].m_Layer->clearFollowAll();
    m_Points[5].m_Layer->clearFollowAll();
    m_Points[6].m_Layer->clearFollowAll();
    m_Points[7].m_Layer->clearFollowAll();
    m_Points[8].m_Layer->clearFollowAll();
    m_Base->hide();
    m_Hammer->hide();
    m_Points[0].m_Layer->hide();
    m_Points[1].m_Layer->hide();
    m_Points[2].m_Layer->hide();
    m_Points[3].m_Layer->hide();
    m_Points[4].m_Layer->hide();
    m_Points[5].m_Layer->hide();
    m_Points[6].m_Layer->hide();
    m_Points[7].m_Layer->hide();
    m_Points[8].m_Layer->hide();
    m_Star->hide();
    m_Stick->hide();
    m_Check->hide();
}

void UIKeepLeft::setup() {
    if (m_Base->isReady() && m_Hammer->isReady() && m_Points[0].m_Layer->isReady() && m_Points[1].m_Layer->isReady() && m_Points[2].m_Layer->isReady() && m_Points[3].m_Layer->isReady() && m_Points[4].m_Layer->isReady() && m_Points[5].m_Layer->isReady() && m_Points[6].m_Layer->isReady() && m_Points[7].m_Layer->isReady() && m_Points[8].m_Layer->isReady() && m_Star->isReady() && m_Stick->isReady() && m_Check->isReady()) {
        m_Base->createLocator("Lct_Hammer");
        m_Hammer->createLocator("Lct_Smalllight_3_1");
        m_Hammer->createLocator("Lct_Smalllight_3_2");
        m_Hammer->createLocator("Lct_Smalllight_3_3");
        m_Hammer->createLocator("Lct_Redstar_3");
        m_Hammer->createLocator("Lct_Smalllight_4_1");
        m_Hammer->createLocator("Lct_Smalllight_4_2");
        m_Hammer->createLocator("Lct_Smalllight_4_3");
        m_Hammer->createLocator("Lct_Smalllight_4_4");
        m_Hammer->createLocator("Lct_Redstar_4");
        m_Hammer->createLocator("Lct_Smalllight_6_1");
        m_Hammer->createLocator("Lct_Smalllight_6_2");
        m_Hammer->createLocator("Lct_Smalllight_6_3");
        m_Hammer->createLocator("Lct_Smalllight_6_4");
        m_Hammer->createLocator("Lct_Smalllight_6_5");
        m_Hammer->createLocator("Lct_Smalllight_6_6");
        m_Hammer->createLocator("Lct_Redstar_6");
        m_Hammer->createLocator("Lct_Smalllight_9_1");
        m_Hammer->createLocator("Lct_Smalllight_9_2");
        m_Hammer->createLocator("Lct_Smalllight_9_3");
        m_Hammer->createLocator("Lct_Smalllight_9_4");
        m_Hammer->createLocator("Lct_Smalllight_9_5");
        m_Hammer->createLocator("Lct_Smalllight_9_6");
        m_Hammer->createLocator("Lct_Smalllight_9_7");
        m_Hammer->createLocator("Lct_Smalllight_9_8");
        m_Hammer->createLocator("Lct_Smalllight_9_9");
        m_Hammer->createLocator("Lct_Redstar_9");
        m_Hammer->createLocator("Lct_Stick");
        m_Star->createLocator("Export");
        m_Base->hide();
        m_Hammer->hide();
        m_Points[0].m_Layer->hide();
        m_Points[1].m_Layer->hide();
        m_Points[2].m_Layer->hide();
        m_Points[3].m_Layer->hide();
        m_Points[4].m_Layer->hide();
        m_Points[5].m_Layer->hide();
        m_Points[6].m_Layer->hide();
        m_Points[7].m_Layer->hide();
        m_Points[8].m_Layer->hide();
        m_Star->hide();
        m_Stick->hide();
        m_Check->hide();
        m_Ready = true;
    }
}

const UIType* UIKeepLeft::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
