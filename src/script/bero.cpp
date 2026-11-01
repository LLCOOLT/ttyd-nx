// The script namespace `bero`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace bero_native {
HIDDEN void UpdateMapLink();
}  // namespace bero_native

using namespace bero_native;

const f32 BERO_SINGLE_DEGREE = 8e+01f;  // 0x7100d315c0
const f32 BERO_DOUBLE_DEGREE = 7e+01f;  // 0x7100d315c4
const f32 BERO_OUT_SPEED = 1.5e+02f;  // 0x7100d315c8
const f32 BERO_IN_SPEED = 1.5e+02f;  // 0x7100d315cc

// The script API of namespace `bero`.
static as::RegisterGlobalProperty s_BERO_SINGLE_DEGREE("bero", "const float BERO_SINGLE_DEGREE", &BERO_SINGLE_DEGREE);
static as::RegisterGlobalProperty s_BERO_DOUBLE_DEGREE("bero", "const float BERO_DOUBLE_DEGREE", &BERO_DOUBLE_DEGREE);
static as::RegisterGlobalProperty s_BERO_OUT_SPEED("bero", "const float BERO_OUT_SPEED", &BERO_OUT_SPEED);
static as::RegisterGlobalProperty s_BERO_IN_SPEED("bero", "const float BERO_IN_SPEED", &BERO_IN_SPEED);
static as::RegisterGlobalFunction s_UpdateMapLink("bero", asFUNCTION(UpdateMapLink), "void UpdateMapLink(const string& id, const string& enter_evt, const string& exit_evt)");
