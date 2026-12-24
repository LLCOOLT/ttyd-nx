// The battle unit data file party/christine (Goombella): fixed data for the battle data module, and her tattles.

#include <string>

#include "as/string.h"
#include "fake.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/hud/monosiri.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui_monosiri_view.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/dictionary.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/btl/work.h"

namespace wld {
namespace btl {

namespace unit {
namespace party {

/**
 * The message of the tattle of the unit with index `id`: its tattle log kind's, or its kind's when it has
 * none.
 */
as::string ChristineGetTattle(u32 id, s32 partsId) {
    std::string kind;
    BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, id);
    // FAKE: an empty barrier, so that the compiler keeps the case of no unit, although it would crash here.
    FAKE_BARRIER();
    kind = unit->m_KindMonosiri == "" ? unit->m_Kind : unit->m_KindMonosiri;
    return as::string(::ui::hud::GetMonosiriData(kind.c_str())->tattle);
}

/** Marks the kind of the unit `id` as tattled in the tattle log (the script function _monosiri_flag_on). */
void ChristineSetTattleFlag(u32 id) {
    std::string kind;
    kind = g_BattleWork->getUnit(id)->m_Kind;
    ::ui::hud::SetMonosiriFlag(kind);
}

/** Plays the Tattle window's closing animation and sound and marks it closing. */
static inline void CloseMonosiriView(ui::UIMonosiriView* view) {
    view->m_Base->changeAnime("AC_Layout_KURS2_Out", 0, 0, 0.0f);
    snd::se::Play("window_out", "SE_BTL_KURS_Learning_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
    view->m_State = ui::MONOSIRI_VIEW_STATE_END;
}

/**
 * One step of the Tattle window that Goombella's _dictionary drives, by the step in her unit work
 * CHRISTINE_WORK_DICTIONARY. The window shows the kind of the unit `targetId`; the part is not used.
 */
void ChristineDictionary(u32 id, u32 targetId, u32 targetPartsId) {
    BattleWork* work = g_BattleWork;
    BTLUNIT* unit = BattleGetUnitPtr(work, id);
    // FAKE: says that `unit` is not null. Without it the compiler drops the case of no unit, which the original has
    // although it would crash here.
    FAKE_ASSUME_NOT_NULL(unit);
    UnitWork& uw = unit->m_UnitWork[CHRISTINE_WORK_DICTIONARY];
    s32 step = uw.getInt();
    switch (step) {
    case DICTIONARY_STEP_OPEN: {
        ui::UIMonosiriView* view = work->m_UIManager->getUI<ui::UIMonosiriView>();
        BTLUNIT* target = BattleGetUnitPtr(g_BattleWork, targetId);
        // FAKE: says that `target` is not null; without it the compiler drops the case of no unit.
        FAKE_ASSUME_NOT_NULL(target);
        view->open(data::g_UnitDataTable.Find(target->m_Kind.c_str()));
        step = DICTIONARY_STEP_OPENED;
        break;
    }
    case DICTIONARY_STEP_OPENED:
        step = DICTIONARY_STEP_SHOWN;
        break;
    case DICTIONARY_STEP_CLOSE: {
        ui::UIMonosiriView* view = work->m_UIManager->getUI<ui::UIMonosiriView>();
        CloseMonosiriView(view);
        step = DICTIONARY_STEP_CLOSING;
        break;
    }
    case DICTIONARY_STEP_CLOSING: {
        ui::UIMonosiriView* view = work->m_UIManager->getUI<ui::UIMonosiriView>();
        step = view->m_State == ui::MONOSIRI_VIEW_STATE_NONE ? DICTIONARY_STEP_CLOSED : DICTIONARY_STEP_CLOSING;
        break;
    }
    }
    uw = UnitWork(step);
}

/** The partner's moves. */
// FAKE: `used`: without it the optimiser takes the table apart.
__attribute__((used)) const char* partyChristine_weapons[] = {
    "PARTY_WEAPON_PKR_NORMAL_JUMP",
    "PARTY_WEAPON_PKR_MONOSIRI",
    "PARTY_WEAPON_PKR_RENZOKU_ZUTSUKI",
    "PARTY_WEAPON_PKR_KISS",
};

/** Fills the command menu's list with the moves of the partner's rank, from entry `*num` on; counts them in `*num`. */
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyChristineMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, partyChristine_weapons);
}

/** The unit's events by index. */
data::BATTLEDATA christine_data_table[] = {
    {BATTLEDATAINDEX_APPEAL_EVENT, "christine_appeal_event"},
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "partyChristine_attack_audience_event"},
    {BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC, partyChristineMakeWeaponTable},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_PARTY_REBORN, "partyChristine_reborn_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "partyChristine_win_reaction"},
    {BATTLEDATAINDEX_ATTACK_READY_EVENT, "subset_attack_ready_jump_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC, "btldefaultevt_avoid_counter_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_christine("PARTY_CHRISTINE_BASIC_PARAM", UNITATTR_HPGaugeOff, "PARTY_CHRISTINE_REGIST_STATUS",
                                 1, "unitpartsdata_Party_Christine", "partyChristine_init_event",
                                 christine_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
