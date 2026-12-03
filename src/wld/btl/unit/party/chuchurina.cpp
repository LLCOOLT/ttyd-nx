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

// The partner's moves (0x7100edf910; TODO: the first slot's name is not traced, the first move
// is named directly).
const char* partyChuchurina_weapons[] = {
    nullptr,
    "PARTY_WEAPON_PCR_MADOWASE",
    "PARTY_WEAPON_PCR_STEAL",
    "PARTY_WEAPON_PCR_KISS",
};

// Adds the partner's weapons for its rank to the command menu's list from entry `*num` on, counting
// them in `*num`.
// 0x71007140b0
__attribute__((visibility("hidden"))) void partyChuchurinaMakeWeaponTable(CommandWork* work, s32* num) {
    MakePartyWeaponTable(work, num, "PARTY_WEAPON_PCR_NORMAL_L_LAST", partyChuchurina_weapons[2],
                         partyChuchurina_weapons[1], partyChuchurina_weapons[3]);
}

// The strength of the monochrome, faded out by ChuchurinaMonoOff (0x71025c0e78).
f32 chuchurina_mono_alpha;

// The screen is captured into the event filter, which is reset (its dark frames, its layers and
// its colours cleared) and shown in its capture pass; the objects a filter hides are hidden, and
// the model of the unit's part 1 is drawn in monochrome (the native mono_capture_event).
// 0x7100713d10
void ChuchurinaMonoCaptureEvent(u32 id) {
    gfx::EventFilter* filter = g_Wld->m_GfxObj->m_EventFilter;
    filter->m_HideFlags &= ~1;
    filter->m_Layers[0].m_Brightness = 0.0f;
    filter->m_LayerCount = 1;
    for (s32 i = 0; i < gfx::EventFilter::LAYER_COUNT; i++) {
        gfx::EventFilter::Layer& layer = filter->m_Layers[i];
        layer.m_Color = nn::util::Vector3fType();
        layer.m_Alpha = 0.0f;
        layer.m_FillType = gfx::EventFilter::FILL_NONE;
    }
    filter->m_SpecialDarkColor = nn::util::Vector3fType();
    filter->m_SpecialDarkAlpha = 1.0f;
    filter->m_UsesSpecialDarkFrame = false;
    filter->m_DarkFrameCount = -1;
    for (s32 i = 0; i < gfx::EventFilter::DARK_FRAME_MAX; i++) {
        filter->m_DarkFrames[i].m_Position = nn::util::Float3();
        filter->m_DarkFrames[i].m_Radius = -1.0f;
    }
    filter->m_NoDepthTestWhenMask = false;
    g_Wld->m_GfxObj->m_FilterHiddenObj->m_HideFlags |= 4;
    filter->m_PassMode = 3;
    if (g_Wld->m_GfxObj->m_BtlLdr != nullptr) {
        g_Wld->m_GfxObj->m_BtlLdr->m_UsesSharedDepth = true;
    }
    UNITPARTS* part = g_BattleWork->m_Units[id]->getParts(1);
    if (part->m_Model.get() != nullptr) {
        part->m_Model.get()->m_ModelLoads.m_Model.get()->getObj()->m_DisplayType =
            gfx::models::DefaultObj::DISPLAY_TYPE_LAYER;
        part->m_Model.get()->m_ModelLoads.m_Model.get()->getObj()->m_RenderPass =
            gfx::models::DefaultObj::RENDER_PASS_LDR;
    }
}

// The monochrome fades out on the field clock (10 a frame); once it is gone, the part's model is
// drawn in colour again, the flag at GfxObj+0x3b0 cleared and the event filter ended: 2, else 0
// (the native mono_off).
// 0x7100713f40
s32 ChuchurinaMonoOff(u32 id) {
    BTLUNIT* unit = g_BattleWork->getUnit(id);
    chuchurina_mono_alpha += pouch::g_PouchData->fieldTimeStep * -10.0f;
    if (!(chuchurina_mono_alpha < 0.0f)) {
        return 0;
    }
    chuchurina_mono_alpha = 0.0f;
    UNITPARTS* part = unit->getParts(1);
    if (part->m_Model.get() != nullptr) {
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

data::BATTLEDATA chuchurina_data_table[] = {
    {5, "chuchurina_appeal_event"},
    {6, "attack_audience_event"},
    {1, reinterpret_cast<void*>(partyChuchurinaMakeWeaponTable)},
    {50, "btldefaultevt_Dummy"},
    {68, "partyChuchurina_reborn_event"},
    {69, "party_win_reaction"},
    {7, "subset_attack_ready_jump_event"},
    {49, "btldefaultevt_avoid_counter_event"},
    {0, 0},
};

data::UNITFIXDATA unit_chuchurina("PARTY_CHUCHURINA_BASIC_PARAM", 0x2000000, "PARTY_CHUCHURINA_REGIST_STATUS", 4,
                                  "unitpartsdata_Party_Chuchurina", "partyChuchurina_init_event",
                                  chuchurina_data_table);

}  // namespace party
}  // namespace unit
}  // namespace btl
}  // namespace wld
