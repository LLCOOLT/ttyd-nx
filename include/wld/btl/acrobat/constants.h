#pragma once

// The constants registered in script namespace btl::acrobat, in the order
// main stores them (.rodata).

#include "types.h"

namespace wld {
namespace btl {
namespace acrobat {

const s32 ACROBAT_SUCCESS = 2;
const s32 ACROBAT_NOTRY = 1;
const s32 ACROBAT_PROGRESS = 0;
const s32 ACROBAT_FAILED = -1;
const s32 ACROBAT_FAILED_PREMATURE = -1;
const s32 ACROBAT_FAILED_LATER = -2;

}  // namespace acrobat
}  // namespace btl
}  // namespace wld
