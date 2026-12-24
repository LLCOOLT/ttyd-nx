// The HP gauges shown over the enemies.

#include <cstring>

#include "gfx/cam/viewproj.h"
#include "math/interp.h"
#include "script/game.h"
#include "ui/hud/monosiri.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/constants.h"
#include "wld/manager.h"
#include "wld/gfx_obj.h"

namespace wld {
namespace btl {
namespace ui {

UIEnemyHP::UIEnemyHP(Manager* manager) : UIBase(manager), m_State(0) {}

UIEnemyHP::~UIEnemyHP() {}

/** Loads the sixteen gauges. */
void UIEnemyHP::entry() {
    m_State = 0;
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Written = false;
        m_Gauges[i].m_WrittenHp = -1;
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

/** Frees the gauges. */
void UIEnemyHP::release() {
    UIBase::release();
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Model = nullptr;
    }
}

/** Readies the gauges once they are loaded. */
void UIEnemyHP::update() {
    UIBase::update();
    if (!m_Ready) {
        setup();
    }
}

/** Does nothing: each gauge is shown on its own. */
void UIEnemyHP::show() {}

/** Hides all gauges. */
void UIEnemyHP::hide() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Model->hide();
    }
}

/** Once the layouts are loaded, hides them. */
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

/** Places a gauge over each enemy that shows its HP. */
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
        {
            // In a block of their own: turn and power share their place on the stack with screen and world.
            s32 turn;
            s32 power;
            unit->getStatus(STATUS_DEAD, &turn, &power);
            if (turn != 0) {
                continue;
            }
        }
        // Without bit 1 of the pose flags only the units already tattled show their HP.
        if (!(g_BattleWork->m_BadgeEquippedFlags & BATTLE_BADGE_HP_MIERU) &&
            !::ui::hud::IsMonosiriDone(g_BattleWork->m_Units[id])) {
            continue;
        }
        if (unit->m_Attribute & unit::UNITATTR_HPGaugeOff) {
            continue;
        }
        s32 slot = index++;
        UIEnemyHPGauge& gauge = m_Gauges[slot];
        UILayer*& model = gauge.m_Model;
        // While the command menu is open every enemy's gauge shows (GameCube CMD_MENU_ENEMY_HP), else the
        // units just hit.
        if (!(g_BattleWork->m_Command->m_Flags & COMMAND_FLAG_OPENED) &&
            !(unit->m_UnitFlags & unit::UNITFLAG_HPDamageGaugeDisp)) {
            continue;
        }
        // Battle flag 0x40 places the gauges at the units' home positions.
        // Declared first so its slot sits above world's; zeroed again before the projection.
        math::Vec3 screen;
        math::Vec3 pos;
        if (g_BattleWork->m_BattleFlags & BATTLEFLAG_COMMAND) {
            // Lane by lane: the two loads stay in their own branches (no select of addresses).
            pos.set_x(unit->m_HomePosition.get_x());
            pos.set_y(unit->m_HomePosition.get_y());
            pos.set_z(unit->m_HomePosition.get_z());
        } else {
            pos = unit->m_Position;
        }
        pos.set_x(pos.get_x() + unit->m_HPGaugeOffsetX);
        pos.set_y(pos.get_y() + unit->m_HPGaugeOffsetY);
        if (unit->m_Attribute & unit::UNITATTR_Ceil) {
            pos.set_y(pos.get_y() - unit->m_Height * unit->m_StatusMg);
        }
        math::Vec3 world = pos * g_DispScale;
        screen = math::Vec3(0.0f, 0.0f, 0.0f);
        math::Vec3 screenPos(0.0f, 0.0f, 0.0f);
        if (g_Wld->m_GfxObj->m_Scenes[1].m_Camera3d->calcScreenPos(&screen, world)) {
            screenPos = math::Vec3(screen.get_x() * 1920.0f * 0.5f, screen.get_y() * 1080.0f * 0.5f, 0.0f);
        }
        // The gauge of a damage display fades in over its first 20 frames.
        s32 alpha;
        if ((unit->m_UnitFlags & unit::UNITFLAG_HPDamageGaugeDisp) &&
            (unit->m_HpGaugeFlags & unit::HPGAUGEFLAG_LAST_ATTACK) && unit->m_HpGaugeDelayTimer < 20.0f) {
            alpha = static_cast<s32>(IntplValue(0.0f, 255.0f, math::MOVE_TYPE_LINEAR,
                                                static_cast<s32>(unit->m_HpGaugeDelayTimer), 20, false));
        } else {
            alpha = 0xff;
        }
        f32 rate = (unit->m_HpGaugeMode != 1 || !(unit->m_HpGaugeTimer > 0.0f)) ? unit->m_HpGaugeRateTo
                                                                               : unit->m_HpGaugeRateFrom;
        f32 frame = 1.0f - rate;
        screenPos.set_y(screenPos.get_y() - 20.0f);
        screenPos.set_z(-60.0f);
        model->m_Position.Set(screenPos.get_x(), screenPos.get_y(), screenPos.get_z());
        model->setAnimeFrame(frame * 100.0f, 0);
        const char* anime = model->getAnimeName(1);
        if (alpha == 0xff) {
            if (std::strcmp(anime, "Gauge_EnemyHP_Out") == 0) {
                model->changeAnime("Gauge_EnemyHP_In", 1, 0, 0.0f);
            }
            model->show();
        } else {
            if (std::strcmp(anime, "Gauge_EnemyHP_In") == 0) {
                model->changeAnime("Gauge_EnemyHP_Out", 1, 0, 0.0f);
            }
            if (!model->isAnimeLooped(1)) {
                model->show();
            }
        }
        // The number is written again when the HP changed.
        s32 last = gauge.m_WrittenHp;
        gauge.m_WrittenHp = g_BattleWork->m_Units[id]->m_Hp;
        if (last != gauge.m_WrittenHp || !gauge.m_Written) {
            gauge.m_Written = true;
            model->setText("Battle__EnemyHP", g_BattleWork->m_Units[id]->m_Hp, gauge.m_Text, 0x100,
                                   "Txt_Num_HP", 0x10020, 1.0f);
            model->setText("Battle__EnemyHP", g_BattleWork->m_Units[id]->m_Hp, gauge.m_Text, 0x100,
                                   "Txt_Num_HP_Thickness", 0x10020, 1.0f);
        }
    }
}

/** Takes the gauges away. */
void UIEnemyHP::end() {
    m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    for (s32 i = 0; i < ENEMY_HP_GAUGE_MAX; i++) {
        m_Gauges[i].m_Model->hide();
    }
    m_State = 2;
}

/** The object's kind, by which Manager::getUI finds it. */
const UIType* UIEnemyHP::getType() {
    return GetStaticType();
}

}  // namespace ui
}  // namespace btl
}  // namespace wld
