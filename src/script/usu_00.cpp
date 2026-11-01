// The script namespace `usu_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace usu_00_native {
HIDDEN void ExtEntry();
HIDDEN void KpaSenZakoSyugo();
HIDDEN void KpaSenTogeSyugo();
}  // namespace usu_00_native

using namespace usu_00_native;


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(25.0f, 0.0f, -13.0f);

// The script API of namespace `usu_00`.
static as::RegisterGlobalFunction s_ExtEntry("usu_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_KpaSenZakoSyugo("usu_00", asFUNCTION(KpaSenZakoSyugo), "void KpaSenZakoSyugo()");
static as::RegisterGlobalFunction s_KpaSenTogeSyugo("usu_00", asFUNCTION(KpaSenTogeSyugo), "void KpaSenTogeSyugo()");
