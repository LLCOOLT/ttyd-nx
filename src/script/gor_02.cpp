// The script namespace `gor_02`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace gor_02_native {
HIDDEN void evt_StatusOpen();
HIDDEN void evt_StatusClose();
HIDDEN void lectureOn();
HIDDEN void lectureCheck();
HIDDEN void lectureSetKeyOffFlag();
HIDDEN void lectureWait();
HIDDEN void is_monosiri();
HIDDEN void set_monosiri();
HIDDEN void monosiri_on();
}  // namespace gor_02_native

using namespace gor_02_native;


// The script API of namespace `gor_02`.
static as::RegisterGlobalFunction s_evt_StatusOpen("gor_02", asFUNCTION(evt_StatusOpen), "void evt_StatusOpen()");
static as::RegisterGlobalFunction s_evt_StatusClose("gor_02", asFUNCTION(evt_StatusClose), "void evt_StatusClose()");
static as::RegisterGlobalFunction s_lectureOn("gor_02", asFUNCTION(lectureOn), "void lectureOn()");
static as::RegisterGlobalFunction s_lectureCheck("gor_02", asFUNCTION(lectureCheck), "bool lectureCheck()");
static as::RegisterGlobalFunction s_lectureSetKeyOffFlag("gor_02", asFUNCTION(lectureSetKeyOffFlag), "void lectureSetKeyOffFlag(bool isOn)");
static as::RegisterGlobalFunction s_lectureWait("gor_02", asFUNCTION(lectureWait), "void lectureWait(int seq)");
static as::RegisterGlobalFunction s_is_monosiri("gor_02", asFUNCTION(is_monosiri), "bool is_monosiri(string kind)");
static as::RegisterGlobalFunction s_set_monosiri("gor_02", asFUNCTION(set_monosiri), "void set_monosiri(string kind)");
static as::RegisterGlobalFunction s_monosiri_on("gor_02", asFUNCTION(monosiri_on), "string monosiri_on(string kind)");
