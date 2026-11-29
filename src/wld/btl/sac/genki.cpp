// The Genki (Sweet Treat and Sweet Feast) special move (unit ui/hud_3): the GameCube release's
// sac_genki.c. Mario throws stars at the falling hearts and flowers to fill the recovery totals.

#include <random>

#include "math/random.h"
#include "pouch/pouch.h"
#include "wld/btl/ac.h"
#include "wld/btl/battle.h"
#include "wld/btl/sac/sac.h"
#include "wld/btl/ui/ui.h"
#include "wld/btl/ui/ui_genki.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"

namespace wld {
namespace btl {
namespace ui {

// 0x71004d0160
template <>
UIGenki* Manager::getUI<UIGenki>() {
    return DynamicCast<UIGenki>(m_UIs[UI_INDEX_GENKI].get());
}

}  // namespace ui

namespace sac {

namespace {

// Steps a shown total one toward its score, lighting its blink while it moves.
inline void StepDisp(f32& disp, s32 score, f32& blink) {
    if (static_cast<f32>(score) < disp) {
        blink = 60.0f;
        disp -= 1.0f;
    }
    if (disp < static_cast<f32>(score)) {
        blink = 60.0f;
        disp += 1.0f;
    }
}

}  // namespace

// 0x71004cb9f0
s32 MainGenki(bool first, s32 partyId, s32 mode) {
    ACWork* ac = g_BattleWork->m_AC;
    if (first) {
        // The work is cleared, the time limit and the shot slots are read for the mode.
        ac->m_GenkiWeaponNum = 0;
        ac->m_GenkiStep = 0;
        ac->m_GenkiMode = 0;
        ac->m_GenkiHp = 0;
        ac->m_GenkiPhp = 0;
        ac->m_GenkiFp = 0;
        ac->m_GenkiTable = nullptr;
        ac->m_GenkiPartyId = partyId;
        ac->m_GenkiMode = mode;
        ac->m_GenkiTimeLeft = GetParam("SAC_GENKIGENKI_TIME_LIMIT");
        ac->m_GenkiHpDisp = 0.0f;
        ac->m_GenkiPhpDisp = 0.0f;
        ac->m_GenkiFpDisp = 0.0f;
        ac->m_GenkiWeaponNum = static_cast<s32>(
            GetParam(ac->m_GenkiMode != 0 ? "SAC_SUPER_GENKI_WEAPON_MAX" : "SAC_GENKIGENKI_WEAPON_MAX"));
        // TODO: the deck of drops (0x71004cbd48 to 0x71004cc3e4): the counts of each kind
        // (SAC_GENKIGENKI_MARIO_HEART_NUM, _MARIO_PARTY_NUM, _FLOWER_NUM, _POISON_KINOKO_NUM, or the
        // SAC_SUPER_GENKI_* ones with their DEKA variants), the partner's hearts given to Mario
        // without a partner, the deck's size kept at 0x7100ed1f48, filled and shuffled.
        s32 size = 0;
        ac->m_GenkiTable = static_cast<s32*>(g_BattleAllocator.Allocate(size * sizeof(s32), 0x20));
        // Each shot slot gets its star and the star's three trail copies, out of sight.
        for (s32 i = 0; i < SAC_GENKI_WEAPON_MAX; i++) {
            SacGenkiWeapon& weapon = ac->m_GenkiWeapons[i];
            weapon.m_Model = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, false);
            weapon.m_Trails[0] = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, true);
            weapon.m_Trails[1] = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, true);
            weapon.m_Trails[2] = CreateStarModel(0.0f, -1000.0f, 0.0f, 1.0f, i, true);
        }
        ac->m_GenkiTableIndex = 0;
        ac->m_ResultAC = 0;
        g_BattleWork->m_UIManager->getUI<ui::UIGenki>()->open();
        ac = g_BattleWork->m_AC;
    }
    StepDisp(ac->m_GenkiHpDisp, ac->m_GenkiHp, ac->m_GenkiHpBlink);
    StepDisp(ac->m_GenkiPhpDisp, ac->m_GenkiPhp, ac->m_GenkiPhpBlink);
    StepDisp(ac->m_GenkiFpDisp, ac->m_GenkiFp, ac->m_GenkiFpBlink);
    // TODO: the rest of the step (0x71004cc5a0 to 0x71004d015c): the GameCube release's
    // main_base, main_mario, main_target, main_weapon and main_object for each slot and drop,
    // and main_star for the stars (GenkiWeaponEntry throws a star); the game never finishes
    // itself.
    return 0;
}

// 0x71004d0260
void GenkiEnd() {
    ACWork* ac = g_BattleWork->m_AC;
    ui::UIGenki* ui = g_BattleWork->m_UIManager->getUI<ui::UIGenki>();
    ui->m_HealIcons[1]->changeAnime("AC_SpSkill1_6_HealIcon_Out", 3, 0, 0.0f);
    ui->m_HealIcons[0]->changeAnime("AC_SpSkill1_6_HealIcon_Out", 3, 0, 0.0f);
    if (ui->m_HasParty) {
        ui->m_HealIcons[2]->changeAnime("AC_SpSkill1_6_HealIcon_Out", 3, 0, 0.0f);
    }
    ui->m_State = ui::GENKI_STATE_END;
    for (s32 i = 0; i < SAC_GENKI_STAR_MAX; i++) {
        DeleteModel(ac->m_GenkiStars[i].m_Model);
    }
    // A slot's trail goes with its star.
    for (s32 i = 0; i < SAC_GENKI_WEAPON_MAX; i++) {
        SacGenkiWeapon& weapon = ac->m_GenkiWeapons[i];
        unit::Model* model = weapon.m_Model.get();
        if (model == nullptr) {
            continue;
        }
        model->attach();
        weapon.m_Model.reset();
        DeleteModel(weapon.m_Trails[0]);
        DeleteModel(weapon.m_Trails[1]);
        DeleteModel(weapon.m_Trails[2]);
    }
    if (ac->m_GenkiTable != nullptr) {
        g_BattleAllocator.Free(ac->m_GenkiTable);
    }
}

// 0x71004d0700
void GenkiWeaponEntry() {
    ACWork* ac = g_BattleWork->m_AC;
    unit::BTLUNIT* mario = g_BattleWork->getMario();
    unit::UNITPARTS* body = mario->getBodyParts();
    // A random idle slot is armed with a 7-frame delay, and Mario throws.
    s32 count = 0;
    s32 free[SAC_GENKI_WEAPON_MAX];
    for (s32 i = 0; i < ac->m_GenkiWeaponNum; i++) {
        if (ac->m_GenkiWeapons[i].m_State == 0) {
            free[count] = i;
            count++;
        }
    }
    if (count > 0) {
        SacGenkiWeapon& weapon = ac->m_GenkiWeapons[free[math::Randi(0, count - 1)]];
        weapon.m_State = 1;
        weapon.m_Timer = 7.0f;
        unit::ChangePose(body, "M_C_2C", 0.0f, 3, false);
    }
}

}  // namespace sac

}  // namespace btl
}  // namespace wld
