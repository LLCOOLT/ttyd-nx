// The sound library's flag name table (a snd::fnd::Crc32List, whose inline destructors are emitted here) and
// its back end pointer. The static initializer builds the one and clears the other.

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
