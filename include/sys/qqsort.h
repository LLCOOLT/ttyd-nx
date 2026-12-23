#pragma once

// Qqsort (the GameCube release's name, system.c): sorts an array by sorting pointers to its elements,
// then moving each element once.

#include <stddef.h>

#include "types.h"

// The comparison qqsort sorts by: negative, zero or positive, as for qsort.
typedef s32 (*QQSortCompare)(const void* a, const void* b);

/** Sorts the `num` elements of `size` bytes at `base`. At most 3072 elements of at most 512 bytes. */
void qqsort(void* base, size_t num, size_t size, QQSortCompare compare);

/** Sorts the `num` pointers at `ptrs` by the elements they point at, with qqsort's comparison. */
void qqsortPointers(void** ptrs, size_t num);
