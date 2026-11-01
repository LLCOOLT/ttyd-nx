// The script namespace `jin_07`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace jin_07_native {
HIDDEN void ExtEntry();
HIDDEN void OkureMoveInit();
HIDDEN void OkureMove();
}  // namespace jin_07_native

using namespace jin_07_native;

namespace jin_07 {

// The state of the event. Hidden: the event, not decompiled yet, is in this file in main.
extern __attribute__((visibility("hidden"))) s32 g_OutBoxNum;   // 0x7102610378
extern __attribute__((visibility("hidden"))) s32 g_EndProcNum;  // 0x710261037c

}  // namespace jin_07

static s32 GetEndProcNum() {
    as::Context::current()->done();
    return jin_07::g_EndProcNum;
}

static s32 GetOutBoxNum() {
    as::Context::current()->done();
    return jin_07::g_OutBoxNum;
}

const s32 NUM_TERESA = 200;  // 0x7100d5058c

// The script API of namespace `jin_07`.
static as::RegisterGlobalProperty s_NUM_TERESA("jin_07", "as_s32 NUM_TERESA", &NUM_TERESA);
static as::RegisterGlobalFunction s_ExtEntry("jin_07", asFUNCTION(ExtEntry), "void ExtEntry(void)");
static as::RegisterGlobalFunction s_GetEndProcNum("jin_07", asFUNCTION(GetEndProcNum), "int GetEndProcNum(void)");
static as::RegisterGlobalFunction s_GetOutBoxNum("jin_07", asFUNCTION(GetOutBoxNum), "int GetOutBoxNum(void)");
static as::RegisterGlobalFunction s_OkureMoveInit("jin_07", asFUNCTION(OkureMoveInit), "void OkureMoveInit(const math::Vec3& start, const math::Vec3& goal)");
static as::RegisterGlobalFunction s_OkureMove("jin_07", asFUNCTION(OkureMove), "void OkureMove(float step)");
