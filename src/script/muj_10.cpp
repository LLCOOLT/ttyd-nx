// The script namespace `muj_10`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace muj_10_native {
HIDDEN void suifu_option_init_func();
HIDDEN void suifu_option_func();
HIDDEN void nannpc_senin_event_init();
HIDDEN void set_elmosalpha_func();
HIDDEN void suifu_stepping_back();
}  // namespace muj_10_native

using namespace muj_10_native;


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(45.0f, -2.5f, 0.0f);

// The script API of namespace `muj_10`.
static as::RegisterGlobalFunction s_suifu_option_init_func("muj_10", asFUNCTION(suifu_option_init_func), "void suifu_option_init_func()");
static as::RegisterGlobalFunction s_suifu_option_func("muj_10", asFUNCTION(suifu_option_func), "void suifu_option_func(as_f32 ypos)");
static as::RegisterGlobalFunction s_nannpc_senin_event_init("muj_10", asFUNCTION(nannpc_senin_event_init), "void nannpc_senin_event_init()");
static as::RegisterGlobalFunction s_set_elmosalpha_func("muj_10", asFUNCTION(set_elmosalpha_func), "void set_elmosalpha_func()");
static as::RegisterGlobalFunction s_suifu_stepping_back("muj_10", asFUNCTION(suifu_stepping_back), "void suifu_stepping_back()");
