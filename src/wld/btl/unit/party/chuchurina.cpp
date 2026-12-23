// The battle unit data file party/chuchurina: fixed data for the battle data module, and the
// monochrome capture of Ms. Mowz's moves.

#include "gfx/script_targets.h"
#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/command.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/party/party.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/gfx_obj.h"
#include "wld/manager.h"

namespace wld {
namespace btl {
namespace unit {
namespace party {

/** The partner's moves; the first (null) is named where the list is made. */
// FAKE: `used`, so that the optimiser keeps it as it is.
__attribute__((used)) const char* partyChuchurina_weapons[] = {
    "PARTY_WEAPON_PCR_NORMAL_L",
    "PARTY_WEAPON_PCR_MADOWASE",
    "PARTY_WEAPON_PCR_STEAL",
    "PARTY_WEAPON_PCR_KISS",
};

/**
 * Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting them in
 * `*num`.
 */
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) void partyChuchurinaMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, "PARTY_WEAPON_PCR_NORMAL_L_LAST", partyChuchurina_weapons, 2, 1, 3);
}

// The strength of the monochrome, faded out by ChuchurinaMonoOff.
f32 chuchurina_mono_alpha;

/**
 * The screen is captured into the event filter, which is reset (its dark frames, its layers and its colours
 * cleared) and shown in its capture pass; the objects a filter hides are hidden, and the model of the unit's
 * part 1 is drawn in monochrome (the native mono_capture_event).
 */
void ChuchurinaMonoCaptureEvent(u32 id) {
    GfxObj* gfx = g_Wld->m_GfxObj;
    gfx->m_EventFilter->setHiddenByScript(false);
    gfx->m_EventFilter->reset();
    gfx->m_FilterHiddenObj->m_HideFlags |= gfx::RenderObj::HIDE_BY_LAYER;
    g_Wld->m_GfxObj->m_EventFilter->m_PassMode = 3;
    if (g_Wld->m_GfxObj->m_BtlLdr != nullptr) {
        g_Wld->m_GfxObj->m_BtlLdr->m_UsesSharedDepth = true;
    }
    UNITPARTS* part = g_BattleWork->m_Units[id]->getParts(1);
    if (part->m_Model.m_Index != util::HANDLE_INDEX_NONE && part->m_Model.get() != nullptr) {
        part->m_Model.get()->m_ModelLoads.m_Model.get()->getObj()->m_DisplayType =
            gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
        part->m_Model.get()->m_ModelLoads.m_Model.get()->getObj()->m_RenderPass =
            gfx::models::DefaultObj::RENDER_PASS_LDR;
    }
}

/**
 * The monochrome fades out on the field clock (10 a frame); once it is gone, the part's model is drawn in
 * colour again, the flag at GfxObj+0x3b0 cleared and the event filter ended: 2, else 0 (the native mono_off).
 */
s32 ChuchurinaMonoOff(u32 id) {
    BTLUNIT* unit = g_BattleWork->getUnit(id);
    chuchurina_mono_alpha += pouch::g_PouchData->fieldTimeStep * -10.0f;
    if (!(chuchurina_mono_alpha < 0.0f)) {
        return 0;
    }
    chuchurina_mono_alpha = 0.0f;
    UNITPARTS* part = unit->getParts(1);
    ModelHandle model = part->m_Model;
    if (model.get() != nullptr) {
        part->m_Model.get()->m_ModelLoads.m_Model.get()->getObj()->m_DisplayType =
            gfx::models::DefaultObj::DISPLAY_TYPE_DEFAULT;
    }
    if (g_Wld->m_GfxObj->m_BtlLdr != nullptr) {
        g_Wld->m_GfxObj->m_BtlLdr->m_UsesSharedDepth = false;
    }
    g_Wld->m_GfxObj->m_EventFilter->m_PassMode = 0;
    g_Wld->m_GfxObj->endFilter();
    return 2;
}

/** The unit's events by index. */
data::BATTLEDATA chuchurina_data_table[] = {
    {BATTLEDATAINDEX_APPEAL_EVENT, "chuchurina_appeal_event"},
    {BATTLEDATAINDEX_ATTACK_AUDIENCE_EVENT, "attack_audience_event"},
    {BATTLEDATAINDEX_MAKE_PARTY_TECH_MENU_FUNC, partyChuchurinaMakeWeaponTable},
    {BATTLEDATAINDEX_DMG_FIRST_ATTACK_POSITION_EVENT, "btldefaultevt_Dummy"},
    {BATTLEDATAINDEX_EVT_PARTY_REBORN, "partyChuchurina_reborn_event"},
    {BATTLEDATAINDEX_EVT_WIN_REACTION, "party_win_reaction"},
    {BATTLEDATAINDEX_ATTACK_READY_EVENT, "subset_attack_ready_jump_event"},
    {BATTLEDATAINDEX_DMG_AVOID_COUNTER_AC, "btldefaultevt_avoid_counter_event"},
    {BATTLEDATAINDEX_NULL, 0},
};

data::UNITFIXDATA unit_chuchurina("PARTY_CHUCHURINA_BASIC_PARAM", 0x2000000, "PARTY_CHUCHURINA_REGIST_STATUS", 4,
                                  "unitpartsdata_Party_Chuchurina", "partyChuchurina_init_event",
                                  chuchurina_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
