// The script namespace `btl::util`: natives for battle helpers. None of them is decompiled yet; this
// file holds the namespace's registration records.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/util/constants.h"

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) bool CheckThroughPosition(s32, f32, f32, f32);
__attribute__((visibility("hidden"))) void MovePos(math::Vec3&, f32, f32);
__attribute__((visibility("hidden"))) as::string _steal_pri0();
__attribute__((visibility("hidden"))) as::string _steal_pri1();
__attribute__((visibility("hidden"))) as::string _steal_pri2();

static as::RegisterNamespace s_Namespace("btl::util");
static as::RegisterGlobalFunction s_CheckThroughPosition("btl::util", asFUNCTION(CheckThroughPosition), "bool CheckThroughPosition(as_s32 id, as_f32 check_x, as_f32 x1, as_f32 x2)");
static as::RegisterGlobalFunction s_MovePos("btl::util", asFUNCTION(MovePos), "void MovePos(math::Vec3& pos, as_f32 speed, as_f32 dir)");
static as::RegisterGlobalFunction s__steal_pri0("btl::util", asFUNCTION(_steal_pri0), "string _steal_pri0()");
static as::RegisterGlobalFunction s__steal_pri1("btl::util", asFUNCTION(_steal_pri1), "string _steal_pri1()");
static as::RegisterGlobalFunction s__steal_pri2("btl::util", asFUNCTION(_steal_pri2), "string _steal_pri2()");
