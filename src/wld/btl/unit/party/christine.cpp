// The battle unit data file party/christine: fixed data for the battle data module.

#include <string>
#include "fake.h"

#include "as/string.h"
#include "snd/fade.h"
#include "snd/snd.h"
#include "ui/hud/monosiri.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/ui/ui_monosiri_view.h"
#include "wld/btl/unit/btlunit.h"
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
    // FAKE: keeps the null result of the range test once BattleGetUnitPtr is inlined at link time;
    // without it the null path is dropped when the import's BTLUNIT type differs.
    FAKE_BARRIER();
    kind = unit->m_KindMonosiri == "" ? unit->m_Kind : unit->m_KindMonosiri;
    return as::string(::ui::hud::GetMonosiriData(kind.c_str())->tattle);
}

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
 * CHRISTINE_WORK_DICTIONARY: 1 opens the notes of the unit `targetId`'s kind (then 2), 2 waits a frame (3), 4
 * closes the window (5), 5 waits until it is closed (6).
 */
void ChristineDictionary(u32 id, u32 targetId, u32 targetPartsId) {
    BattleWork* work = g_BattleWork;
    BTLUNIT* unit = BattleGetUnitPtr(work, id);
    // FAKE: the assume is a use of `unit` that is no load, so the null result of BattleGetUnitPtr's
    // range test stays after the inlining at the link (main reads through the null pointer there).
    // An empty asm does the same, but the switch's table is not compressed then.
    FAKE_ASSUME_NOT_NULL(unit);
    UnitWork& uw = unit->m_UnitWork[CHRISTINE_WORK_DICTIONARY];
    s32 step = uw.getInt();
    switch (step) {
    case 1: {
        ui::UIMonosiriView* view = work->m_UIManager->getUI<ui::UIMonosiriView>();
        BTLUNIT* target = BattleGetUnitPtr(g_BattleWork, targetId);
        // FAKE: as above, for `target`.
        FAKE_ASSUME_NOT_NULL(target);
        view->open(data::g_UnitDataTable.Find(target->m_Kind.c_str()));
        step = 2;
        break;
    }
    case 2:
        step = 3;
        break;
    case 4: {
        ui::UIMonosiriView* view = work->m_UIManager->getUI<ui::UIMonosiriView>();
        CloseMonosiriView(view);
        step = 5;
        break;
    }
    case 5: {
        ui::UIMonosiriView* view = work->m_UIManager->getUI<ui::UIMonosiriView>();
        step = view->m_State == ui::MONOSIRI_VIEW_STATE_NONE ? 6 : 5;
        break;
    }
    }
    uw = UnitWork(step);
}

/** The partner's moves. */
// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) const char* partyChristine_weapons[] = {
    "PARTY_WEAPON_PKR_NORMAL_JUMP",
    "PARTY_WEAPON_PKR_MONOSIRI",
    "PARTY_WEAPON_PKR_RENZOKU_ZUTSUKI",
    "PARTY_WEAPON_PKR_KISS",
};

/**
 * Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting them in
 * `*num`.
 */
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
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

data::UNITFIXDATA unit_christine("PARTY_CHRISTINE_BASIC_PARAM", 0x2000000, "PARTY_CHRISTINE_REGIST_STATUS", 1,
                                 "unitpartsdata_Party_Christine", "partyChristine_init_event", christine_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
