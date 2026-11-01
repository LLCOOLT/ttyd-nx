// The script namespace `kpa`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace kpa_native {
HIDDEN void SetupScrollBg();
}  // namespace kpa_native

using namespace kpa_native;


// The script API of namespace `kpa`.
static as::RegisterGlobalFunction s_SetupScrollBg("kpa", asFUNCTION(SetupScrollBg), "void SetupScrollBg(chr::Handle handle, float animSpeed, bool isFollowX)");
