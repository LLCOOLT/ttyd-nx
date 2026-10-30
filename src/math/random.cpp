#include "math/random.h"

namespace math {

std::random_device g_RandomDevice;
std::mt19937 g_RandomEngine;

f32 Randf(f32 max) {
    std::uniform_real_distribution<f32> dist(0.0f, max);
    return dist(g_RandomEngine);
}

s32 Randi(s32 max) {
    std::uniform_int_distribution<s32> dist(0, max);
    return dist(g_RandomEngine);
}

f32 Randf(f32 min, f32 max) {
    std::uniform_real_distribution<f32> dist(min, max);
    return dist(g_RandomEngine);
}

s32 Randi(s32 min, s32 max) {
    std::uniform_int_distribution<s32> dist(min, max);
    return dist(g_RandomEngine);
}

void Seed(u32 seed) { g_RandomEngine.seed(seed); }

void Seed() { g_RandomEngine.seed(g_RandomDevice()); }

}  // namespace math
