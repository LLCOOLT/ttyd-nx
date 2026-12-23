#pragma once

// Random numbers for scripts: `as_f32 Randf(as_f32 max)`, `void Seed(as_u32 seed)`, ...

#include <random>

#include "types.h"

namespace math {

// The shared generator behind every script random call, and the device that seeds it.
extern std::random_device g_RandomDevice;
extern std::mt19937 g_RandomEngine;

f32 Randf(f32 max);
s32 Randi(s32 max);
f32 Randf(f32 min, f32 max);
s32 Randi(s32 min, s32 max);
void Seed(u32 seed);
void Seed();

}  // namespace math
