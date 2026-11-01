// The script namespace `hei_10`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace hei_10_native {
HIDDEN void evt_ext_entry();
HIDDEN void evt_chorobon_escape();
HIDDEN void evt_chorobon_wait();
}  // namespace hei_10_native

using namespace hei_10_native;


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(0.0f, 1.5f, 0.0f);

// The script API of namespace `hei_10`.
static as::RegisterGlobalFunction s_evt_ext_entry("hei_10", asFUNCTION(evt_ext_entry), "void evt_ext_entry(int pose_num)");
static as::RegisterGlobalFunction s_evt_chorobon_escape("hei_10", asFUNCTION(evt_chorobon_escape), "void evt_chorobon_escape()");
static as::RegisterGlobalFunction s_evt_chorobon_wait("hei_10", asFUNCTION(evt_chorobon_wait), "void evt_chorobon_wait()");
