#pragma once

#include "types.h"

// wld::fld::nannpc::MassNpc::flags: one character of a large crowd, by the scripts' names for the bits
// (src/script/nannpc.cpp registers them).
const s32 EXTPOSE_FLAG_DispOn = 1 << 0;
const s32 EXTPOSE_FLAG_Pera = 1 << 1;       // turns to the camera, as paper does
const s32 EXTPOSE_FLAG_ShadowOff = 1 << 2;
const s32 EXTPOSE_FLAG_DirectMtx = 1 << 3;
const s32 EXTPOSE_FLAG_ShadowFix = 1 << 4;  // the shadow stays at MassNpc::shadowY
