// The battle unit data file mario/mario (Mario): fixed data for the battle data module, and the Tattle window he opens
// in battle.

#include "snd/fade.h"
#include "snd/snd.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui_monosiri_view.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/dictionary.h"
#include "wld/btl/unit/mario/mario.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {
namespace mario {

/** The unit's events by index. */
data::BATTLEDATA mario_data_table[] = {
    {BATTLEDATAINDEX_APPEAL_EVENT, "mario_appeal_event"},
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "mario_attack_audience_event"},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_DMG_EMERGENCY_REVIVAL_EVENT, "mario_emergency_revival_event"},
    {BATTLEDATAINDEX_DMG_DEAD_EVENT, "mario_dead_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "mario_win_reaction"},
    {BATTLEDATAINDEX_ATTACK_READY_EVENT, "subset_attack_ready_jump_event"},
    {BATTLEDATAINDEX_EVT_YOSHIRIDE_BTL_ENTER, "mario_ride_btl_entry_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC, "btldefaultevt_avoid_counter_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_mario("MARIO_MARIO_BASIC_PARAM", UNITATTR_Leader | UNITATTR_HPGaugeOff,
                             "MARIO_MARIO_REGIST_STATUS", 4, "unitpartsdata_Mario", "mario_init_event",
                             mario_data_table);

/** Slides the Tattle window out. */
// FAKE: a function of its own, so that its locals share their place on the stack with the case above, as in the
// original.
static void CloseMonosiriView() {
    ui::UIMonosiriView* view = g_BattleWork->m_UIManager->getUI<ui::UIMonosiriView>();
    view->m_Base->changeAnime("AC_Layout_KURS2_Out", 0, 0, 0.0f);
    snd::se::Play("window_out", "SE_BTL_KURS_Learning_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
    view->m_State = ui::MONOSIRI_VIEW_STATE_END;
}

/**
 * One step of the Tattle window (the script function _dictionary, called every frame), by the step in the unit work
 * MARIO_WORK_DICTIONARY of the unit `id`. The window shows the kind of the unit `targetId`; the part is not used.
 */
void MarioDictionary(u32 id, u32 targetId, u32 targetPartsId) {
    BTLUNIT* unit = g_BattleWork->m_Units[id];
    UnitWork& work = unit->m_UnitWork[MARIO_WORK_DICTIONARY];
    s32 step = work.getInt();
    switch (step) {
    case DICTIONARY_STEP_OPEN: {
        ui::UIMonosiriView* view = g_BattleWork->m_UIManager->getUI<ui::UIMonosiriView>();
        BTLUNIT* target = g_BattleWork->m_Units[targetId];
        view->open(data::g_UnitDataTable.Find(target->m_Kind.c_str()));
        step = DICTIONARY_STEP_OPENED;
        break;
    }
    case DICTIONARY_STEP_OPENED:
        step = DICTIONARY_STEP_SHOWN;
        break;
    case DICTIONARY_STEP_CLOSE:
        CloseMonosiriView();
        step = DICTIONARY_STEP_CLOSING;
        break;
    case DICTIONARY_STEP_CLOSING: {
        ui::UIMonosiriView* view = g_BattleWork->m_UIManager->getUI<ui::UIMonosiriView>();
        step = view->m_State == ui::MONOSIRI_VIEW_STATE_NONE ? DICTIONARY_STEP_CLOSED : DICTIONARY_STEP_CLOSING;
        break;
    }
    }
    work = UnitWork(step);
}

}  // namespace mario
}  // namespace unit
}  // namespace btl
}  // namespace wld
