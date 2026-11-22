#pragma once

// qqsort (the GameCube release's name, system.c): sorts an array by sorting pointers to its
// elements, then moving each element once. The game's menus inline it (ui/hud_3's sort window).

#include <stddef.h>

#include "types.h"

// The comparison qqsort sorts by: negative, zero or positive, as for qsort.
typedef s32 (*QQSortCompare)(const void* a, const void* b);

// Sorts the `num` elements of `size` bytes at `base` (0x71003ff1f0). At most 3072 elements of at
// most 512 bytes.
void qqsort(void* base, size_t num, size_t size, QQSortCompare compare);

// Sorts the `num` pointers at `ptrs` by the elements they point at, with qqsort's comparison
// (0x71003ff360). Not decompiled yet.
void qqsortPointers(void** ptrs, size_t num);
