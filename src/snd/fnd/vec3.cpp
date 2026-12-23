// snd::fnd::Vec3 has only inline members; this file is where the program's copy of its vtable is.

#include "snd/fnd/vec3.h"

namespace snd {
namespace fnd {

// FAKE: a construction that makes this unit emit the vtable.
Vec3 MakeVec3() { return Vec3(); }

}  // namespace fnd
}  // namespace snd
