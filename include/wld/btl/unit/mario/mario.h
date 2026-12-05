#pragma once

// Mario's battle unit (unit wld/btl/unit/mario/mario).

#include "types.h"

namespace wld {
namespace btl {
namespace unit {
namespace mario {

// The unit work slot of Mario's that holds the step of the Tattle window (MarioDictionary).
const s32 MARIO_WORK_DICTIONARY = 9;

// Tattles the unit with index `targetId` for the unit with index `unitId`
// (btl::unit::mario::_dictionary; 0x7100712e70).
void MarioDictionary(u32 unitId, u32 targetId, u32 targetPartsId);

}  // namespace mario
}  // namespace unit
}  // namespace btl
}  // namespace wld
