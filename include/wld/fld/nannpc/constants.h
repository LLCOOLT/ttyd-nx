#pragma once

// The flags of the crowd NPCs, with the names the scripts have for them (src/script/nannpc.cpp).

#include "types.h"

namespace wld {
namespace fld {
namespace nannpc {

// NanNpc::flags.
const s32 NANNPC_FLAG_NoDisp = 2;  // hidden
const s32 NANNPC_FLAG_Option = 4;  // Separate keeps it apart from the others

// Work::flags.
const s32 NANNPCWORK_FLAG_Alpha = 1;  // the crowd is sorted by depth, to be drawn see-through

// MassNpc::flags.
const s32 EXTPOSE_FLAG_DispOn = 1 << 0;     // shown
const s32 EXTPOSE_FLAG_Pera = 1 << 1;       // turned to the camera, as paper
const s32 EXTPOSE_FLAG_ShadowOff = 1 << 2;  // without a shadow
const s32 EXTPOSE_FLAG_DirectMtx = 1 << 3;  // MassNpc::mtx is set by the owner; the crowd only adds the position
const s32 EXTPOSE_FLAG_ShadowFix = 1 << 4;  // the shadow at MassNpc::shadowY

}  // namespace nannpc
}  // namespace fld
}  // namespace wld
