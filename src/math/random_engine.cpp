// The script random generator's state. The natives in random.cpp reach both objects through the
// GOT, so the original defines them in a different file from the natives: the math library's
// unit that ends with its static initialiser (0x71002867f0), after math::Quat.

#include "math/random.h"

namespace math {

// 0x71002867f0 (_GLOBAL__sub_I_quat.cpp): opens "/dev/urandom" and seeds the engine from it.
std::random_device g_RandomDevice;
std::mt19937 g_RandomEngine(g_RandomDevice());

// 0x7100286570: a second copy of Randf(min, max) that reaches the engine directly (the puni's
// direction wait, mri::puniMoveMain).
f32 RandRange(f32 min, f32 max) {
    std::uniform_real_distribution<f32> dist(min, max);
    return dist(g_RandomEngine);
}

}  // namespace math
