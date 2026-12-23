// snd::fnd::Crc32List::List: its destructors (0x710003b7dc, and the deleting destructor 0x710003b830)
// are defined inline in snd/fnd/crc32_list.h: main inlines them into Crc32List's destructors
// (0x710002da74, 0x710003b71c), which this unit's library compiles without link-time inlining.
//
// The unit also defines the sound library's back end pointer and its flag name table; its static
// initializer (0x710003d040) clears the one and builds the other.

#include "snd/fnd/crc32_list.h"
#include "snd/target/base.h"

namespace snd {

namespace {
// The null back end that the pointer starts out with.
target::Base* NoTarget() { return nullptr; }
}  // namespace

// FAKE: the original clears the pointer in the static initializer (a dynamic `str xzr`), which a
// constant initializer would put in .bss instead; its real declaration is probably a small holder.
target::Base* g_Target = NoTarget();
fnd::Crc32List g_FlagNames;

}  // namespace snd
