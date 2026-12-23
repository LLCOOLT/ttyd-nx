#pragma once


#include "global/c_mesh_wii_u.h"
#include "types.h"

/** Copies the next `size` bytes into `dst`, a byte at a time. */
void ReadBytes(CCollisionReader* reader, void* dst, u32 size);
