// snd::fnd::Crc32List's destructors (inline in snd/fnd/crc32_list.h). This unit also defines the sound library's back end pointer and its flag name table; its static
// initializer clears the one and builds the other.

#include "snd/fnd/crc32_list.h"
#include "snd/target/base.h"

namespace snd {

namespace {
/** The null back end that the pointer starts out with. */
target::Base* NoTarget() { return nullptr; }
}  // namespace

// FAKE: the pointer is cleared through a call, so that it happens in the static initializer. Guess:
// its real declaration is a small holder.
target::Base* g_Target = NoTarget();
fnd::Crc32List g_FlagNames;

}  // namespace snd
