// The script namespace `dou_11`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace dou_11_native {
HIDDEN void TorinokoSuifu_nannpc_init();
HIDDEN void TorinokoSuifu_nannpc_entry();
HIDDEN void TorinokoSuifu_nannpc_set_func_null();
HIDDEN void TorinokoSuifu_nannpc_animtbl();
HIDDEN void TorinokoSuifu_nannpc_entry_flag_size();
HIDDEN void WatarikiriSuifu_nannpc_init();
HIDDEN void WatarikiriSuifu_nannpc_entry();
HIDDEN void WatarikiriSuifu_nannpc_flag_size();
HIDDEN void WatarikiriSuifu_nannpc_entry_flag_size();
HIDDEN void Ukishima_nannpc_subfunc_flag_size();
HIDDEN void Bombwall_after_nannpc_set_subfunc();
}  // namespace dou_11_native

using namespace dou_11_native;


// A position the natives place things from (the map's base point).
// FAKE: `used` keeps the store in the initialiser while the natives that read it are not written.
__attribute__((used)) static math::Vec3 s_BasePos(-40.0f, -1.5f, 0.0f);

// The script API of namespace `dou_11`.
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_init("dou_11", asFUNCTION(TorinokoSuifu_nannpc_init), "void TorinokoSuifu_nannpc_init()");
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_entry("dou_11", asFUNCTION(TorinokoSuifu_nannpc_entry), "void TorinokoSuifu_nannpc_entry(as_s32 index)");
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_set_func_null("dou_11", asFUNCTION(TorinokoSuifu_nannpc_set_func_null), "void TorinokoSuifu_nannpc_set_func_null(as_s32 index)");
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_animtbl("dou_11", asFUNCTION(TorinokoSuifu_nannpc_animtbl), "void TorinokoSuifu_nannpc_animtbl(as_s32 index, as_s32 number)");
static as::RegisterGlobalFunction s_TorinokoSuifu_nannpc_entry_flag_size("dou_11", asFUNCTION(TorinokoSuifu_nannpc_entry_flag_size), "void TorinokoSuifu_nannpc_entry_flag_size(as_s32 index)");
static as::RegisterGlobalFunction s_WatarikiriSuifu_nannpc_init("dou_11", asFUNCTION(WatarikiriSuifu_nannpc_init), "void WatarikiriSuifu_nannpc_init()");
static as::RegisterGlobalFunction s_WatarikiriSuifu_nannpc_entry("dou_11", asFUNCTION(WatarikiriSuifu_nannpc_entry), "void WatarikiriSuifu_nannpc_entry(as_s32 index)");
static as::RegisterGlobalFunction s_WatarikiriSuifu_nannpc_flag_size("dou_11", asFUNCTION(WatarikiriSuifu_nannpc_flag_size), "void WatarikiriSuifu_nannpc_flag_size(as_s32 index)");
static as::RegisterGlobalFunction s_WatarikiriSuifu_nannpc_entry_flag_size("dou_11", asFUNCTION(WatarikiriSuifu_nannpc_entry_flag_size), "void WatarikiriSuifu_nannpc_entry_flag_size(as_s32 index)");
static as::RegisterGlobalFunction s_Ukishima_nannpc_subfunc_flag_size("dou_11", asFUNCTION(Ukishima_nannpc_subfunc_flag_size), "void Ukishima_nannpc_subfunc_flag_size()");
static as::RegisterGlobalFunction s_Bombwall_after_nannpc_set_subfunc("dou_11", asFUNCTION(Bombwall_after_nannpc_set_subfunc), "void Bombwall_after_nannpc_set_subfunc()");
