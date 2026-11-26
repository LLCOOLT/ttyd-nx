// The HP gauges shown over the enemies (unit wld/btl/ui/ui_enemy_hp, 0x71007d99b0).

#include "wld/btl/ui/ui.h"

namespace wld {
namespace btl {
namespace ui {

UIEnemyHP::~UIEnemyHP() {}

void UIEnemyHP::entry() {
    m_State = 0;
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Active = false;
        m_Gauges[i].m_UnitId = -1;
    }
    m_Gauges[0].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[0].m_Model);
    m_Gauges[0].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[1].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[1].m_Model);
    m_Gauges[1].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[2].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[2].m_Model);
    m_Gauges[2].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[3].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[3].m_Model);
    m_Gauges[3].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[4].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[4].m_Model);
    m_Gauges[4].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[5].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[5].m_Model);
    m_Gauges[5].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[6].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[6].m_Model);
    m_Gauges[6].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[7].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[7].m_Model);
    m_Gauges[7].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[8].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[8].m_Model);
    m_Gauges[8].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[9].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[9].m_Model);
    m_Gauges[9].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[10].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[10].m_Model);
    m_Gauges[10].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[11].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[11].m_Model);
    m_Gauges[11].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[12].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[12].m_Model);
    m_Gauges[12].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[13].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[13].m_Model);
    m_Gauges[13].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[14].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[14].m_Model);
    m_Gauges[14].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    m_Gauges[15].m_Model = new UILayer(m_Manager);
    addChild(m_Gauges[15].m_Model);
    m_Gauges[15].m_Model->load("base", "ui/battle", "Gauge_EnemyHP");
    UIBase::entry();
}

void UIEnemyHP::release() {
    UIBase::release();
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Model = nullptr;
    }
}

void UIEnemyHP::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

void UIEnemyHP::show() {}

void UIEnemyHP::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Model->hide();
    }
}

void UIEnemyHP::setup() {
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        if (!m_Gauges[i].m_Model->isReady()) {
            return;
        }
    }
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Model->hide();
    }
    m_Ready = true;
}

const UIType* UIEnemyHP::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
