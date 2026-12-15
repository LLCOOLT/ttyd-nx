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

namespace wld {
namespace btl {

// Out of line at compile time so ThinLTO keeps the 0..63 range test before dereferencing `unit`.
unit::BTLUNIT* BattleGetUnitPtr(BattleWork* work, s32 id);

// FAKE (docs/FAKES.md): not asm. An assume on the fetched unit gives its pointer a use that is no
// load, so SimplifyCFG keeps the null result of BattleGetUnitPtr's range test after the link-time
// inline (main reads through the null pointer there). An empty asm does the same but stops the
// switch's jump table from being compressed to bytes. Nothing with MATCHING=0.
#if MATCHING
#define FAKE_KEEP_NULL_PATH(p) __builtin_assume((p) != nullptr)
#else
#define FAKE_KEEP_NULL_PATH(p) ((void)(p))
#endif

namespace unit {
namespace party {

// The message of the tattle of the unit with index `id`: its tattle log kind's, or its kind's
// when it has none.
// 0x7100713430
as::string ChristineGetTattle(u32 id, s32 partsId) {
    std::string kind;
    BTLUNIT* unit = BattleGetUnitPtr(g_BattleWork, id);
    // FAKE: keeps the null result of the range test once BattleGetUnitPtr is inlined at link time
    // (docs/FAKES.md); without it the null path is dropped when the import's BTLUNIT type differs.
    FAKE_BARRIER();
    kind = unit->m_KindMonosiri == "" ? unit->m_Kind : unit->m_KindMonosiri;
    return as::string(::ui::hud::GetMonosiriData(kind.c_str())->tattle);
}

void ChristineSetTattleFlag(u32 id) {
    std::string kind;
    kind = g_BattleWork->getUnit(id)->m_Kind;
    ::ui::hud::SetMonosiriFlag(kind);
}

// Plays the Tattle window's closing animation and sound and marks it closing (inlined; its
// Fade temporary then gets the inliner's lifetime markers and shares the hash slot, as in main).
static inline void CloseMonosiriView(ui::UIMonosiriView* view) {
    view->m_Base->changeAnime("AC_Layout_KURS2_Out", 0, 0, 0.0f);
    snd::se::Play("window_out", "SE_BTL_KURS_Learning_Window_Out", snd::Fade(0.0f), 0.0f, 1.0f);
    view->m_State = ui::MONOSIRI_VIEW_STATE_END;
}

// One step of the Tattle window that Goombella's _dictionary drives, by the step in her unit
// work CHRISTINE_WORK_DICTIONARY: 1 opens the notes of the unit `targetId`'s kind (then 2), 2
// waits a frame (3), 4 closes the window (5), 5 waits until it is closed (6).
// 0x7100713530
void ChristineDictionary(u32 id, u32 targetId, u32 targetPartsId) {
    BattleWork* work = g_BattleWork;
    BTLUNIT* unit = BattleGetUnitPtr(work, id);
    FAKE_KEEP_NULL_PATH(unit);
    UnitWork& uw = unit->m_UnitWork[CHRISTINE_WORK_DICTIONARY];
    s32 step = uw.getInt();
    switch (step) {
    case 1: {
        ui::UIMonosiriView* view = work->m_UIManager->getUI<ui::UIMonosiriView>();
        BTLUNIT* target = BattleGetUnitPtr(g_BattleWork, targetId);
        FAKE_KEEP_NULL_PATH(target);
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

// The partner's moves (0x7100edf8f0).
__attribute__((used)) const char* partyChristine_weapons[] = {
    "PARTY_WEAPON_PKR_NORMAL_JUMP",
    "PARTY_WEAPON_PKR_MONOSIRI",
    "PARTY_WEAPON_PKR_RENZOKU_ZUTSUKI",
    "PARTY_WEAPON_PKR_KISS",
};

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting
// them in `*num`.
// 0x7100713770
__attribute__((visibility("hidden"))) void partyChristineMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, partyChristine_weapons);
}

data::BATTLEDATA christine_data_table[] = {
    {5, "christine_appeal_event"},
    {6, "partyChristine_attack_audience_event"},
    {1, reinterpret_cast<void*>(partyChristineMakeWeaponTable)},
    {50, "btldefaultevt_Dummy"},
    {68, "partyChristine_reborn_event"},
    {69, "partyChristine_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_christine("PARTY_CHRISTINE_BASIC_PARAM", 0x2000000, "PARTY_CHRISTINE_REGIST_STATUS", 1,
                                 "unitpartsdata_Party_Christine", "partyChristine_init_event", christine_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
