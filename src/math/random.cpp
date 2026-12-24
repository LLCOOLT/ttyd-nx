#include "math/random.h"

#include "as/register.h"

namespace math {

/** A random number from 0 to `max`. */
f32 Randf(f32 max) {
    std::uniform_real_distribution<f32> dist(0.0f, max);
    return dist(g_RandomEngine);
}

/** A random whole number from 0 to `max`, both included. */
s32 Randi(s32 max) {
    std::uniform_int_distribution<s32> dist(0, max);
    return dist(g_RandomEngine);
}

/** A random number from `min` to `max`. */
f32 Randf(f32 min, f32 max) {
    std::uniform_real_distribution<f32> dist(min, max);
    return dist(g_RandomEngine);
}

/** A random whole number from `min` to `max`, both included. */
s32 Randi(s32 min, s32 max) {
    std::uniform_int_distribution<s32> dist(min, max);
    return dist(g_RandomEngine);
}

/** Starts the row of random numbers that `seed` stands for. */
void Seed(u32 seed) {
    g_RandomEngine.seed(seed);
}

/** Starts a new row of random numbers, from the number the console gives. */
void Seed() {
    g_RandomEngine.seed(g_RandomDevice());
}

}  // namespace math

/** The script API of the random functions (namespace `math`). */
static as::RegisterGlobalFunction s_RandfMax("math", asFUNCTIONPR(math::Randf, (f32), f32), "as_f32 Randf(as_f32 max)");
static as::RegisterGlobalFunction s_RandiMax("math", asFUNCTIONPR(math::Randi, (s32), s32), "as_s32 Randi(as_s32 max)");
static as::RegisterGlobalFunction s_Randf("math", asFUNCTIONPR(math::Randf, (f32, f32), f32),
                                          "as_f32 Randf(as_f32 min, as_f32 max)");
static as::RegisterGlobalFunction s_Randi("math", asFUNCTIONPR(math::Randi, (s32, s32), s32),
                                          "as_s32 Randi(as_s32 min, as_s32 max)");
static as::RegisterGlobalFunction s_SeedValue("math", asFUNCTIONPR(math::Seed, (u32), void), "void Seed(as_u32 seed)");
static as::RegisterGlobalFunction s_Seed("math", asFUNCTIONPR(math::Seed, (), void), "void Seed()");
