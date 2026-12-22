#pragma once

// Reading of the collision files beyond CCollisionReader's inline members (global/c_mesh_wii_u.h).

#include "global/c_mesh_wii_u.h"
#include "types.h"

// Copies the next `size` bytes into `dst`, a byte at a time. Defined in c_mesh_wii_u.cpp and inlined at the link: main
// keeps the 48-byte loop of CBShapeDataWiiU::Load (0x7100208958), which a size known at compile time would unroll.
void ReadBytes(CCollisionReader* reader, void* dst, u32 size);
