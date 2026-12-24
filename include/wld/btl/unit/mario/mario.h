#pragma once

// Mario's battle unit (unit wld/btl/unit/mario/mario).

#include "types.h"

namespace wld {
namespace btl {
namespace unit {
namespace mario {

// The unit work slot of Mario's that holds the step of the Tattle window (DICTIONARY_STEP_*).
const s32 MARIO_WORK_DICTIONARY = 9;

/** One step of the Tattle window about the unit `targetId`, for the unit `unitId` (btl::unit::mario::_dictionary). */
void MarioDictionary(u32 unitId, u32 targetId, u32 targetPartsId);

}  // namespace mario
}  // namespace unit
}  // namespace btl
}  // namespace wld
