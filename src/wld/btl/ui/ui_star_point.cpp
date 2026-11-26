// The star points gained in the battle (unit wld/btl/ui/ui_star_point, 0x71007dc608).

#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIStarPoint::~UIStarPoint() {}

void UIStarPoint::entry() {
    m_State = STAR_POINT_STATE_NONE;
    m_Base = new UILayer(m_Manager);
    addChild(m_Base);
    m_Base->load("Command_Layout", "ui/battle", "Command_Layout");
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = new UILayer(m_Manager);
        addChild(m_Stars[i].m_Layer);
        m_Stars[i].m_Layer->load("star", "ui/battle", "Sp");
    }
    UIBase::entry();
}

void UIStarPoint::release() {
    UIBase::release();
    m_Base = nullptr;
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer = nullptr;
    }
}

void UIStarPoint::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
    if (m_State == STAR_POINT_STATE_READY) {
        BattleWork* work = g_BattleWork;
        // The shown count moves one point toward the gained points every four frames.
        if (work->m_StoredExp > work->m_ShownExp) {
            work->m_ExpCountTime += pouch::g_PouchData->fieldTimeStep;
            if (work->m_ExpCountTime >= 4.0f) {
                work->m_ShownExp++;
            }
        } else if (work->m_StoredExp < work->m_ShownExp) {
            work->m_ExpCountTime += pouch::g_PouchData->fieldTimeStep;
            if (work->m_ExpCountTime >= 4.0f) {
                work->m_ShownExp--;
            }
        }
    }
}

void UIStarPoint::show() {
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->show();
}

void UIStarPoint::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    m_Base->hide();
    m_Stars[0].m_Layer->hide();
    m_Stars[1].m_Layer->hide();
    m_Stars[2].m_Layer->hide();
    m_Stars[3].m_Layer->hide();
    m_Stars[4].m_Layer->hide();
    m_Stars[5].m_Layer->hide();
    m_Stars[6].m_Layer->hide();
    m_Stars[7].m_Layer->hide();
    m_Stars[8].m_Layer->hide();
    m_Stars[9].m_Layer->hide();
    m_Stars[10].m_Layer->hide();
    m_Stars[11].m_Layer->hide();
    m_Stars[12].m_Layer->hide();
    m_Stars[13].m_Layer->hide();
    m_Stars[14].m_Layer->hide();
    m_Stars[15].m_Layer->hide();
    m_Stars[16].m_Layer->hide();
    m_Stars[17].m_Layer->hide();
    m_Stars[18].m_Layer->hide();
    m_Stars[19].m_Layer->hide();
    m_State = STAR_POINT_STATE_READY;
}

void UIStarPoint::setup() {
    if (!m_Base->isReady()) {
        return;
    }
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        if (!m_Stars[i].m_Layer->isReady()) {
            return;
        }
    }
    m_Base->createLocator("Lct_StarpointS_1");
    m_Base->createLocator("Lct_StarpointS_2");
    m_Base->createLocator("Lct_StarpointL_1");
    m_Base->createLocator("Lct_StarpointL_2");
    m_Base->createLocator("Lct_StarpointL_3");
    m_Base->createLocator("Num_Audience");
    m_Base->hide();
    for (s32 i = 0; i < STAR_POINT_STAR_MAX; i++) {
        m_Stars[i].m_Layer->hide();
    }
    m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->m_Position = math::Vec3(0.0f, 0.0f, 0.0f);
    m_Base->hideLocator("Num_Audience");
    m_Base->show();
    m_State = STAR_POINT_STATE_READY;
    m_Ready = true;
}

const UIType* UIStarPoint::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
