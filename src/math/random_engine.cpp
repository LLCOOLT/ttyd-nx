// The state of the script random generator (the script functions are in random.cpp).

#include "math/random.h"

namespace math {

// Opens "/dev/urandom" and seeds the engine from it.
std::random_device g_RandomDevice;
std::mt19937 g_RandomEngine(g_RandomDevice());

/**
 * A second copy of Randf(min, max) that reaches the engine directly (the puni's direction wait,
 * mri::puniMoveMain).
 */
f32 RandRange(f32 min, f32 max) {
    std::uniform_real_distribution<f32> dist(min, max);
    return dist(g_RandomEngine);
}

}  // namespace math
