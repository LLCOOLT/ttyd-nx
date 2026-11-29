// The battle unit entry, 0x710071690c (13.0 KB).
// Written from the disassembly only; partial. What the function does, in order:
//   1. finds the first free slot of BattleWork::m_Units (64 slots at +0x38); null when full
//   2. takes a BTLUNIT from the unit pool (0x7102557bf0: free list of u16 at +0x10, count at
//      +0x18, buffer at +0x8, 0x1a10 a unit), memset 0x1a00 from +0x10, the HandlePtr
//      registration (g_HandleTable walk from the hint, serial++), then the inlined BTLUNIT
//      constructor (member initialisers) and the inlined BTLUNIT::clear() that sets them again
//   3. m_Units[slot] = unit; m_Id = slot; looks the kind up in g_UnitFixDataTable and
//      g_UnitDataTable; copies the names, the sizes and offsets from UNITDATA
//   4. clearAllStatus(); the REGISTSTATUS lookup; the unit work 0..3 from the setup
//   5. for each part of the UNITPARTSFIXDATA table of the kind (0x90 an entry): a UNITPARTS
//      from the parts pool (0x7102557c18, 0xa00 a part), its inlined constructor, linked after
//      the previous part and stored in m_PartsTable; the two StringFind<int> lookups
//      (0x7102573cd0, 0x7102573cf0) and the BATTLEPOSE table (0x7102573d30)
//   6. the jump, land and talk sounds from UNITDATA (+0x130, +0x138, +0x168); the pose table
//      walk of the body; the rest (from +0x2878) is NOT read yet.

#include "snd/fnd/crc32.h"
#include "wld/btl/battle.h"
#include "wld/btl/data/unit_data.h"
#include "wld/btl/unit/btlunit.h"
#include "wld/btl/unit/unit_fix_data.h"

namespace wld {
namespace btl {
namespace unit {

// 0x710071690c
BTLUNIT* BattleUnitEntry(data::ENTRYUNIT* entry) {
    s32 id;
    for (id = 0; id < 64; id++) {
        if (g_BattleWork->m_Units[id] == nullptr) {
            break;
        }
    }
    if (id == 64) {
        return nullptr;
    }
    // TODO: steps 2-6 above. Missing from the headers: the unit and parts pools (0x7102557bf0,
    // 0x7102557c18), BTLUNIT::clear, the UNITDATA members past the name (the rank at +0x30, the
    // offsets at +0x60-+0xf0, FP at +0x24, the sizes, the sounds at +0x130/+0x138/+0x168),
    // UNITFIXDATA's parts count, the REGISTSTATUS and BATTLEPOSE tables, and the entry's
    // position test against the "keep" value 0xcd6e6b28 (-2.5e8).
    (void)entry;
    return nullptr;
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
