#pragma once

// Picking an entry of an item lot (wld/fld/item/data.h's ItemLotData).

#include "types.h"
#include "wld/fld/item/data.h"

namespace wld {
namespace fld {
namespace item {

// The entry of `lot` that index `index` (for the fixed entries) or the weight `weight` (for the
// others) picks, or null. Defined in wld/fld/item/manager.cpp: the script natives that pass
// constants inline it only at the link, so their loops keep the running weight.
const ItemLotData::Entry* PickLotEntry(const ItemLotData* lot, s32 index, u32 weight);

}  // namespace item
}  // namespace fld
}  // namespace wld
