// snd::fnd::Vec3 has only inline members, so every unit that builds one emits its vtable, and the
// first in link order provides the copy the others reach through the GOT. In main that copy is
// not in the effect units that use it, so it is emitted here.

#include "snd/fnd/vec3.h"

namespace snd {
namespace fnd {

// FAKE: a construction that makes this unit emit the vtable (docs/FAKES.md).
Vec3 MakeVec3() { return Vec3(); }

}  // namespace fnd
}  // namespace snd
