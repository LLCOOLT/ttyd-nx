#pragma once

// Fixed-size types used by game code. The game's script engine registers the same names
// (`f32`, `s32`, ... and `as_f32`, `as_s32`, ...) as typedefs of the AngelScript primitives.

#include <stddef.h>
#include <stdint.h>

#include "fake.h"

typedef int8_t s8;
typedef int16_t s16;
typedef int32_t s32;
typedef int64_t s64;
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
typedef float f32;
typedef double f64;
