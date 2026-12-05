// The battle unit data file mario/mario: fixed data for the battle data module, and the body of
// Mario's _dictionary.

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui_monosiri_view.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/mario/mario.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace mario {

data::BATTLEDATA mario_data_table[] = {
    {5, "mario_appeal_event"},
    {6, "mario_attack_audience_event"},
    {50, "btldefaultevt_Dummy"},
    {54, "mario_emergency_revival_event"},
    {52, "mario_dead_event"},
    {69, "mario_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {70, "mario_ride_btl_entry_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_mario("MARIO_MARIO_BASIC_PARAM", 0x2040000, "MARIO_MARIO_REGIST_STATUS", 4,
                             "unitpartsdata_Mario", "mario_init_event", mario_data_table);

// One step of the Tattle window that Mario's _dictionary drives, by the step in the unit work
// MARIO_WORK_DICTIONARY of `id`: 1 opens the notes of the unit `targetId`'s kind (then 2), 2
// waits a frame (3), 4 closes the window (5), 5 waits until it is closed (6).
// 0x7100712e70
// Slides the Tattle window out. A helper of its own: inlined, its fade temporary gets a lifetime
// and shares its stack slot with the unit table's lookup key.
static void CloseMonosiriView() {
    ui::UIMonosiriView* view = g_BattleWork->m_UIManager->getUI<ui::UIMonosiriView>();
    view->m_Base->changeAnime("AC_Layout_KURS2_Out", 0, 0, 0.0f);
    snd::se::Play("window_out", "SE_BTL_KURS_Learning_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
    view->m_State = ui::MONOSIRI_VIEW_STATE_END;
}

void MarioDictionary(u32 id, u32 targetId, u32 targetPartsId) {
    BTLUNIT* unit = g_BattleWork->m_Units[id];
    UnitWork& work = unit->m_UnitWork[MARIO_WORK_DICTIONARY];
    s32 step = work.getInt();
    switch (step) {
    case 1: {
        ui::UIMonosiriView* view = g_BattleWork->m_UIManager->getUI<ui::UIMonosiriView>();
        BTLUNIT* target = g_BattleWork->m_Units[targetId];
        view->open(data::g_UnitDataTable.Find(target->m_Kind.c_str()));
        step = 2;
        break;
    }
    case 2:
        step = 3;
        break;
    case 4:
        CloseMonosiriView();
        step = 5;
        break;
    case 5: {
        ui::UIMonosiriView* view = g_BattleWork->m_UIManager->getUI<ui::UIMonosiriView>();
        step = view->m_State == ui::MONOSIRI_VIEW_STATE_NONE ? 6 : 5;
        break;
    }
    }
    work = UnitWork(step);
}

}  // namespace mario
}  // namespace unit
}  // namespace btl
}  // namespace wld
