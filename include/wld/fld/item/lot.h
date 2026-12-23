#pragma once

// Picking an entry of an item lot (wld/fld/item/data.h's ItemLotData).

#include "types.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace fld {
namespace item {

/**
 * The entry of `lot` that index `index` (for the fixed entries) or the weight `weight` (for the others) picks,
 * or null.
 */
const ItemLotData::Entry* PickLotEntry(const ItemLotData* lot, s32 index, u32 weight);

}  // namespace item
}  // namespace fld
}  // namespace wld
