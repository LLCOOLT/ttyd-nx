// The manager of the battle's maps (wld::btl::map::Manager).

#include "pouch/pouch.h"
#include "wld/btl/battle.h"
#include "wld/btl/map/map.h"
#include "wld/btl/mobj/manager.h"
#include "wld/btl/mobj/mobj.h"

namespace wld {
namespace btl {
namespace map {

// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) Manager* g_Manager = nullptr;

namespace {

// The stage's props by the pouch's stage set (PouchData::batStageSet, 0 to 3; tables at
// 0x7100d34bbc on, in the order they are placed).
const char* const COVER_MODELS[4] = {
    "Mobj_StgBGCoverA_btl", "Mobj_StgBGCoverA_btl", "Mobj_StgBGCoverA_btl", "Mobj_StgBGCoverA_btl"};
const char* const BODY_MODELS[4] = {
    "Mobj_StgScaffoldA_btl", "Mobj_StgScaffoldB_btl", "Mobj_StgScaffoldC_btl", "Mobj_StgScaffoldD_btl"};
const char* const CURTAIN_MODELS[4] = {
    "Mobj_StgCurtainA_btl", "Mobj_StgCurtainC_btl", "Mobj_StgCurtainD_btl", "Mobj_StgCurtainE_btl"};
const char* const SEAT_MODELS[4] = {
    "Mobj_StgSeatA_btl", "Mobj_StgSeatB_btl", "Mobj_StgSeatC_btl", "Mobj_StgSeatD_btl"};
const char* const NOZZLE_L_MODELS[4] = {
    "Mobj_StgDeviceNozzleB_btl", "Mobj_StgDeviceNozzleB_btl", "Mobj_StgDeviceNozzleB_btl",
    "Mobj_StgDeviceNozzleB_btl"};
const char* const NOZZLE_R_MODELS[4] = {
    "Mobj_StgDeviceNozzleA_btl", "Mobj_StgDeviceNozzleA_btl", "Mobj_StgDeviceNozzleA_btl",
    "Mobj_StgDeviceNozzleA_btl"};
const char* const SPEAKER_L_MODELS[4] = {
    "Mobj_StgSpeaker_btl", "Mobj_StgSpeakerTheaterA_btl", "Mobj_StgSpeakerTheaterB_btl", "Mobj_StgSpeaker_btl"};
const char* const SPEAKER_R_MODELS[4] = {
    "Mobj_StgSpeaker_btl", "Mobj_StgSpeakerTheaterC_btl", "Mobj_StgSpeakerTheaterB_btl", "Mobj_StgSpeaker_btl"};
const char* const CURTAIN_B_MODELS[4] = {
    "Mobj_StgCurtainB_btl", "Mobj_StgCurtainB_btl", "Mobj_StgCurtainB_btl", "Mobj_StgCurtainB_btl"};
const char* const ROPE_MODELS[4] = {
    "Mobj_StgRopeTrap_btl", "Mobj_StgRopeTrap_btl", "Mobj_StgRopeTrap_btl", "Mobj_StgRopeTrap_btl"};
const char* const FLOOR_MODELS[4] = {
    "Mobj_StgFloorA_btl", "Mobj_StgFloorA_btl", "Mobj_StgFloorA_btl", "Mobj_StgFloorA_btl"};
// The lighting; none for the first stage set (0x7100ee1ed8).
const char* const LIGHTING_MODELS[4] = {
    "", "Mobj_StgIlluminationA_btl", "Mobj_StgIlluminationB_btl", "Mobj_StgIlluminationC_btl"};

// The battle's map object manager.
inline mobj::Manager* Mobjs() {
    return static_cast<mobj::Manager*>(g_BattleWork->m_MobjManager);
}

// Makes the map object `name` of `model` and puts it out of sight below the stage.
inline void EntryHidden(const char* name, const char* model) {
    Mobjs()->entry(name, model).get()->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

}  // namespace

Manager::Manager(void* group) : m_Group(group), m_Main(nullptr), m_Sub(nullptr) {}

// 0x71007a7c24
Manager::~Manager() {}

// 0x71007a7c50
void Manager::update() {
    if (m_Stopped) {
        return;
    }
    for (chr::Chr& chr : m_ChrList) {
        chr.updateVisibility();
    }
    drawDebugName();
    drawDebugState();
}

// 0x71007a7cd4
void Manager::updateBefore() {
    if (m_Stopped) {
        return;
    }
    for (chr::Chr& chr : m_ChrList) {
        chr.updateBefore();
    }
    if (m_ChrList.empty()) {
        return;
    }
    for (auto it = m_ChrList.begin(); it != m_ChrList.end();) {
        chr::Chr& chr = *it++;
        if (chr.m_ExistState == chr::EXIST_STATE_REMOVED || (chr.m_StatusFlags & chr::STATUS_REMOVABLE) != 0) {
            chr.attach();
        }
    }
}

// 0x71007a7d74
void Manager::entryStageMobjs(const BgSetAttackData* data) {
    s32 num = data->m_MobjNum;
    for (s32 i = 0; i < num; i++) {
        const BgSetMobj& mobj = data->m_Mobjs[i];
        if (mobj.m_ModelId != nullptr && mobj.m_ModelId[0] != '\0') {
            Mobjs()->entry(mobj.m_Name, mobj.m_ModelId);
        }
    }
    s32 set = pouch::g_PouchData->batStageSet;
    Mobjs()->entry("cover", COVER_MODELS[set]);
    Mobjs()->entry("if_body", BODY_MODELS[set]);
    Mobjs()->entry("curtain", CURTAIN_MODELS[set]);
    Mobjs()->entry("seat", SEAT_MODELS[set]);
    Mobjs()->entry("nozzle_l", NOZZLE_L_MODELS[set]);
    Mobjs()->entry("nozzle_r", NOZZLE_R_MODELS[set]);
    Mobjs()->entry("speaker_l", SPEAKER_L_MODELS[set]);
    Mobjs()->entry("speaker_r", SPEAKER_R_MODELS[set]);
    Mobjs()->entry("curtain_b", CURTAIN_B_MODELS[set]);
    Mobjs()->entry("rope", ROPE_MODELS[set]);
    {
        // FAKE: the floor's handle is a named local in its own scope, so its stack slot has a
        // lifetime and the level-up objects' handles reuse it.
        mobj::MobjHandle floor = Mobjs()->entry("floor", FLOOR_MODELS[set]);
    }
    if (LIGHTING_MODELS[set][0] != '\0') {
        Mobjs()->entry("lighting", LIGHTING_MODELS[set]);
    }
    // The level-up screen's lights and panels wait out of sight.
    Mobjs()->entry("lvup_light_mar", "Mobj_StgLvUpSpotLightMAR_btl").get()->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    Mobjs()->entry("lvup_light_select_hp", "Mobj_StgLvUpSpotLightSelect_btl").get()->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    Mobjs()->entry("lvup_light_select_fp", "Mobj_StgLvUpSpotLightSelect_btl").get()->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    Mobjs()->entry("lvup_light_select_bp", "Mobj_StgLvUpSpotLightSelect_btl").get()->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    Mobjs()->entry("lvup_panel_hp", "Mobj_StgLvUpPlateA_btl").get()->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    Mobjs()->entry("lvup_panel_fp", "Mobj_StgLvUpPlateB_btl").get()->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
    Mobjs()->entry("lvup_panel_bp", "Mobj_StgLvUpPlateC_btl").get()->m_Position = math::Vec3(0.0f, -1000.0f, 0.0f);
}

}  // namespace map
}  // namespace btl
}  // namespace wld
