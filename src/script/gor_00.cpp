// The script namespace `gor_00`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace gor_00_native {
HIDDEN void gundan1000tai_circle_pos_func();
HIDDEN void gundan1000tai_nannpc_init();
HIDDEN void gundan1000tai_setup();
HIDDEN void gundan1000tai_init();
HIDDEN void gundan1000tai_totsugeki();
HIDDEN void gundan1000tai_areacheck();
HIDDEN void gundan1000tai_totsuend();
HIDDEN void gundan1000tai_hosei();
HIDDEN void suifu100taikikan_init();
HIDDEN void suifu100taikikan_away();
}  // namespace gor_00_native

using namespace gor_00_native;


// The script API of namespace `gor_00`.
static as::RegisterGlobalFunction s_gundan1000tai_circle_pos_func("gor_00", asFUNCTION(gundan1000tai_circle_pos_func), "void gundan1000tai_circle_pos_func(math::Vec3& pos)");
static as::RegisterGlobalFunction s_gundan1000tai_nannpc_init("gor_00", asFUNCTION(gundan1000tai_nannpc_init), "void gundan1000tai_nannpc_init()");
static as::RegisterGlobalFunction s_gundan1000tai_setup("gor_00", asFUNCTION(gundan1000tai_setup), "int gundan1000tai_setup()");
static as::RegisterGlobalFunction s_gundan1000tai_init("gor_00", asFUNCTION(gundan1000tai_init), "void gundan1000tai_init()");
static as::RegisterGlobalFunction s_gundan1000tai_totsugeki("gor_00", asFUNCTION(gundan1000tai_totsugeki), "void gundan1000tai_totsugeki()");
static as::RegisterGlobalFunction s_gundan1000tai_areacheck("gor_00", asFUNCTION(gundan1000tai_areacheck), "void gundan1000tai_areacheck(float& mario_x, float& party_x)");
static as::RegisterGlobalFunction s_gundan1000tai_totsuend("gor_00", asFUNCTION(gundan1000tai_totsuend), "void gundan1000tai_totsuend()");
static as::RegisterGlobalFunction s_gundan1000tai_hosei("gor_00", asFUNCTION(gundan1000tai_hosei), "void gundan1000tai_hosei()");
static as::RegisterGlobalFunction s_suifu100taikikan_init("gor_00", asFUNCTION(suifu100taikikan_init), "void suifu100taikikan_init()");
static as::RegisterGlobalFunction s_suifu100taikikan_away("gor_00", asFUNCTION(suifu100taikikan_away), "void suifu100taikikan_away()");
