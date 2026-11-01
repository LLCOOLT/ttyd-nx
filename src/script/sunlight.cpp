// The script namespace `sunlight`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace sunlight_native {
HIDDEN void Setup();
}  // namespace sunlight_native

using namespace sunlight_native;


// The script API of namespace `sunlight`.
static as::RegisterGlobalFunction s_Setup("sunlight", asFUNCTION(Setup), "void Setup(chr::Handle handle, const string& id, float dist, float limit_z, const math::Vec3& offset)");
