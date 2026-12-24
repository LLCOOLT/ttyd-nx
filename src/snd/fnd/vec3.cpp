// snd::fnd::Vec3 has only inline members; this file holds the program's copy of its virtual functions.

#include "snd/fnd/vec3.h"

namespace snd {
namespace fnd {

/** An empty vector. Nothing calls this. */
// FAKE: an invented function, which has the compiler write the virtual functions here.
Vec3 MakeVec3() {
    return Vec3();
}

}  // namespace fnd
}  // namespace snd
