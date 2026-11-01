// The script namespace `rsh_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace rsh_00_native {
HIDDEN void ExtEntry();
HIDDEN void evt_moamoa_set_one();
HIDDEN void evt_moamoa_set_seq_all();
}  // namespace rsh_00_native

using namespace rsh_00_native;


// The script API of namespace `rsh_00`.
static as::RegisterGlobalFunction s_ExtEntry("rsh_00", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_evt_moamoa_set_one("rsh_00", asFUNCTION(evt_moamoa_set_one), "void evt_moamoa_set_one(int no, math::Vec3& pos)");
static as::RegisterGlobalFunction s_evt_moamoa_set_seq_all("rsh_00", asFUNCTION(evt_moamoa_set_seq_all), "void evt_moamoa_set_seq_all(int seq)");
