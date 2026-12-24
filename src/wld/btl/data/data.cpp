// The battle's fixed data tables by name (wld::btl::data): the snd::fnd::StringFind instances over them, and
// the functions that fill them.

#define SND_STRING_FIND_DEFINE_INT
#include <stdio.h>
#include <string.h>

// FAKE: lets the hash of a search escape, so that calls after it are no tail calls (see StringFind::Search).
#define SND_FND_STRING_FIND_HASH_ESCAPES
#include "as/manager.h"
#include "pouch/pouch.h"
#include "snd/fnd/string_find.h"
#include "wld/btl/audience.h"
#include "wld/btl/break_slot.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/weapon/clear.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/parts.h"
#include "wld/btl/unit/unit_fix_data.h"
#include "wld/fld/item/data.h"
#include "wld/manager.h"
#include "wld/res/manager.h"
#include "wld/res/res_file.h"
#include "wld/res/res_model.h"
#include "wld/res/res_script.h"
#include "wld/res/res_texture.h"

namespace snd {
namespace fnd {

// Kept (possibly original): instantiated here, as in the original.
template class StringFind<wld::btl::data::WEAPON>;
template class StringFindSearchData<wld::btl::data::WEAPON>;
template class StringFind<wld::btl::data::UNITDATA>;
template class StringFindSearchData<wld::btl::data::UNITDATA>;
template class StringFind<wld::btl::data::UNITFIXDATA>;
template class StringFindSearchData<wld::btl::data::UNITFIXDATA>;
template class StringFind<wld::fld::data::ItemData>;
template class StringFindSearchData<wld::fld::data::ItemData>;
template class StringFind<wld::btl::data::BtlUnitItemList>;
template class StringFindSearchData<wld::btl::data::BtlUnitItemList>;
template class StringFind<wld::btl::data::REGISTSTATUS>;
template class StringFindSearchData<wld::btl::data::REGISTSTATUS>;
template class StringFind<s32>;
template class StringFindSearchData<s32>;
template class StringFind<wld::btl::data::WeaponAC>;
template class StringFindSearchData<wld::btl::data::WeaponAC>;
template class StringFind<wld::btl::data::BATTLEPOSE>;
template class StringFindSearchData<wld::btl::data::BATTLEPOSE>;
template class StringFind<wld::btl::data::BATTLEDATA>;
template class StringFindSearchData<wld::btl::data::BATTLEDATA>;
template class StringFind<wld::btl::data::UNITPARTSFIXDATA>;
template class StringFindSearchData<wld::btl::data::UNITPARTSFIXDATA>;
template class StringFind<wld::btl::data::ENTRYUNIT>;
template class StringFindSearchData<wld::btl::data::ENTRYUNIT>;

}  // namespace fnd
}  // namespace snd

/** Instantiated in src/wld/manager.cpp. */
extern template wld::res::ResHandle wld::res::Manager::loadNow<wld::res::ResElf>(const char*);

namespace wld {
namespace btl {

namespace data {
// The battle placements (dispos) of the area and the common ones.
// Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its
// own file.
__attribute__((visibility("hidden"))) res::ResHandle g_DisposRes;
__attribute__((visibility("hidden"))) res::ResHandle g_DisposCommonRes;
// The unit, parts and pose modules.
__attribute__((visibility("hidden"))) res::ResHandle g_UnitEnemyDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_UnitMapObjDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_UnitMarioDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_UnitNpcDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_UnitPartyDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_UnitPartsDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_PoseTableDataRes;
// The weapon modules.
__attribute__((visibility("hidden"))) res::ResHandle g_WeaponEnemyDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_WeaponMarioDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_WeaponPartyDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_WeaponItemDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_WeaponOtherDataRes;
// data_ItemList, data_HeartParam and data_FallObj.
__attribute__((visibility("hidden"))) res::ResHandle g_ItemListDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_HeartParamDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_FallObjDataRes;
// The action command modules of Mario and the partners.
static res::ResHandle s_WeaponACMarioDataRes;
static res::ResHandle s_WeaponACPartyDataRes;
// The module that holds "wld::btl::data::s_resourceData".
__attribute__((visibility("hidden"))) res::ResHandle g_ResourceDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_EnemyDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_AudienceDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_ParamDataRes;
__attribute__((visibility("hidden"))) res::ResHandle g_NozzleDataRes;
static res::ResHandle s_BlendMMDataRes;
}  // namespace data

// The stage's script module.
__attribute__((visibility("hidden"))) res::ResHandle g_StageScript;

// The audience's script module.
__attribute__((visibility("hidden"))) res::ResHandle g_AudienceScript;

namespace data {
__attribute__((visibility("hidden"))) res::ResHandle g_AutoScript;

void StopAutoScript() {
    res::ResScript* script = g_AutoScript.getAs<res::ResScript>();
    as::g_Manager->stopScript(script->getScript(), true);
}
}  // namespace data

__attribute__((visibility("hidden"))) res::ResHandle g_BreakSlotScript;

namespace unit {
// The battle's scripts LoadData loads: the common one the recovery events run in (btl_system.bin) and the win
// events'.
__attribute__((visibility("hidden"))) res::ResHandle g_CommonScript;
__attribute__((visibility("hidden"))) res::ResHandle g_WinScript;
}  // namespace unit

namespace data {
// The area LoadDispos last loaded.
__attribute__((visibility("hidden"))) std::string g_DisposArea;

/** The tables: each finds its data by name. */
__attribute__((visibility("hidden"))) snd::fnd::StringFind<WEAPON> g_WeaponTable(0x400);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITDATA> g_UnitDataTable(0x200);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITFIXDATA> g_UnitFixDataTable(0x100);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<fld::data::ItemData> g_ItemDataTable(0x200);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<BtlUnitItemList> g_UnitItemListTable(0x100);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<REGISTSTATUS> g_RegistTable(0x200);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> g_DefenceTable(0x210);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<s32> g_DefenceAttrTable(0x200);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<WeaponAC> g_WeaponACTable(0x100);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<BATTLEPOSE> g_PoseTable(0x200);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<BATTLEDATA> g_BattleDataTable(0x80);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<UNITPARTSFIXDATA> g_UnitPartsFixDataTable(0x200);
__attribute__((visibility("hidden"))) snd::fnd::StringFind<ENTRYUNIT> g_EntryUnitTable(0x80);
}  // namespace data

namespace data {

namespace {

/** An entry of the parts and pose table modules (s_Data, s_DataNum): a name and its data. */
template <class T>
struct NamedData {
    const char* m_Name;
    T* m_Data;
};

/** An entry of the unit modules' resistances (s_registData, ended by a null name). */
struct RegistData {
    const char* m_Name;
    REGISTSTATUS m_Status;
};
static_assert(sizeof(RegistData) == 0x60, "RegistData layout");

/**
 * An entry of the unit modules' defences and defence attributes (s_defencePowerData,
 * s_defenceAttrData, ended by a null name).
 */
struct DefenceData {
    const char* m_Name;
    s32 m_Values[unit::DEFENCE_MAX];
};
static_assert(sizeof(DefenceData) == 0x20, "DefenceData layout");

/** Empties a table without freeing it. */
template <class T>
inline void ClearTable(snd::fnd::StringFind<T>& table) {
    for (s32 i = 0; i < table.m_Capacity; i++) {
        typename snd::fnd::StringFind<T>::SearchData& entry = table.m_SearchData[i];
        entry.m_Hash = 0;
        entry.m_Name = nullptr;
        entry.m_Data = nullptr;
        entry.m_Info = nullptr;
        table.m_Sorted[i] = nullptr;
    }
    table.m_Count = 0;
}

/** The symbol `name` of a loaded module. */
inline void* GetModuleSymbol(const res::ResHandle& handle, const char* name) {
    fs::ElfFile* file = handle.isValid() ? handle.getAs<res::ResElf>()->m_File : nullptr;
    return file->getSymbol(name);
}

/** Adds a unit module's kinds under both of their names. */
inline void AddModuleUnitData(const res::ResHandle& handle) {
    for (UNITDATA* data = static_cast<UNITDATA*>(GetModuleSymbol(handle, "wld::btl::data::s_unitData"));
         data->m_ScriptName != nullptr; data++) {
        AddUnitData(data->m_ScriptName, data);
        AddUnitData(data->m_Name, data);
    }
}

/** Adds a unit module's resistances. */
inline void AddModuleRegistData(const res::ResHandle& handle) {
    for (RegistData* data = static_cast<RegistData*>(GetModuleSymbol(handle, "wld::btl::data::s_registData"));
         data->m_Name != nullptr; data++) {
        AddRegistStatus(data->m_Name, &data->m_Status);
    }
}

/** Adds a unit module's defences. */
inline void AddModuleDefenceData(const res::ResHandle& handle) {
    for (DefenceData* data =
             static_cast<DefenceData*>(GetModuleSymbol(handle, "wld::btl::data::s_defencePowerData"));
         data->m_Name != nullptr; data++) {
        AddDefence(data->m_Name, data->m_Values);
    }
}

/** Adds a unit module's defence attributes. */
inline void AddModuleDefenceAttrData(const res::ResHandle& handle) {
    for (DefenceData* data =
             static_cast<DefenceData*>(GetModuleSymbol(handle, "wld::btl::data::s_defenceAttrData"));
         data->m_Name != nullptr; data++) {
        AddDefenceAttr(data->m_Name, data->m_Values);
    }
}

}  // namespace

/**
 * The defences, defence attributes and resistances (REGIST_*) that some units switch to in battle: when
 * turned over, when they guard, or on the ceiling. The enemies' usual ones are in the data modules.
 */
static s32 s_PartyNokotarouDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyCrimsonMetDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyCrimsonMetDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyGessoDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyGessoDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyGessoDefenceCeil[unit::DEFENCE_MAX] = {2, 2, 2, 2, 2};
static s32 s_EnemyGessoDefenceAttrCeil[unit::DEFENCE_MAX];
static s32 s_EnemyTogenokoDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogenokoDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogenokoDefenceGuard[unit::DEFENCE_MAX] = {99, 99, 99, 99, 99};
static s32 s_EnemyTogenokoDefenceAttrGuard[unit::DEFENCE_MAX] = {
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
};
static s32 s_EnemyNokonokoDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemySinnosukeDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogedarumaDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyMonochromeSinemonDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyNokonokoFighterDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogezoDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogezoDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogezoDefenceGuard[unit::DEFENCE_MAX] = {99, 99, 99, 99, 99};
static s32 s_EnemyTogezoDefenceAttrGuard[unit::DEFENCE_MAX] = {
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
};
static s32 s_EnemyHyperSinnosukeDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyCrimsonTogemetDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyCrimsonTogemetDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyUraNokoDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogenokoAceDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogenokoAceDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogenokoAceDefenceGuard[unit::DEFENCE_MAX] = {99, 99, 99, 99, 99};
static s32 s_EnemyTogenokoAceDefenceAttrGuard[unit::DEFENCE_MAX] = {
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
};
static s32 s_EnemyIronSinemonDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyIronSinemon2DefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyHyperSinemonDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyMetDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyMetDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogemetDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyTogemetDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyGullibleNokotarouDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceMode2UpperHead[unit::DEFENCE_MAX] = {1, 1, 1, 1, 1};
static s32 s_EnemyCortezDefenceAttrMode2UpperHead[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceMode2UpperRibOpen[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceAttrMode2UpperRibOpen[unit::DEFENCE_MAX] = {
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
};
static s32 s_EnemyCortezDefenceMode2UpperRibClose[unit::DEFENCE_MAX] = {3, 3, 3, 3, 3};
static s32 s_EnemyCortezDefenceAttrMode2UpperRibClose[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceMode2MiddleHead[unit::DEFENCE_MAX] = {1, 1, 1, 1, 1};
static s32 s_EnemyCortezDefenceAttrMode2MiddleHead[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceMode2MiddleRibOpen[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceAttrMode2MiddleRibOpen[unit::DEFENCE_MAX] = {
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
};
static s32 s_EnemyCortezDefenceMode2MiddleRibClose[unit::DEFENCE_MAX] = {3, 3, 3, 3, 3};
static s32 s_EnemyCortezDefenceAttrMode2MiddleRibClose[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceMode2LowerHead[unit::DEFENCE_MAX] = {1, 1, 1, 1, 1};
static s32 s_EnemyCortezDefenceAttrMode2LowerHead[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceMode2LowerRibOpen[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceAttrMode2LowerRibOpen[unit::DEFENCE_MAX] = {
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
    unit::DEFENCE_ATTR_WEAK,
};
static s32 s_EnemyCortezDefenceMode2LowerRibClose[unit::DEFENCE_MAX] = {3, 3, 3, 3, 3};
static s32 s_EnemyCortezDefenceAttrMode2LowerRibClose[unit::DEFENCE_MAX];
static s32 s_EnemyCortezDefenceMode3[unit::DEFENCE_MAX] = {1, 1, 1, 1, 1};
static s32 s_EnemyCortezDefenceAttrMode3[unit::DEFENCE_MAX];
static s32 s_EnemyCortezHonedukaDefence[unit::DEFENCE_MAX] = {1, 1, 1, 1, 1};
static s32 s_EnemyCortezHonedukaDefenceAttr[unit::DEFENCE_MAX];
static s32 s_EnemyKanbu3DefenceGuard[unit::DEFENCE_MAX] = {2, 2, 2, 2, 2};
static s32 s_EnemyMoamoaDefenceNoParts[unit::DEFENCE_MAX];
static s32 s_EnemyMoamoaMoamoa2Defence[unit::DEFENCE_MAX] = {1, 1, 1, 1, 1};
static s32 s_EnemySinemonDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyFakerNokotarouDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyBattenLeaderDefenceAttrMuteki[unit::DEFENCE_MAX] = {
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
};
static s32 s_EnemyYamiNokoDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyHyperTogezoDefenceTurn[unit::DEFENCE_MAX];
static s32 s_EnemyHyperTogezoDefenceAttrTurn[unit::DEFENCE_MAX];
static s32 s_EnemyHyperTogezoDefenceGuard[unit::DEFENCE_MAX] = {99, 99, 99, 99, 99};
static s32 s_EnemyHyperTogezoDefenceAttrGuard[unit::DEFENCE_MAX] = {
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
    unit::DEFENCE_ATTR_IMMUNE,
};
static s32 s_EnemyYamitogedarumaDefenceTurn[unit::DEFENCE_MAX];
static REGISTSTATUS s_EnemyGessoRegistStatusCeil;
static REGISTSTATUS s_EnemyGessoRegistStatusTurn = {{{
    100,
    100,
    100,
    100,
    100,
    100,
    0,
    0,
    0,
    0,
    100,
    100,
    100,
    100,
    100,
    0,
    0,
    100,
    100,
    0,
    0,
    0,
}}};
static REGISTSTATUS s_EnemyTogenokoRegistStatusTurn = {{{
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
}}};
static REGISTSTATUS s_EnemyTogenokoRegistStatusGuard = {{{
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    100,
    0,
    0,
    0,
    0,
    0,
}}};
static REGISTSTATUS s_EnemyTogezoRegistStatusTurn = {{{
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
}}};
static REGISTSTATUS s_EnemyTogezoRegistStatusGuard = {{{
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    100,
    0,
    0,
    0,
    0,
    0,
}}};
static REGISTSTATUS s_EnemyTogenokoAceRegistStatusTurn = {{{
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
}}};
static REGISTSTATUS s_EnemyTogenokoAceRegistStatusGuard = {{{
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
}}};
static REGISTSTATUS s_EnemyHyperTogezoRegistStatusTurn = {{{
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
    100,
}}};
static REGISTSTATUS s_EnemyHyperTogezoRegistStatusGuard = {{{
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    0,
    100,
    0,
    0,
    0,
    0,
    0,
}}};

/**
 * One resource of a group of "wld::btl::data::s_resourceData" (0x20 bytes): what it is and where
 * it lies under contents:/.
 */
struct ResourceEntry {
    s32 m_Kind;           // 0x00: RESOURCE_*
    const char* m_Dir;    // 0x08
    const char* m_Name;   // 0x10
    bool m_GlobalSearch;  // 0x18: scripts only: loaded persistent=false, globalSearch=true
};
const s32 RESOURCE_MODEL = 0;    // "<dir>/<name>.bfres"
const s32 RESOURCE_TEXTURE = 1;  // "<dir>/<name>.bntx"
const s32 RESOURCE_SCRIPT = 2;   // "<dir>/<name>.bin"
const s32 RESOURCE_FILE = 3;     // "<dir>/<name>"
const s32 RESOURCE_ELF = 4;      // "<dir>/<name>"
/** A group of the table (0x20 bytes, a null name ends the table). */
struct ResourceGroup {
    const char* m_Name;  // 0x00: "BattleCommon", ...
    u8 pad_8[0x10 - 0x8];
    const ResourceEntry* m_Entries;  // 0x10
    s32 m_EntryNum;                  // 0x18
};

/** Loads the resources of one group of "wld::btl::data::s_resourceData" (LoadData's "BattleCommon"). */
static void LoadGroupResources(const ResourceGroup* group) {
    char path[0x100];
    for (s32 i = 0; i < group->m_EntryNum; i++) {
        const ResourceEntry& entry = group->m_Entries[i];
        switch (entry.m_Kind) {
        case RESOURCE_MODEL:
            sprintf(path, "contents:/%s/%s.bfres", entry.m_Dir, entry.m_Name);
            res::g_ResManager->load<res::ResModel>(path);
            break;
        case RESOURCE_TEXTURE:
            sprintf(path, "contents:/%s/%s.bntx", entry.m_Dir, entry.m_Name);
            res::g_ResManager->load<res::ResTexture>(path);
            break;
        case RESOURCE_SCRIPT:
            sprintf(path, "contents:/%s/%s.bin", entry.m_Dir, entry.m_Name);
            if (entry.m_GlobalSearch) {
                res::g_ResManager->load<res::ResScript>(path, false, true);
            } else {
                res::g_ResManager->load<res::ResScript>(path);
            }
            break;
        case RESOURCE_FILE:
            sprintf(path, "contents:/%s/%s", entry.m_Dir, entry.m_Name);
            res::g_ResManager->load<res::ResFile>(path);
            break;
        case RESOURCE_ELF:
            sprintf(path, "contents:/%s/%s", entry.m_Dir, entry.m_Name);
            res::g_ResManager->load<res::ResElf>(path);
            break;
        }
    }
}

void LoadData() {
    // The data modules and the common battle resources, loaded through one path buffer.
    {
        res::PushCategory(res::RES_CATEGORY_COMMON_DATA);
        char path[0x100];
        sprintf(path, "%s/unit/data_BattleUnit_enemy.elf", "contents:/data/battle");
        g_UnitEnemyDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/unit/data_BattleUnit_mapobj.elf", "contents:/data/battle");
        g_UnitMapObjDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/unit/data_BattleUnit_mario.elf", "contents:/data/battle");
        g_UnitMarioDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/unit/data_BattleUnit_npc.elf", "contents:/data/battle");
        g_UnitNpcDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/unit/data_BattleUnit_party.elf", "contents:/data/battle");
        g_UnitPartyDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/unit/data_BattleUnitParts.elf", "contents:/data/battle");
        g_UnitPartsDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/unit/data_BattlePoseTable.elf", "contents:/data/battle");
        g_PoseTableDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/weapon/data_battle_weapon_enemy.elf", "contents:/data/battle");
        g_WeaponEnemyDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/weapon/data_battle_weapon_item.elf", "contents:/data/battle");
        g_WeaponItemDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/weapon/data_battle_weapon_mario.elf", "contents:/data/battle");
        g_WeaponMarioDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/weapon/data_battle_weapon_other.elf", "contents:/data/battle");
        g_WeaponOtherDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/weapon/data_battle_weapon_party.elf", "contents:/data/battle");
        g_WeaponPartyDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/data_ItemList.elf", "contents:/data/battle");
        g_ItemListDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/data_HeartParam.elf", "contents:/data/battle");
        g_HeartParamDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        sprintf(path, "%s/data_FallObj.elf", "contents:/data/battle");
        g_FallObjDataRes = res::g_ResManager->loadNow<res::ResElf>(path);

        strcpy(path, "contents:/data/battle/weapon/data_battle_weaponac_mario_ac.elf");
        s_WeaponACMarioDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        strcpy(path, "contents:/data/battle/weapon/data_battle_weaponac_party_ac.elf");
        s_WeaponACPartyDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        strcpy(path, "contents:/data/battle/data_Resource.elf");
        g_ResourceDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        strcpy(path, "contents:/data/battle/data_Monosiri.elf");
        g_EnemyDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        strcpy(path, "contents:/data/battle/audience/data_battle_audiencekind.elf");
        g_AudienceDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        strcpy(path, "contents:/data/battle/data_Parameter.elf");
        g_ParamDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        strcpy(path, "contents:/data/battle/data_Nozzle.elf");
        g_NozzleDataRes = res::g_ResManager->loadNow<res::ResElf>(path);
        strcpy(path, "contents:/data/battle/data_BlendMM.elf");
        s_BlendMMDataRes = res::g_ResManager->loadNow<res::ResElf>(path);

        res::PushCategory(res::RES_CATEGORY_COMMON_DATA);
        const ResourceGroup* groups =
            static_cast<const ResourceGroup*>(g_ResourceDataRes.getAs<res::ResElf>()->m_File->getSymbol(
                "wld::btl::data::s_resourceData"));
        const ResourceGroup* found = groups;
        if (found->m_Name != nullptr && strcmp(found->m_Name, "BattleCommon") != 0) {
            const ResourceGroup* it = found;
            while (it[1].m_Name != nullptr) {
                bool match = strcmp(it[1].m_Name, "BattleCommon") == 0;
                it++;
                if (match) {
                    found = it;
                    break;
                }
            }
        }
        LoadGroupResources(found);
        res::g_ResManager->popCategory();
        res::g_ResManager->popCategory();
    }

    ClearTable(g_WeaponTable);
    ClearTable(g_WeaponACTable);

    for (WEAPON* w = static_cast<WEAPON*>(GetModuleSymbol(g_WeaponEnemyDataRes, "wld::btl::data::s_weaponData"));
         w->m_Name != nullptr; w++) {
        AddWeapon(w->m_Name, w);
    }
    for (WEAPON* w = static_cast<WEAPON*>(GetModuleSymbol(g_WeaponItemDataRes, "wld::btl::data::s_weaponData"));
         w->m_Name != nullptr; w++) {
        AddWeapon(w->m_Name, w);
    }
    for (WEAPON* w = static_cast<WEAPON*>(GetModuleSymbol(g_WeaponPartyDataRes, "wld::btl::data::s_weaponData"));
         w->m_Name != nullptr; w++) {
        AddWeapon(w->m_Name, w);
    }
    for (WEAPON* w = static_cast<WEAPON*>(GetModuleSymbol(g_WeaponOtherDataRes, "wld::btl::data::s_weaponData"));
         w->m_Name != nullptr; w++) {
        AddWeapon(w->m_Name, w);
    }
    for (WEAPON* w = static_cast<WEAPON*>(GetModuleSymbol(g_WeaponMarioDataRes, "wld::btl::data::s_weaponData"));
         w->m_Name != nullptr; w++) {
        AddWeapon(w->m_Name, w);
    }
    for (WeaponAC* ac = static_cast<WeaponAC*>(GetModuleSymbol(s_WeaponACMarioDataRes, "wld::btl::data::s_data"));
         ac->m_Name != nullptr; ac++) {
        AddWeaponAC(ac->m_Name, ac);
    }
    for (WeaponAC* ac = static_cast<WeaponAC*>(GetModuleSymbol(s_WeaponACPartyDataRes, "wld::btl::data::s_data"));
         ac->m_Name != nullptr; ac++) {
        AddWeaponAC(ac->m_Name, ac);
    }

    SetupTables();

    ClearTable(g_ItemDataTable);
    ClearTable(g_UnitItemListTable);
    for (fld::data::ItemData* item =
             static_cast<fld::data::ItemData*>(
                 g_Wld->m_ItemData.getAs<res::ResElf>()->m_File->getSymbol("wld::fld::data::s_Data"));
         item->id != nullptr; item++) {
        g_ItemDataTable.Push(item->id, item, nullptr);
    }
    if (g_ItemDataTable.m_Sorted != nullptr) {
        g_ItemDataTable.Sort();
    }
    for (NamedData<BtlUnitItemList>* list =
             static_cast<NamedData<BtlUnitItemList>*>(GetModuleSymbol(g_ItemListDataRes, "wld::btl::data::s_Data"));
         list->m_Name != nullptr; list++) {
        g_UnitItemListTable.Push(list->m_Name, list->m_Data, nullptr);
    }
    if (g_UnitItemListTable.m_Sorted != nullptr) {
        g_UnitItemListTable.Sort();
    }

    AddMainUnitData();
    SetupAudienceKindParams(false);

    res::PushCategory(res::RES_CATEGORY_COMMON_SCRIPT);
    if (as::g_Manager->m_ThreadBuild) {
        res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/unit/btl_unit_common.bin", false, true);
        res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/unit/btl_unit_subset.bin", false, true);
        res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/unit/npc/btl_unit_npc_system.bin", false, true);
        g_StageScript = res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/btl_stage.bin", false, true);
        g_AudienceScript =
            res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/audience/btl_audience.bin", false, true);
        g_AutoScript = res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/btl_auto.bin", false, true);
        g_BreakSlotScript =
            res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/btl_breakslot.bin", false, true);
        unit::g_WinScript =
            res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/btl_win.bin", false, true);
        unit::g_CommonScript =
            res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/btl_system.bin", false, true);
        res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/btl_progress.bin", false, true);
        res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/btl_snd.bin", false, true);
        res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/unit/player/btl_unit_player_normal_hammer.bin");
        res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/unit/player/btl_unit_player_normal_jump.bin");
        res::g_ResManager->load<res::ResScript>("contents:/script/wld/btl/unit/player/btl_unit_player_sac_common.bin",
                                                false, true);
    } else {
        res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/unit/btl_unit_common.bin", false, true);
        res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/unit/btl_unit_subset.bin", false, true);
        res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/unit/npc/btl_unit_npc_system.bin", false, true);
        g_StageScript =
            res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/btl_stage.bin", false, true);
        g_AudienceScript =
            res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/audience/btl_audience.bin", false, true);
        g_AutoScript = res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/btl_auto.bin", false, true);
        g_BreakSlotScript =
            res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/btl_breakslot.bin", false, true);
        unit::g_WinScript =
            res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/btl_win.bin", false, true);
        unit::g_CommonScript =
            res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/btl_system.bin", false, true);
        res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/btl_progress.bin", false, true);
        res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/btl_snd.bin", false, true);
        res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/unit/player/btl_unit_player_normal_hammer.bin");
        res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/unit/player/btl_unit_player_normal_jump.bin");
        res::g_ResManager->loadNow<res::ResScript>("contents:/script/wld/btl/unit/player/btl_unit_player_sac_common.bin",
                                                   false, true);
    }
    res::g_ResManager->popCategory();
}

void SetupTables() {
    ClearTable(g_UnitDataTable);
    ClearTable(g_UnitFixDataTable);
    ClearTable(g_RegistTable);
    ClearTable(g_DefenceTable);
    ClearTable(g_DefenceAttrTable);
    ClearTable(g_PoseTable);
    ClearTable(g_BattleDataTable);
    ClearTable(g_UnitPartsFixDataTable);
    ClearTable(g_EntryUnitTable);

    // The unit kinds, by their Japanese names.
    g_UnitFixDataTable.Push("マリオ", &unit::mario::unit_mario, nullptr);
    g_UnitFixDataTable.Push("クリスチーヌ", &unit::party::unit_christine, nullptr);
    g_UnitFixDataTable.Push("ノコタロウ", &unit::party::unit_nokotarou, nullptr);
    g_UnitFixDataTable.Push("コウラのマモリ", &unit::mario::unit_koura, nullptr);
    g_UnitFixDataTable.Push("クラウダ", &unit::party::unit_clauda, nullptr);
    g_UnitFixDataTable.Push("バレル", &unit::unit_barrel, nullptr);
    g_UnitFixDataTable.Push("ビビアン", &unit::party::unit_vivian, nullptr);
    g_UnitFixDataTable.Push("チビヨッシー", &unit::party::unit_yoshi, nullptr);
    g_UnitFixDataTable.Push("チュチュリーナ", &unit::party::unit_chuchurina, nullptr);
    g_UnitFixDataTable.Push("NPCクリスチーヌ", &unit::npc::unit_christine, nullptr);
    g_UnitFixDataTable.Push("NPCボムゾウ", &unit::npc::unit_bomzou, nullptr);
    g_UnitFixDataTable.Push("レクチャー腐乱栗", &unit::enemy::unit_lecture_frankli, nullptr);
    g_UnitFixDataTable.Push("システム", &unit::npc::unit_system, nullptr);
    g_UnitFixDataTable.Push("きになるき", &unit::mapobj::unit_tree, nullptr);
    g_UnitFixDataTable.Push("スイッチ", &unit::mapobj::unit_switch, nullptr);
    g_UnitFixDataTable.Push("門番", &unit::enemy::unit_monban, nullptr);
    g_UnitFixDataTable.Push("第三勢力幹部１", &unit::boss::unit_kanbu1, nullptr);
    g_UnitFixDataTable.Push("レクチャークリスチーヌ", &unit::enemy::unit_lecture_christine, nullptr);
    g_UnitFixDataTable.Push("レクチャーSACフランクリ", &unit::enemy::unit_lecture_frankli_sac, nullptr);
    g_UnitFixDataTable.Push("クリボー", &unit::enemy::unit_kuriboo, nullptr);
    g_UnitFixDataTable.Push("トゲクリボー", &unit::enemy::unit_togekuri, nullptr);
    g_UnitFixDataTable.Push("パタクリボー", &unit::enemy::unit_patakuri, nullptr);
    g_UnitFixDataTable.Push("レクチャークリボーフランクリ", &unit::enemy::unit_lecture_frankli_kuriboo, nullptr);
    g_UnitFixDataTable.Push("ゲッソー", &unit::boss::unit_gesso, nullptr);
    g_UnitFixDataTable.Push("ゲッソーの左腕", &unit::boss::unit_gesso_left_arm, nullptr);
    g_UnitFixDataTable.Push("ゲッソーの右腕", &unit::boss::unit_gesso_right_arm, nullptr);
    g_UnitFixDataTable.Push("ヒンニャー", &unit::enemy::unit_hinnya, nullptr);
    g_UnitFixDataTable.Push("カメック", &unit::enemy::unit_kamec, nullptr);
    g_UnitFixDataTable.Push("カメックの分身", &unit::enemy::unit_kamec_bunsin, nullptr);
    g_UnitFixDataTable.Push("パタパタ", &unit::enemy::unit_patapata, nullptr);
    g_UnitFixDataTable.Push("トゲノコ", &unit::enemy::unit_togenoko, nullptr);
    g_UnitFixDataTable.Push("ハンニャー", &unit::enemy::unit_hannya, nullptr);
    g_UnitFixDataTable.Push("ノコノコ", &unit::enemy::unit_nokonoko, nullptr);
    g_UnitFixDataTable.Push("ハンマーブロス", &unit::enemy::unit_hammer_bros, nullptr);
    g_UnitFixDataTable.Push("シンノスケ", &unit::enemy::unit_sinnosuke, nullptr);
    g_UnitFixDataTable.Push("トゲダルマー", &unit::enemy::unit_togedaruma, nullptr);
    g_UnitFixDataTable.Push("モノクロシンエモン", &unit::enemy::unit_monochrome_sinemon, nullptr);
    g_UnitFixDataTable.Push("チョロボン", &unit::enemy::unit_chorobon, nullptr);
    g_UnitFixDataTable.Push("ゴールドチョロボン", &unit::enemy::unit_gold_chorobon, nullptr);
    g_UnitFixDataTable.Push("しゅうだんチョロボン", &unit::unit_shudan_chorobon, nullptr);
    g_UnitFixDataTable.Push("観客レクチャー", &unit::npc::unit_lecture_audience, nullptr);
    g_UnitFixDataTable.Push("俳優ランペル", &unit::enemy::unit_act_mario, nullptr);
    g_UnitFixDataTable.Push("俳優クラウダ", &unit::enemy::unit_act_clauda, nullptr);
    g_UnitFixDataTable.Push("俳優テレサ", &unit::enemy::unit_act_teresa, nullptr);
    g_UnitFixDataTable.Push("俳優アトミックテレサ", &unit::enemy::unit_act_atmic_teresa, nullptr);
    g_UnitFixDataTable.Push("俳優キノピオ", &unit::enemy::unit_act_kinopio, nullptr);
    g_UnitFixDataTable.Push("俳優キノピコ", &unit::enemy::unit_act_kinopiko, nullptr);
    g_UnitFixDataTable.Push("パーティクリスチーヌ", &unit::party::unit_christine, nullptr);
    g_UnitFixDataTable.Push("赤ホネノコ", &unit::enemy::unit_red_honenoko, nullptr);
    g_UnitFixDataTable.Push("ホネノコ", &unit::enemy::unit_honenoko, nullptr);
    g_UnitFixDataTable.Push("ゴンババ", &unit::boss::weapon::unit_gonbaba, nullptr);
    g_UnitFixDataTable.Push("モノクロクロクモーン", &unit::enemy::unit_monochrome_kurokumorn, nullptr);
    g_UnitFixDataTable.Push("ボスビビアン", &unit::boss::unit_vivian1, nullptr);
    g_UnitFixDataTable.Push("マリリン", &unit::boss::unit_marilyn1, nullptr);
    g_UnitFixDataTable.Push("マジョリン", &unit::boss::unit_majolyne1, nullptr);
    g_UnitFixDataTable.Push("モノクロパックン", &unit::enemy::unit_monochrome_pakkun, nullptr);
    g_UnitFixDataTable.Push("軍団ザコ", &unit::enemy::unit_gundan_zako, nullptr);
    g_UnitFixDataTable.Push("パイダース", &unit::enemy::unit_piders, nullptr);
    g_UnitFixDataTable.Push("バリアーン", &unit::enemy::unit_barriern, nullptr);
    g_UnitFixDataTable.Push("プチバリアン", &unit::enemy::unit_barriern_satellite, nullptr);
    g_UnitFixDataTable.Push("マグナムバッテンダー", &unit::boss::unit_magnum_battender, nullptr);
    g_UnitFixDataTable.Push("マグナムバッテンダーのロケットパンチ", &unit::boss::unit_rocket_punch, nullptr);
    g_UnitFixDataTable.Push("クリクリ３兄弟", &unit::enemy::unit_kurikuri, nullptr);
    g_UnitFixDataTable.Push("ノコノコファイター", &unit::enemy::unit_nokonoko_fighter, nullptr);
    g_UnitFixDataTable.Push("パタパタファイター", &unit::enemy::unit_patapata_fighter, nullptr);
    g_UnitFixDataTable.Push("サンボ", &unit::enemy::unit_sambo, nullptr);
    g_UnitFixDataTable.Push("トゲゾー", &unit::enemy::unit_togezo, nullptr);
    g_UnitFixDataTable.Push("ハイパーシンノスケ", &unit::enemy::unit_hyper_sinnosuke, nullptr);
    g_UnitFixDataTable.Push("ボムへい", &unit::enemy::unit_bomhei, nullptr);
    g_UnitFixDataTable.Push("ジュゲム", &unit::enemy::unit_jyugem, nullptr);
    g_UnitFixDataTable.Push("ボロドー", &unit::enemy::unit_borodo, nullptr);
    g_UnitFixDataTable.Push("ボロドーキング", &unit::enemy::unit_borodo_king, nullptr);
    g_UnitFixDataTable.Push("アイアンシンエモン", &unit::enemy::unit_iron_sinemon, nullptr);
    g_UnitFixDataTable.Push("アイアンシンエモン２", &unit::enemy::unit_iron_sinemon2, nullptr);
    g_UnitFixDataTable.Push("クリムゾンメット", &unit::enemy::unit_crimson_met, nullptr);
    g_UnitFixDataTable.Push("クリムゾントゲメット", &unit::enemy::unit_crimson_togemet, nullptr);
    g_UnitFixDataTable.Push("クリムゾンパタメット", &unit::enemy::unit_crimson_patamet, nullptr);
    g_UnitFixDataTable.Push("クリムゾンパタトゲメット", &unit::enemy::unit_crimson_patatogemet, nullptr);
    g_UnitFixDataTable.Push("ウラノコ", &unit::enemy::unit_ura_noko, nullptr);
    g_UnitFixDataTable.Push("ウラパタ", &unit::enemy::unit_ura_pata, nullptr);
    g_UnitFixDataTable.Push("グリーンチョロボン", &unit::enemy::unit_green_chorobon, nullptr);
    g_UnitFixDataTable.Push("フラワーチョロボン", &unit::enemy::unit_flower_chorobon, nullptr);
    g_UnitFixDataTable.Push("赤カメック", &unit::enemy::unit_kamec_red, nullptr);
    g_UnitFixDataTable.Push("赤カメックの分身", &unit::enemy::unit_kamec_red_bunsin, nullptr);
    g_UnitFixDataTable.Push("白カメック", &unit::enemy::unit_kamec_white, nullptr);
    g_UnitFixDataTable.Push("白カメックの分身", &unit::enemy::unit_kamec_white_bunsin, nullptr);
    g_UnitFixDataTable.Push("緑カメック", &unit::enemy::unit_kamec_green, nullptr);
    g_UnitFixDataTable.Push("緑カメックの分身", &unit::enemy::unit_kamec_green_bunsin, nullptr);
    g_UnitFixDataTable.Push("ダークキーパー", &unit::enemy::unit_dark_keeper, nullptr);
    g_UnitFixDataTable.Push("ファイアブロス", &unit::enemy::unit_fire_bros, nullptr);
    g_UnitFixDataTable.Push("ブーメランブロス", &unit::enemy::unit_boomerang_bros, nullptr);
    g_UnitFixDataTable.Push("バーストワンワン", &unit::enemy::unit_burst_wanwan, nullptr);
    g_UnitFixDataTable.Push("トゲノコエース", &unit::enemy::unit_togenoko_ace, nullptr);
    g_UnitFixDataTable.Push("バサバサ", &unit::enemy::unit_basabasa, nullptr);
    g_UnitFixDataTable.Push("チャンピオン", &unit::boss::unit_champion, nullptr);
    g_UnitFixDataTable.Push("マッチョガンス", &unit::boss::unit_macho_gance, nullptr);
    g_UnitFixDataTable.Push("touクッパ", &unit::boss::unit_koopa_tou, nullptr);
    g_UnitFixDataTable.Push("ハイパークリボー", &unit::enemy::unit_hyper_kuriboo, nullptr);
    g_UnitFixDataTable.Push("ニセマリオ(gra)", &unit::enemy::unit_faker_mario_gra, nullptr);
    g_UnitFixDataTable.Push("ハイパーパタクリボー", &unit::enemy::unit_hyper_patakuri, nullptr);
    g_UnitFixDataTable.Push("パンジーさん", &unit::enemy::unit_pansy, nullptr);
    g_UnitFixDataTable.Push("ハイパートゲクリボー", &unit::enemy::unit_hyper_togekuri, nullptr);
    g_UnitFixDataTable.Push("きらめくパンジーさん", &unit::enemy::unit_twinkling_pansy, nullptr);
    g_UnitFixDataTable.Push("ハイパーシンエモン", &unit::enemy::unit_hyper_sinemon, nullptr);
    g_UnitFixDataTable.Push("テレサ", &unit::enemy::unit_teresa, nullptr);
    g_UnitFixDataTable.Push("ランペル", &unit::boss::unit_rampell, nullptr);
    g_UnitFixDataTable.Push("ニセマリオ", &unit::enemy::unit_faker_mario, nullptr);
    g_UnitFixDataTable.Push("だまされクリスチーヌ", &unit::enemy::unit_gullible_christine, nullptr);
    g_UnitFixDataTable.Push("だまされノコタロウ", &unit::enemy::unit_gullible_nokotarou, nullptr);
    g_UnitFixDataTable.Push("だまされクラウダ", &unit::enemy::unit_gullible_clauda, nullptr);
    g_UnitFixDataTable.Push("だまされチビヨッシー", &unit::enemy::unit_gullible_yoshi, nullptr);
    g_UnitFixDataTable.Push("アトミックテレサ", &unit::enemy::unit_atmic_teresa, nullptr);
    g_UnitFixDataTable.Push("メット", &unit::enemy::unit_met, nullptr);
    g_UnitFixDataTable.Push("トゲメット", &unit::enemy::unit_togemet, nullptr);
    g_UnitFixDataTable.Push("エルモス", &unit::enemy::unit_hermos, nullptr);
    g_UnitFixDataTable.Push("コルテス", &unit::boss::unit_cortez, nullptr);
    g_UnitFixDataTable.Push("コルテスの爪", &unit::boss::unit_cortez_claw, nullptr);
    g_UnitFixDataTable.Push("コルテスのレイピア", &unit::boss::unit_cortez_rapier, nullptr);
    g_UnitFixDataTable.Push("コルテスのソード", &unit::boss::unit_cortez_sword, nullptr);
    g_UnitFixDataTable.Push("コルテスのサーベル", &unit::boss::unit_cortez_saber, nullptr);
    g_UnitFixDataTable.Push("集団軍団ザコ１", &unit::boss::unit_gundan_zako_group1, nullptr);
    g_UnitFixDataTable.Push("集団軍団ザコ２", &unit::boss::unit_gundan_zako_group2, nullptr);
    g_UnitFixDataTable.Push("集団軍団ザコ３", &unit::boss::unit_gundan_zako_group3, nullptr);
    g_UnitFixDataTable.Push("第三勢力幹部３", &unit::boss::unit_kanbu3, nullptr);
    g_UnitFixDataTable.Push("ポイズンパックン", &unit::enemy::unit_poison_pakkun, nullptr);
    g_UnitFixDataTable.Push("バブル", &unit::enemy::unit_bubble, nullptr);
    g_UnitFixDataTable.Push("キラー大砲", &unit::enemy::unit_killer_cannon, nullptr);
    g_UnitFixDataTable.Push("ヘビーボム", &unit::enemy::unit_heavy_bom, nullptr);
    g_UnitFixDataTable.Push("キラー", &unit::enemy::unit_killer, nullptr);
    g_UnitFixDataTable.Push("パタメット", &unit::enemy::unit_patamet, nullptr);
    g_UnitFixDataTable.Push("モアモア", &unit::boss::unit_moamoa, nullptr);
    g_UnitFixDataTable.Push("モアモアの触手Ａ", &unit::boss::unit_moamoa_tentacle_a, nullptr);
    g_UnitFixDataTable.Push("モアモアの触手Ｂ", &unit::boss::unit_moamoa_tentacle_b, nullptr);
    g_UnitFixDataTable.Push("モアモアの触手Ｃ", &unit::boss::unit_moamoa_tentacle_c, nullptr);
    g_UnitFixDataTable.Push("モアモアの口", &unit::boss::unit_moamoa_mouth, nullptr);
    g_UnitFixDataTable.Push("クロクモーン", &unit::enemy::unit_kurokumorn, nullptr);
    g_UnitFixDataTable.Push("パタトゲメット", &unit::enemy::unit_patatogemet, nullptr);
    g_UnitFixDataTable.Push("サンボマミー", &unit::enemy::unit_sambo_mummy, nullptr);
    g_UnitFixDataTable.Push("パープルテレサ", &unit::enemy::unit_purple_teresa, nullptr);
    g_UnitFixDataTable.Push("ブリザード", &unit::enemy::unit_bllizard, nullptr);
    g_UnitFixDataTable.Push("アイスパックン", &unit::enemy::unit_ice_pakkun, nullptr);
    g_UnitFixDataTable.Push("シンエモン", &unit::enemy::unit_sinemon, nullptr);
    g_UnitFixDataTable.Push("バリアーンZ", &unit::enemy::unit_barriern_z, nullptr);
    g_UnitFixDataTable.Push("プチバリアンZ", &unit::enemy::unit_barriern_satellite_z, nullptr);
    g_UnitFixDataTable.Push("軍団ザコエリート", &unit::enemy::unit_gundan_zako_elite, nullptr);
    g_UnitFixDataTable.Push("マグナムバッテンダーmkII", &unit::boss::unit_magnum_battender_mkii, nullptr);
    g_UnitFixDataTable.Push("マグナムバッテンダーmkIIのロケットパンチ", &unit::boss::unit_rocket_punch_mkii, nullptr);
    g_UnitFixDataTable.Push("軍団ザコ魔法使い", &unit::enemy::unit_gundan_zako_magician, nullptr);
    g_UnitFixDataTable.Push("バリアーンカスタム", &unit::enemy::unit_barriern_custom, nullptr);
    g_UnitFixDataTable.Push("プチバリアンカスタム", &unit::enemy::unit_barriern_custom_satellite, nullptr);
    g_UnitFixDataTable.Push("カロン", &unit::enemy::unit_karon, nullptr);
    g_UnitFixDataTable.Push("黒カロン", &unit::enemy::unit_black_karon, nullptr);
    g_UnitFixDataTable.Push("ランペル(las)", &unit::boss::unit_rampell_las, nullptr);
    g_UnitFixDataTable.Push("マリリン(las)", &unit::boss::unit_marilyn4, nullptr);
    g_UnitFixDataTable.Push("マジョリン(las)", &unit::boss::unit_majolyne4, nullptr);
    g_UnitFixDataTable.Push("クッパ", &unit::boss::unit_koopa, nullptr);
    g_UnitFixDataTable.Push("カメックオババ", &unit::boss::unit_kamec_obaba, nullptr);
    g_UnitFixDataTable.Push("ブンババ", &unit::boss::unit_bunbaba, nullptr);
    g_UnitFixDataTable.Push("バッテンリーダー", &unit::unit_batten_leader, nullptr);
    g_UnitFixDataTable.Push("バツバリアン", &unit::boss::unit_batten_satellite, nullptr);
    g_UnitFixDataTable.Push("ブラックピーチ", &unit::boss::unit_black_peach, nullptr);
    g_UnitFixDataTable.Push("大きい手１無敵", &unit::boss::unit_shadow_hand_big1_muteki, nullptr);
    g_UnitFixDataTable.Push("大きい手２無敵", &unit::boss::unit_shadow_hand_big2_muteki, nullptr);
    g_UnitFixDataTable.Push("小さい手無敵", &unit::boss::unit_shadow_hand_small_muteki, nullptr);
    g_UnitFixDataTable.Push("影の女王", &unit::boss::unit_shadow_queen, nullptr);
    g_UnitFixDataTable.Push("大きい手１", &unit::boss::unit_shadow_hand_big1, nullptr);
    g_UnitFixDataTable.Push("大きい手２", &unit::boss::unit_shadow_hand_big2, nullptr);
    g_UnitFixDataTable.Push("小さい手", &unit::boss::unit_shadow_hand_small, nullptr);
    g_UnitFixDataTable.Push("バサバサチュルル", &unit::enemy::unit_basabasa_chururu, nullptr);
    g_UnitFixDataTable.Push("スーパーキラー大砲", &unit::enemy::unit_super_killer_cannon, nullptr);
    g_UnitFixDataTable.Push("スーパーキラー", &unit::enemy::unit_super_killer, nullptr);
    g_UnitFixDataTable.Push("ファントム", &unit::enemy::unit_phantom, nullptr);
    g_UnitFixDataTable.Push("スーパーマホーン", &unit::enemy::unit_super_mahorn, nullptr);
    g_UnitFixDataTable.Push("スーパーマホーンの分身", &unit::enemy::unit_super_mahorn_bunsin, nullptr);
    g_UnitFixDataTable.Push("ワンワン", &unit::enemy::unit_wanwan, nullptr);
    g_UnitFixDataTable.Push("チュランタラー", &unit::enemy::unit_churantalar, nullptr);
    g_UnitFixDataTable.Push("パックンフラワー", &unit::enemy::unit_pakkun_flower, nullptr);
    g_UnitFixDataTable.Push("ゾンババ", &unit::boss::unit_zonbaba, nullptr);
    g_UnitFixDataTable.Push("ジャイアントボム", &unit::enemy::unit_giant_bomb, nullptr);
    g_UnitFixDataTable.Push("ドクガッスン", &unit::enemy::unit_dokugassun, nullptr);
    g_UnitFixDataTable.Push("ヘンニャー", &unit::enemy::unit_hennya, nullptr);
    g_UnitFixDataTable.Push("マホーン", &unit::enemy::unit_mahorn, nullptr);
    g_UnitFixDataTable.Push("マホーンカスタム", &unit::enemy::unit_mahorn_custom, nullptr);
    g_UnitFixDataTable.Push("マホーンカスタムの分身", &unit::enemy::unit_mahorn_custom_bunsin, nullptr);
    g_UnitFixDataTable.Push("ハイパージュゲム", &unit::enemy::unit_hyper_jyugem, nullptr);
    g_UnitFixDataTable.Push("ハイパートゲゾー", &unit::unit_hyper_togezo, nullptr);
    g_UnitFixDataTable.Push("ヤミクリボー", &unit::enemy::unit_yami_kuriboo, nullptr);
    g_UnitFixDataTable.Push("ヤミパタクリボー", &unit::enemy::unit_yami_patakuri, nullptr);
    g_UnitFixDataTable.Push("ヤミトゲクリボー", &unit::enemy::unit_yami_togekuri, nullptr);
    g_UnitFixDataTable.Push("ヤミノコ", &unit::enemy::unit_yami_noko, nullptr);
    g_UnitFixDataTable.Push("ヤミパタ", &unit::enemy::unit_yami_pata, nullptr);
    g_UnitFixDataTable.Push("バッジボロドー", &unit::enemy::unit_badge_borodo, nullptr);
    g_UnitFixDataTable.Push("ヤミトゲダルマ", &unit::enemy::unit_yamitogedaruma, nullptr);
    g_UnitFixDataTable.Push("バサバサグリーン", &unit::enemy::unit_basabasa_green, nullptr);
    g_UnitFixDataTable.Push("達人キノピオ", &unit::unit_tatsujin_kinopio, nullptr);
    g_UnitFixDataTable.Push("板クリボー", &unit::enemy::unit_board_kuribo, nullptr);
    g_UnitFixDataTable.Push("コブロン", &unit::unit_koburon, nullptr);
    g_UnitFixDataTable.Push("プリンス・マッシュ", &unit::unit_prince_mush, nullptr);
    g_UnitFixDataTable.Append("プリンス・マッシュの分身", &unit::unit_prince_mush_bunshin);

    AddModuleUnitData(g_UnitEnemyDataRes);
    AddModuleUnitData(g_UnitMapObjDataRes);
    AddModuleUnitData(g_UnitMarioDataRes);
    AddModuleUnitData(g_UnitNpcDataRes);
    AddModuleUnitData(g_UnitPartyDataRes);

    NamedData<UNITPARTSFIXDATA>* parts =
        static_cast<NamedData<UNITPARTSFIXDATA>*>(GetModuleSymbol(g_UnitPartsDataRes, "wld::btl::data::s_Data"));
    s32* partsNum = static_cast<s32*>(GetModuleSymbol(g_UnitPartsDataRes, "wld::btl::data::s_DataNum"));
    for (s32 i = 0; i < *partsNum; i++, parts++) {
        AddUnitPartsFixData(parts->m_Name, parts->m_Data);
    }

    NamedData<BATTLEPOSE>* poses =
        static_cast<NamedData<BATTLEPOSE>*>(GetModuleSymbol(g_PoseTableDataRes, "wld::btl::data::s_Data"));
    s32* posesNum = static_cast<s32*>(GetModuleSymbol(g_PoseTableDataRes, "wld::btl::data::s_DataNum"));
    for (s32 i = 0; i < *posesNum; i++, poses++) {
        g_PoseTable.Add(poses->m_Name, poses->m_Data);
    }

    AddModuleRegistData(g_UnitEnemyDataRes);
    AddModuleRegistData(g_UnitMapObjDataRes);
    AddModuleRegistData(g_UnitMarioDataRes);
    AddModuleRegistData(g_UnitNpcDataRes);
    AddModuleRegistData(g_UnitPartyDataRes);

    AddModuleDefenceData(g_UnitEnemyDataRes);
    AddModuleDefenceData(g_UnitMapObjDataRes);
    AddModuleDefenceData(g_UnitMarioDataRes);
    AddModuleDefenceData(g_UnitNpcDataRes);
    AddModuleDefenceData(g_UnitPartyDataRes);

    AddModuleDefenceAttrData(g_UnitEnemyDataRes);
    AddModuleDefenceAttrData(g_UnitMapObjDataRes);
    AddModuleDefenceAttrData(g_UnitMarioDataRes);
    AddModuleDefenceAttrData(g_UnitNpcDataRes);
    AddModuleDefenceAttrData(g_UnitPartyDataRes);

    // The unit's own variants.
    AddDefence("PARTY_NOKOTAROU_DEFENCE_TURN", s_PartyNokotarouDefenceTurn);
    AddDefence("ENEMY_CRIMSON_MET_DEFENCE_TURN", s_EnemyCrimsonMetDefenceTurn);
    AddDefenceAttr("ENEMY_CRIMSON_MET_DEFENCE_ATTR_TURN", s_EnemyCrimsonMetDefenceAttrTurn);
    AddDefence("ENEMY_GESSO_DEFENCE_TURN", s_EnemyGessoDefenceTurn);
    AddDefenceAttr("ENEMY_GESSO_DEFENCE_ATTR_TURN", s_EnemyGessoDefenceAttrTurn);
    AddDefence("ENEMY_GESSO_DEFENCE_CEIL", s_EnemyGessoDefenceCeil);
    AddDefenceAttr("ENEMY_GESSO_DEFENCE_ATTR_CEIL", s_EnemyGessoDefenceAttrCeil);
    AddDefence("ENEMY_TOGENOKO_DEFENCE_TURN", s_EnemyTogenokoDefenceTurn);
    AddDefenceAttr("ENEMY_TOGENOKO_DEFENCE_ATTR_TURN", s_EnemyTogenokoDefenceAttrTurn);
    AddDefence("ENEMY_TOGENOKO_DEFENCE_GUARD", s_EnemyTogenokoDefenceGuard);
    AddDefenceAttr("ENEMY_TOGENOKO_DEFENCE_ATTR_GUARD", s_EnemyTogenokoDefenceAttrGuard);
    AddDefence("ENEMY_NOKONOKO_DEFENCE_TURN", s_EnemyNokonokoDefenceTurn);
    AddDefence("ENEMY_SINNOSUKE_DEFENCE_TURN", s_EnemySinnosukeDefenceTurn);
    AddDefence("ENEMY_TOGEDARUMA_DEFENCE_TURN", s_EnemyTogedarumaDefenceTurn);
    AddDefence("ENEMY_MONOCHROME_SINEMON_DEFENCE_TURN", s_EnemyMonochromeSinemonDefenceTurn);
    AddDefence("ENEMY_NOKONOKO_FIGHTER_DEFENCE_TURN", s_EnemyNokonokoFighterDefenceTurn);
    AddDefence("ENEMY_TOGEZO_DEFENCE_TURN", s_EnemyTogezoDefenceTurn);
    AddDefenceAttr("ENEMY_TOGEZO_DEFENCE_ATTR_TURN", s_EnemyTogezoDefenceAttrTurn);
    AddDefence("ENEMY_TOGEZO_DEFENCE_GUARD", s_EnemyTogezoDefenceGuard);
    AddDefenceAttr("ENEMY_TOGEZO_DEFENCE_ATTR_GUARD", s_EnemyTogezoDefenceAttrGuard);
    AddDefence("ENEMY_HYPER_SINNOSUKE_DEFENCE_TURN", s_EnemyHyperSinnosukeDefenceTurn);
    AddDefence("ENEMY_CRIMSON_TOGEMET_DEFENCE_TURN", s_EnemyCrimsonTogemetDefenceTurn);
    AddDefenceAttr("ENEMY_CRIMSON_TOGEMET_DEFENCE_ATTR_TURN", s_EnemyCrimsonTogemetDefenceAttrTurn);
    AddDefence("ENEMY_URA_NOKO_DEFENCE_TURN", s_EnemyUraNokoDefenceTurn);
    AddDefence("ENEMY_TOGENOKO_ACE_DEFENCE_TURN", s_EnemyTogenokoAceDefenceTurn);
    AddDefenceAttr("ENEMY_TOGENOKO_ACE_DEFENCE_ATTR_TURN", s_EnemyTogenokoAceDefenceAttrTurn);
    AddDefence("ENEMY_TOGENOKO_ACE_DEFENCE_GUARD", s_EnemyTogenokoAceDefenceGuard);
    AddDefenceAttr("ENEMY_TOGENOKO_ACE_DEFENCE_ATTR_GUARD", s_EnemyTogenokoAceDefenceAttrGuard);
    AddDefence("ENEMY_IRON_SINEMON_DEFENCE_TURN", s_EnemyIronSinemonDefenceTurn);
    AddDefence("ENEMY_IRON_SINEMON2_DEFENCE_TURN", s_EnemyIronSinemon2DefenceTurn);
    AddDefence("ENEMY_HYPER_SINEMON_DEFENCE_TURN", s_EnemyHyperSinemonDefenceTurn);
    AddDefence("ENEMY_MET_DEFENCE_TURN", s_EnemyMetDefenceTurn);
    AddDefenceAttr("ENEMY_MET_DEFENCE_ATTR_TURN", s_EnemyMetDefenceAttrTurn);
    AddDefence("ENEMY_TOGEMET_DEFENCE_TURN", s_EnemyTogemetDefenceTurn);
    AddDefenceAttr("ENEMY_TOGEMET_DEFENCE_ATTR_TURN", s_EnemyTogemetDefenceAttrTurn);
    AddDefence("ENEMY_GULLIBLE_NOKOTAROU_DEFENCE_TURN", s_EnemyGullibleNokotarouDefenceTurn);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_UPPER_HEAD", s_EnemyCortezDefenceMode2UpperHead);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_UPPER_HEAD", s_EnemyCortezDefenceAttrMode2UpperHead);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_UPPER_RIB_OPEN", s_EnemyCortezDefenceMode2UpperRibOpen);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_UPPER_RIB_OPEN", s_EnemyCortezDefenceAttrMode2UpperRibOpen);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_UPPER_RIB_CLOSE", s_EnemyCortezDefenceMode2UpperRibClose);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_UPPER_RIB_CLOSE", s_EnemyCortezDefenceAttrMode2UpperRibClose);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_MIDDLE_HEAD", s_EnemyCortezDefenceMode2MiddleHead);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_MIDDLE_HEAD", s_EnemyCortezDefenceAttrMode2MiddleHead);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_MIDDLE_RIB_OPEN", s_EnemyCortezDefenceMode2MiddleRibOpen);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_MIDDLE_RIB_OPEN", s_EnemyCortezDefenceAttrMode2MiddleRibOpen);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_MIDDLE_RIB_CLOSE", s_EnemyCortezDefenceMode2MiddleRibClose);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_MIDDLE_RIB_CLOSE", s_EnemyCortezDefenceAttrMode2MiddleRibClose);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_LOWER_HEAD", s_EnemyCortezDefenceMode2LowerHead);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_LOWER_HEAD", s_EnemyCortezDefenceAttrMode2LowerHead);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_LOWER_RIB_OPEN", s_EnemyCortezDefenceMode2LowerRibOpen);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_LOWER_RIB_OPEN", s_EnemyCortezDefenceAttrMode2LowerRibOpen);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE2_LOWER_RIB_CLOSE", s_EnemyCortezDefenceMode2LowerRibClose);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE2_LOWER_RIB_CLOSE", s_EnemyCortezDefenceAttrMode2LowerRibClose);
    AddDefence("ENEMY_CORTEZ_DEFENCE_MODE3", s_EnemyCortezDefenceMode3);
    AddDefenceAttr("ENEMY_CORTEZ_DEFENCE_ATTR_MODE3", s_EnemyCortezDefenceAttrMode3);
    AddDefence("ENEMY_CORTEZ_HONEDUKA_DEFENCE", s_EnemyCortezHonedukaDefence);
    AddDefenceAttr("ENEMY_CORTEZ_HONEDUKA_DEFENCE_ATTR", s_EnemyCortezHonedukaDefenceAttr);
    AddDefence("ENEMY_KANBU3_DEFENCE_GUARD", s_EnemyKanbu3DefenceGuard);
    AddDefence("ENEMY_MOAMOA_DEFENCE_NO_PARTS", s_EnemyMoamoaDefenceNoParts);
    AddDefence("ENEMY_MOAMOA_MOAMOA2_DEFENCE", s_EnemyMoamoaMoamoa2Defence);
    AddDefence("ENEMY_SINEMON_DEFENCE_TURN", s_EnemySinemonDefenceTurn);
    AddDefence("ENEMY_FAKER_NOKOTAROU_DEFENCE_TURN", s_EnemyFakerNokotarouDefenceTurn);
    AddDefenceAttr("ENEMY_BATTEN_LEADER_DEFENCE_ATTR_MUTEKI", s_EnemyBattenLeaderDefenceAttrMuteki);
    AddDefence("ENEMY_YAMI_NOKO_DEFENCE_TURN", s_EnemyYamiNokoDefenceTurn);
    AddDefence("ENEMY_HYPER_TOGEZO_DEFENCE_TURN", s_EnemyHyperTogezoDefenceTurn);
    AddDefenceAttr("ENEMY_HYPER_TOGEZO_DEFENCE_ATTR_TURN", s_EnemyHyperTogezoDefenceAttrTurn);
    AddDefence("ENEMY_HYPER_TOGEZO_DEFENCE_GUARD", s_EnemyHyperTogezoDefenceGuard);
    AddDefenceAttr("ENEMY_HYPER_TOGEZO_DEFENCE_ATTR_GUARD", s_EnemyHyperTogezoDefenceAttrGuard);
    AddDefence("ENEMY_YAMITOGEDARUMA_DEFENCE_TURN", s_EnemyYamitogedarumaDefenceTurn);
    AddRegistStatus("ENEMY_GESSO_REGIST_STATUS_CEIL", &s_EnemyGessoRegistStatusCeil);
    AddRegistStatus("ENEMY_GESSO_REGIST_STATUS_TURN", &s_EnemyGessoRegistStatusTurn);
    AddRegistStatus("ENEMY_TOGENOKO_REGIST_STATUS_TURN", &s_EnemyTogenokoRegistStatusTurn);
    AddRegistStatus("ENEMY_TOGENOKO_REGIST_STATUS_GUARD", &s_EnemyTogenokoRegistStatusGuard);
    AddRegistStatus("ENEMY_TOGEZO_REGIST_STATUS_TURN", &s_EnemyTogezoRegistStatusTurn);
    AddRegistStatus("ENEMY_TOGEZO_REGIST_STATUS_GUARD", &s_EnemyTogezoRegistStatusGuard);
    AddRegistStatus("ENEMY_TOGENOKO_ACE_REGIST_STATUS_TURN", &s_EnemyTogenokoAceRegistStatusTurn);
    AddRegistStatus("ENEMY_TOGENOKO_ACE_REGIST_STATUS_GUARD", &s_EnemyTogenokoAceRegistStatusGuard);
    AddRegistStatus("ENEMY_HYPER_TOGEZO_REGIST_STATUS_TURN", &s_EnemyHyperTogezoRegistStatusTurn);
    AddRegistStatus("ENEMY_HYPER_TOGEZO_REGIST_STATUS_GUARD", &s_EnemyHyperTogezoRegistStatusGuard);
}

}  // namespace data

/** The audience kinds' Japanese names, by AUDIENCE_KIND_*. */
extern const char* const s_AudienceKindNames[AUDIENCE_KIND_NUM] = {
    "キノピオ",
    "キノピオ_中",
    "キノピオ_大",
    "第三勢力構成員",
    "テレサ",
    "ハンマーブロス",
    "ホネノコ",
    "ヘイホー",
    "パンジーさん",
    "プニ族",
    "ノコノコ",
    "ヘビーボム",
    "クリボー",
    "パックンフラワー",
    "ルイージ",
    "黒子ヘイホー（プレイヤー）",
    "黒子ヘイホー（プレイヤー、二人目）",
    "黒子ヘイホー（敵）",
    "黒子ヘイホー（敵、二人目）",
};

/** The suffix of an audience kind's name for each stage set (PouchData::batStageSet). */
extern const char* const s_AudienceStageSetSuffix[] = {
    "",
    "_小",
    "_中",
    "_大",
};

// The data of audience kind `kind`; defined in src/wld/btl/handles.cpp.
// FAKE: a file apart, so that the compiler inlines it late, and noinline, so that LoadData calls
// SetupAudienceKindParams.
const AudienceData* FindAudienceKindDataFake(s64 kind, bool baseOnly);

#include "fake.h"
__attribute__((noinline)) void SetupAudienceKindParams(bool baseOnly) {
    for (s32 i = 0; i < AUDIENCE_KIND_NUM; i++) {
        const AudienceData* data = FindAudienceKindDataFake(i, baseOnly);
        AudienceKindParam& param = g_AudienceKindParams[i];
        param.m_Model = data->m_Model;
        param.m_SpWeight = data->m_SpWeight;
        param.m_Flags = data->m_Flags;
        param.m_Items = data->m_Items;
        param.m_ItemOffsetX = data->m_ItemOffsetX;
        f32 offsetY = data->m_ItemOffsetY;
        // FAKE: hides the number from the compiler.
        FAKE_VALUE_FP(offsetY);
        param.m_ItemOffsetY = offsetY;
        param.m_Anims = data->m_Anims;
        param.m_KindData = &data->m_KindData;
    }
}

namespace data {

/** The placements of `area` and the common ones, into the current category. */
static void LoadDisposModules(const char* area) {
    char path[0x100];
    sprintf(path, "%s/dispos/%s/data_BattleDispos.elf", "contents:/data/battle", area);
    g_DisposRes = res::g_ResManager->loadNow<res::ResElf>(path);
    sprintf(path, "%s/dispos/bti/data_BattleDispos.elf", "contents:/data/battle");
    g_DisposCommonRes = res::g_ResManager->loadNow<res::ResElf>(path);
}

void LoadMapDispos(const char* area) {
    res::PushCategory(res::RES_CATEGORY_MAP);
    if (area != nullptr) {
        LoadDisposModules(area);
    }
    res::g_ResManager->popCategory();
}

/** Loads the battle placements of `area` and the common ones ahead of time. */
void PreloadDispos(const char* area) {
    res::PushCategory(res::RES_CATEGORY_MAP_CACHE);
    if (area != nullptr) {
        char path[0x100];
        sprintf(path, "%s/dispos/%s/data_BattleDispos.elf", "contents:/data/battle", area);
        g_DisposRes = res::g_ResManager->load<res::ResElf>(path);
        sprintf(path, "%s/dispos/bti/data_BattleDispos.elf", "contents:/data/battle");
        g_DisposCommonRes = res::g_ResManager->load<res::ResElf>(path);
    }
    res::g_ResManager->popCategory();
}

/**
 * The names of the Yoshi's three models in one colour: from the front, from the back and as dots. Names
 * invented.
 */
struct YoshiColorModels {
    const char* m_Model;
    const char* m_Back;
    const char* m_Dot;
};
/** The Yoshi's models by its colour (PouchParty::color). */
static const YoshiColorModels s_YoshiColorModels[] = {
    {"YOSB", "YOSB_Back", "YOSB_Dot"},
    {"YOSBR", "YOSBR_Back", "YOSBR_Dot"},
    {"YOSBB", "YOSBB_Back", "YOSBB_Dot"},
    {"YOSBO", "YOSBO_Back", "YOSBO_Dot"},
    {"YOSBP", "YOSBP_Back", "YOSBP_Dot"},
    {"YOSBBL", "YOSBBL_Back", "YOSBBL_Dot"},
    {"YOSBW", "YOSBW_Back", "YOSBW_Dot"},
};

/**
 * Loads the resources of the group `group` (the first group when none is called that) as common resources,
 * then the models of the pouch's Yoshi colour.
 */
void LoadResources(const char* group) {
    res::PushCategory(res::RES_CATEGORY_COMMON);
    const ResourceGroup* groups = static_cast<const ResourceGroup*>(
        g_ResourceDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_resourceData"));
    const ResourceGroup* found = groups;
    if (found->m_Name != nullptr && strcmp(found->m_Name, group) != 0) {
        const ResourceGroup* it = found;
        while (it[1].m_Name != nullptr) {
            bool match = strcmp(it[1].m_Name, group) == 0;
            it++;
            if (match) {
                found = it;
                break;
            }
        }
    }
    char path[0x100];
    for (s32 i = 0; i < found->m_EntryNum; i++) {
        const ResourceEntry& entry = found->m_Entries[i];
        switch (entry.m_Kind) {
        case RESOURCE_MODEL:
            sprintf(path, "contents:/%s/%s.bfres", entry.m_Dir, entry.m_Name);
            res::g_ResManager->load<res::ResModel>(path);
            break;
        case RESOURCE_TEXTURE:
            sprintf(path, "contents:/%s/%s.bntx", entry.m_Dir, entry.m_Name);
            res::g_ResManager->load<res::ResTexture>(path);
            break;
        case RESOURCE_SCRIPT:
            sprintf(path, "contents:/%s/%s.bin", entry.m_Dir, entry.m_Name);
            if (entry.m_GlobalSearch) {
                res::g_ResManager->load<res::ResScript>(path, false, true);
            } else {
                res::g_ResManager->load<res::ResScript>(path);
            }
            break;
        case RESOURCE_FILE:
            sprintf(path, "contents:/%s/%s", entry.m_Dir, entry.m_Name);
            res::g_ResManager->load<res::ResFile>(path);
            break;
        case RESOURCE_ELF:
            sprintf(path, "contents:/%s/%s", entry.m_Dir, entry.m_Name);
            res::g_ResManager->load<res::ResElf>(path);
            break;
        }
    }
    const YoshiColorModels& yoshi = s_YoshiColorModels[pouch::g_PouchData->party[pouch::PARTY_YOSHI].color];
    sprintf(path, "contents:/character/pera/%s.bfres", yoshi.m_Model);
    res::g_ResManager->load<res::ResModel>(path);
    sprintf(path, "contents:/character/pera/%s.bfres", yoshi.m_Back);
    res::g_ResManager->load<res::ResModel>(path);
    sprintf(path, "contents:/character/pera/%s.bfres", yoshi.m_Dot);
    res::g_ResManager->load<res::ResModel>(path);
    res::g_ResManager->popCategory();
}

ParamData* GetParamData(const char* name, s32 index) {
    ParamData* data = static_cast<ParamData*>(
        g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_Data"));
    s32 num = *static_cast<s32*>(g_ParamDataRes.getAs<res::ResElf>()->getSymbol("wld::btl::data::s_DataNum"));
    bool found = false;
    s32 n = 0;
    for (s32 i = 0; i < num; i++, data++) {
        if (found) {
            if (n == index) {
                return data;
            }
        } else if (data->m_Name != nullptr && strcmp(data->m_Name, name) == 0) {
            if (index == 0) {
                return data;
            }
            found = true;
            n = 0;
        }
        n++;
    }
    return nullptr;
}

/**
 * Loads the battle placements of the area a battle setup table is for ("btlsetup_<area>_tbl"); nothing for
 * another name.
 */
void LoadDisposForSetupTable(const char* table) {
    const char* area;
    if (strcmp(table, "btlsetup_bom_tbl") == 0) {
        area = "bom";
    } else if (strcmp(table, "btlsetup_gor_tbl") == 0) {
        area = "gor";
    } else if (strcmp(table, "btlsetup_tik_tbl") == 0) {
        area = "tik";
    } else if (strcmp(table, "btlsetup_gon_tbl") == 0) {
        area = "gon";
    } else if (strcmp(table, "btlsetup_mri_tbl") == 0) {
        area = "mri";
    } else if (strcmp(table, "btlsetup_nok_tbl") == 0) {
        area = "nok";
    } else if (strcmp(table, "btlsetup_hei_tbl") == 0) {
        area = "hei";
    } else if (strcmp(table, "btlsetup_aji_tbl") == 0) {
        area = "aji";
    } else if (strcmp(table, "btlsetup_tou_tbl") == 0) {
        area = "tou";
    } else if (strcmp(table, "btlsetup_dou_tbl") == 0) {
        area = "dou";
    } else if (strcmp(table, "btlsetup_las_tbl") == 0) {
        area = "las";
    } else if (strcmp(table, "btlsetup_muj_tbl") == 0) {
        area = "muj";
    } else if (strcmp(table, "btlsetup_jin_tbl") == 0) {
        area = "jin";
    } else if (strcmp(table, "btlsetup_rsh_tbl") == 0) {
        area = "rsh";
    } else if (strcmp(table, "btlsetup_moo_tbl") == 0) {
        area = "moo";
    } else if (strcmp(table, "btlsetup_eki_tbl") == 0) {
        area = "eki";
    } else if (strcmp(table, "btlsetup_jon_tbl") == 0) {
        area = "jon";
    } else if (strcmp(table, "btlsetup_gra_tbl") == 0) {
        area = "gra";
    } else if (strcmp(table, "btlsetup_win_tbl") == 0) {
        area = "win";
    } else if (strcmp(table, "btlsetup_pik_tbl") == 0) {
        area = "pik";
    } else if (strcmp(table, "btlsetup_usu_tbl") == 0) {
        area = "usu";
    } else if (strcmp(table, "btlsetup_hom_tbl") == 0) {
        area = "hom";
    } else if (strcmp(table, "btlsetup_test_tbl") == 0) {
        area = "test";
    } else {
        return;
    }
    LoadDispos(area);
}

void LoadDispos(const char* area) {
    if (!pouch::g_PouchData->battleEntryFlag) {
        return;
    }
    g_DisposArea = area;
    res::PushCategory(res::RES_CATEGORY_MAP);
    LoadDisposModules(area);
    res::g_ResManager->popCategory();
}

/** The stage called `name` of the area's placements module, else of the common one, else null. */
BattleStageData* GetBattleStageData(const char* name) {
    BattleStageData* stage =
        static_cast<BattleStageData*>(GetModuleSymbol(g_DisposRes, "wld::btl::data::btlstage_tbl"));
    for (; stage->m_Name != nullptr; stage++) {
        if (strcmp(stage->m_Name, name) == 0) {
            return stage;
        }
    }
    stage = static_cast<BattleStageData*>(GetModuleSymbol(g_DisposCommonRes, "wld::btl::data::btlstage_tbl"));
    for (; stage->m_Name != nullptr; stage++) {
        if (strcmp(stage->m_Name, name) == 0) {
            return stage;
        }
    }
    return nullptr;
}

/**
 * The audience setting called `name` (AUDIENCE_SETTING_*), AUDIENCE_SETTING_NORMAL for an
 * unknown name.
 */
s32 GetAudienceSetting(const char* name) {
    if (strcmp(name, "通常") == 0) {
        return AUDIENCE_SETTING_NORMAL;
    }
    if (strcmp(name, "ステージ２ボスバトル") == 0) {
        return AUDIENCE_SETTING_STAGE2_BOSS;
    }
    if (strcmp(name, "満席設定") == 0) {
        return AUDIENCE_SETTING_FULL;
    }
    if (strcmp(name, "首領戦設定") == 0) {
        return AUDIENCE_SETTING_BOSS;
    }
    if (strcmp(name, "バラエティ満席") == 0) {
        return AUDIENCE_SETTING_VARIETY_FULL;
    }
    if (strcmp(name, "バラエティ満席ヘビーボム抜き") == 0) {
        return AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB;
    }
    if (strcmp(name, "バラエティ満席ヘビーボム・テレサ・パンジーさん抜き") == 0) {
        return AUDIENCE_SETTING_VARIETY_FULL_NO_HEAVY_BOMB_TERESA_PANSY;
    }
    return AUDIENCE_SETTING_NORMAL;
}

weapon::DamageFunction GetDamageFunction(const char* name) {
    if (name == nullptr) {
        return nullptr;
    }
    if (strcmp(name, "weaponGetPowerDefault") == 0) {
        return weapon::weaponGetPowerDefault;
    }
    if (strcmp(name, "weaponGetPowerFromMarioJumpLv") == 0) {
        return weapon::weaponGetPowerFromMarioJumpLv;
    }
    if (strcmp(name, "weaponGetPowerFromMarioHammerLv") == 0) {
        return weapon::weaponGetPowerFromMarioHammerLv;
    }
    if (strcmp(name, "weaponGetFPPowerDefault") == 0) {
        return weapon::weaponGetFPPowerDefault;
    }
    if (strcmp(name, "weaponGetPowerOverlapJump1") == 0) {
        return weapon::weaponGetPowerOverlapJump1;
    }
    if (strcmp(name, "weaponGetPowerOverlapHammer1") == 0) {
        return weapon::weaponGetPowerOverlapHammer1;
    }
    if (strcmp(name, "weaponGetPowerFromPartyAttackLv") == 0) {
        return weapon::weaponGetPowerFromPartyAttackLv;
    }
    if (strcmp(name, "weaponGetPowerFromGulliblePartyAttackLv") == 0) {
        return weapon::weaponGetPowerFromGulliblePartyAttackLv;
    }
    if (strcmp(name, "weaponGetACOutputParam") == 0) {
        return weapon::weaponGetACOutputParam;
    }
    if (strcmp(name, "weaponGetPowerHPHalf") == 0) {
        return weapon::weaponGetPowerHPHalf;
    }
    if (strcmp(name, "weaponGetPowerHPHalf2") == 0) {
        return weapon::weaponGetPowerHPHalf2;
    }
    if (strcmp(name, "weaponGetFPPowerFPHalf") == 0) {
        return weapon::weaponGetFPPowerFPHalf;
    }
    if (strcmp(name, "weaponGetPowerTatsumaki") == 0) {
        return weapon::weaponGetPowerTatsumaki;
    }
    if (strcmp(name, "weaponGetPower_Deka") == 0) {
        return weapon::weaponGetPower_Deka;
    }
    if (strcmp(name, "weaponGetPower_Scissor") == 0) {
        return weapon::weaponGetPower_Scissor;
    }
    if (strcmp(name, "weaponGetPower_ZubaStar") == 0) {
        return weapon::weaponGetPower_ZubaStar;
    }
    if (strcmp(name, "weaponGetPower_Gonbaba") == 0) {
        return weapon::weaponGetPower_Gonbaba;
    }
    if (strcmp(name, "weaponGetPowerSlotPoisonKinokoHP") == 0) {
        return weapon::weaponGetPowerSlotPoisonKinokoHP;
    }
    if (strcmp(name, "weaponGetPowerSlotPoisonKinokoFP") == 0) {
        return weapon::weaponGetPowerSlotPoisonKinokoFP;
    }
    return nullptr;
}

void AddWeapon(const char* name, WEAPON* weapon) {
    if (g_WeaponTable.Get(name) != nullptr) {
        return;
    }
    weapon->m_Name = name;
    g_WeaponTable.Append(name, weapon);
}

/** Adds the action command data `name` unless there is one. */
void AddWeaponAC(const char* name, WeaponAC* data) {
    if (g_WeaponACTable.Get(name) != nullptr) {
        return;
    }
    data->m_Name = name;
    g_WeaponACTable.Append(name, data);
}

void AddUnitPartsFixData(const char* name, UNITPARTSFIXDATA* data) {
    g_UnitPartsFixDataTable.Add(name, data);
}

/** Adds the defence values `name` unless there are some. */
void AddDefence(const char* name, s32* data) {
    if (g_DefenceTable.Get(name) != nullptr) {
        return;
    }
    g_DefenceTable.Append(name, data);
}

/** Adds the defence attributes `name` unless there are some. */
void AddDefenceAttr(const char* name, s32* data) {
    if (g_DefenceAttrTable.Get(name) != nullptr) {
        return;
    }
    g_DefenceAttrTable.Append(name, data);
}

void AddRegistStatus(const char* name, REGISTSTATUS* data) {
    g_RegistTable.Add(name, data);
}

WEAPON* GetWeapon(const char* name) {
    return g_WeaponTable.Find(name);
}

void AddUnitData(const char* name, UNITDATA* data) {
    g_UnitDataTable.Add(name, data);
}

void AddBattleData(const char* name, BATTLEDATA* data) {
    g_BattleDataTable.Add(name, data);
}

void AddEntryUnit(const char* name, ENTRYUNIT* data) {
    g_EntryUnitTable.Add(name, data);
}

/** Clears the weapon of the thrown present for AudienceWork::clear. */
// FAKE: in this file and not in work.cpp, so that the compiler inlines it late. The words are written through
// casts, because the bytes between the known members have no names.
void ClearWeaponFields(WEAPON* weapon) {
    u64* words = reinterpret_cast<u64*>(weapon);
    words[1] = 0;
    words[2] = 0;
    words[3] = 0;
    words[4] = 0;
    words[5] = 0;
    words[6] = 0;
    words[7] = 0;
    words[8] = 0;
    words[9] = 0;
    words[10] = 0;
    words[11] = 0;
    words[12] = 0;
    words[13] = 0;
    words[14] = 0;
    words[15] = 0;
    words[16] = 0;
    words[17] = 0;
    words[18] = 0;
    words[19] = 0;
    words[20] = 0;
    words[21] = 0;
    words[22] = 0;
    words[23] = 0;
    words[24] = 0;
    words[25] = 0;
    words[26] = 0;
    words[27] = 0;
    words[28] = 0;
    words[29] = 0;
    words[31] = 0;
    weapon->m_StageEffectRates[0] = 0;
    weapon->m_StageEffectRates[7] = 0;
    words[42] = 0;
    words[43] = 0;
    words[44] = 0;
    words[45] = 0;
    words[46] = 0;
    words[47] = 0;
    words[48] = 0;
    words[49] = 0;
    words[50] = 0;
    words[51] = 0;
    words[52] = 0;
    words[53] = 0;
    words[54] = 0;
    words[55] = 0;
    words[56] = 0;
    words[57] = 0;
    words[58] = 0;
    words[59] = 0;
    words[60] = 0;
    words[61] = 0;
    words[62] = 0;
    words[63] = 0;
    words[64] = 0;
    words[65] = 0;
    words[66] = 0;
    words[67] = 0;
    words[68] = 0;
}

}  // namespace data
}  // namespace btl
}  // namespace wld
