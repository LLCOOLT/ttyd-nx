// The script random generator's state. The natives in random.cpp reach both objects through the
// GOT, so the original defines them in a different file from the natives (which one is not known).

#include "math/random.h"

namespace math {

std::random_device g_RandomDevice;
std::mt19937 g_RandomEngine;

}  // namespace math
