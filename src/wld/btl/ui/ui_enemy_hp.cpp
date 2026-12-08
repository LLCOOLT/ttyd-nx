// The HP gauges shown over the enemies (unit wld/btl/ui/ui_enemy_hp, 0x71007d99b0).

#include <cstring>

#include "gfx/cam/viewproj.h"
#include "script/game.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/manager.h"
#include "wld/gfx_obj.h"

namespace wld {
namespace btl {
namespace unit {
// Whether `unit`'s HP may be shown without the menu asking for it (0x71007902e0; not
// decompiled, name invented: likely whether its kind has been tattled).
bool CheckHpGaugeDisp(BTLUNIT* unit);
}  // namespace unit

namespace ui {

// 0x71007d99b0
UIEnemyHP::UIEnemyHP(Manager* manager) : UIBase(manager), m_State(0) {}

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

// 0x71007db2f0
void UIEnemyHP::draw() {
    UIBase::draw();
    if (m_State != 1) {
        return;
    }
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Model->hide();
    }
    s32 index = 0;
    for (s32 id = 0; id < UNIT_MAX; id++) {
        unit::BTLUNIT* unit = g_BattleWork->m_Units[id];
        if (unit == nullptr) {
            continue;
        }
        s32 turn;
        s32 power;
        unit->getStatus(0x1b, &turn, &power);
        if (turn != 0) {
            continue;
        }
        // FIXME: bit 1 of BattleWork::m_PoseStayFlags lets every unit's HP show.
        if (!(g_BattleWork->m_PoseStayFlags & 2) && !unit::CheckHpGaugeDisp(g_BattleWork->m_Units[id])) {
            continue;
        }
        if (unit->m_Attribute & unit::UNITATTR_HPGaugeOff) {
            continue;
        }
        s32 slot = index++;
        // FIXME: COMMAND_FLAG_OPENED is GameCube TTYD's CMD_MENU_ENEMY_HP (every enemy's HP).
        if (!(g_BattleWork->m_Command->m_Flags & COMMAND_FLAG_OPENED) &&
            !(unit->m_UnitFlags & unit::UNITFLAG_HPDamageGaugeDisp)) {
            continue;
        }
        // FIXME: battle flag 0x40 places the gauges at the units' home positions.
        math::Vec3 pos = (g_BattleWork->m_BattleFlags & 0x40) ? unit->m_HomePosition : unit->m_Position;
        pos.set_x(pos.get_x() + unit->m_HPGaugeOffsetX);
        pos.set_y(pos.get_y() + unit->m_HPGaugeOffsetY);
        if (unit->m_Attribute & unit::UNITATTR_Ceil) {
            pos.set_y(pos.get_y() - unit->m_StatusMg * unit->m_Height);
        }
        math::Vec3 world = pos * g_DispScale;
        math::Vec3 screen(0.0f, 0.0f, 0.0f);
        f32 screenX = 0.0f;
        f32 screenY = 0.0f;
        if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
            screenX = screen.get_x() * 1920.0f * 0.5f;
            screenY = screen.get_y() * 1080.0f * 0.5f;
        }
        // The gauge of a damage display fades in over its first 20 frames.
        s32 alpha;
        if (!(unit->m_UnitFlags & unit::UNITFLAG_HPDamageGaugeDisp) ||
            !(unit->m_HpGaugeFlags & unit::HPGAUGEFLAG_LAST_ATTACK) || unit->m_HpGaugeDelayTimer >= 20.0f) {
            alpha = 0xff;
        } else {
            alpha = static_cast<s32>(IntplValue(0.0f, 255.0f, 0, static_cast<s32>(unit->m_HpGaugeDelayTimer), 20, false));
        }
        f32 rate = (unit->m_HpGaugeMode != 1 || unit->m_HpGaugeTimer <= 0.0f) ? unit->m_HpGaugeRateTo
                                                                               : unit->m_HpGaugeRateFrom;
        UIEnemyHPGauge& gauge = m_Gauges[slot];
        gauge.m_Model->m_Position = math::Vec3(screenX, screenY - 20.0f, -60.0f);
        gauge.m_Model->setAnimeFrame((1.0f - rate) * 100.0f, 0);
        const char* anime = gauge.m_Model->getAnimeName(1);
        if (alpha == 0xff) {
            if (std::strcmp(anime, "Gauge_EnemyHP_Out") == 0) {
                gauge.m_Model->changeAnime("Gauge_EnemyHP_In", 1, 0, 0.0f);
            }
            gauge.m_Model->show();
        } else {
            if (std::strcmp(anime, "Gauge_EnemyHP_In") == 0) {
                gauge.m_Model->changeAnime("Gauge_EnemyHP_Out", 1, 0, 0.0f);
            }
            if (!gauge.m_Model->isAnimeLooped(1)) {
                gauge.m_Model->show();
            }
        }
        // The number is written again when the HP changed.
        s32 last = gauge.m_UnitId;
        gauge.m_UnitId = g_BattleWork->m_Units[id]->m_Hp;
        if (last != gauge.m_UnitId || !gauge.m_Active) {
            gauge.m_Active = true;
            gauge.m_Model->setText("Battle__EnemyHP", g_BattleWork->m_Units[id]->m_Hp, gauge.m_Text, 0x100,
                                   "Txt_Num_HP", 0x10020, 1.0f);
            gauge.m_Model->setText("Battle__EnemyHP", g_BattleWork->m_Units[id]->m_Hp, gauge.m_Text, 0x100,
                                   "Txt_Num_HP_Thickness", 0x10020, 1.0f);
        }
    }
}

// 0x71007db9c8
void UIEnemyHP::end() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Model->hide();
    }
    m_State = 2;
}

const UIType* UIEnemyHP::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
