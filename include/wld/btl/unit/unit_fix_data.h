#pragma once

// The fixed data of the battle unit kinds and the units they place, defined by the data files under
// src/wld/btl/unit/{boss,enemy,mario,mapobj,npc,party}. Each file holds a kind's UNITFIXDATA, its
// data tables (data::BATTLEDATA, wld/btl/unit/btlunit.h) and the ENTRYUNITs of the units it summons.
// The files' static initialisers fill them all; the battle data module registers them by name.

#include "math/vector.h"
#include "types.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"

namespace wld {
namespace btl {
namespace data {

// The fixed data of a unit kind (RTTI wld::btl::data::UNITFIXDATA, the entries of
// g_UnitFixDataTable, registered under the kind's Japanese name).
struct UNITFIXDATA {
    UNITFIXDATA(const char* basicParam, u32 flags, const char* registStatus, u8 group, const char* parts,
                const char* initEvent, BATTLEDATA* dataTable)
        : m_BasicParam(basicParam), m_Flags(flags), m_RegistStatus(registStatus), m_Group(group), m_Parts(parts),
          m_InitEvent(initEvent), m_DataTable(dataTable), pad_38(0) {}

    // The names of the kind's entries in g_UnitDataTable ("ENEMY_KURIBOO_BASIC_PARAM") and
    // g_RegistTable.
    const char* m_BasicParam;
    u32 m_Flags;
    const char* m_RegistStatus;
    u8 m_Group;
    // The name of the kind's parts in g_UnitPartsFixDataTable.
    const char* m_Parts;
    // The event the unit starts with.
    const char* m_InitEvent;
    // The events and values the unit gives by index (BTLUNIT::getData), ended by an index of 0.
    BATTLEDATA* m_DataTable;
    s32 pad_38;
};

// A unit a battle places (RTTI wld::btl::data::ENTRYUNIT, the entries of g_EntryUnitTable), laid
// out like the GameCube game's BattleUnitSetup.
struct ENTRYUNIT {
    // The unit kind, by its name in g_UnitFixDataTable.
    const char* m_Name;
    s32 m_Alliance;
    // 0x4000001 or 0x4000004.
    u32 m_AttackPhase;
    math::Vec3 m_Position;
    s32 m_UnitWork[4];
    s32 pad_30;
    const void* m_ItemDropTable;
};

}  // namespace data
}  // namespace btl
}  // namespace wld
