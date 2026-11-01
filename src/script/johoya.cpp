// The script namespace `johoya`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace johoya_native {
HIDDEN void DataAlloc();
HIDDEN void DataFree();
HIDDEN void GetKetiNewjohoCount();
HIDDEN void GetKetiOldspeakCount();
HIDDEN void MakeKetiNewjohoLabel();
HIDDEN void SetKetiNewjohoReadFlag();
HIDDEN void GetKetiOldjohoLabel();
HIDDEN void SetKetiOldjohoReadFlag();
HIDDEN void SetPerfectNewjohoReadFlag();
HIDDEN void SetLuigiNewjohoReadFlag();
}  // namespace johoya_native

using namespace johoya_native;


// The script API of namespace `johoya`.
static as::RegisterGlobalFunction s_DataAlloc("johoya", asFUNCTION(DataAlloc), "void DataAlloc(as::string& meshead)");
static as::RegisterGlobalFunction s_DataFree("johoya", asFUNCTION(DataFree), "void DataFree()");
static as::RegisterGlobalFunction s_GetKetiNewjohoCount("johoya", asFUNCTION(GetKetiNewjohoCount), "as_s32 GetKetiNewjohoCount()");
static as::RegisterGlobalFunction s_GetKetiOldspeakCount("johoya", asFUNCTION(GetKetiOldspeakCount), "as_s32 GetKetiOldspeakCount()");
static as::RegisterGlobalFunction s_MakeKetiNewjohoLabel("johoya", asFUNCTION(MakeKetiNewjohoLabel), "bool MakeKetiNewjohoLabel(int labelIndex, as::string& retLabel, as::string& retTitle, int& retCostCoin)");
static as::RegisterGlobalFunction s_SetKetiNewjohoReadFlag("johoya", asFUNCTION(SetKetiNewjohoReadFlag), "void SetKetiNewjohoReadFlag()");
static as::RegisterGlobalFunction s_GetKetiOldjohoLabel("johoya", asFUNCTION(GetKetiOldjohoLabel), "as::string GetKetiOldjohoLabel(int labelIndex)");
static as::RegisterGlobalFunction s_SetKetiOldjohoReadFlag("johoya", asFUNCTION(SetKetiOldjohoReadFlag), "void SetKetiOldjohoReadFlag()");
static as::RegisterGlobalFunction s_SetPerfectNewjohoReadFlag("johoya", asFUNCTION(SetPerfectNewjohoReadFlag), "void SetPerfectNewjohoReadFlag()");
static as::RegisterGlobalFunction s_SetLuigiNewjohoReadFlag("johoya", asFUNCTION(SetLuigiNewjohoReadFlag), "void SetLuigiNewjohoReadFlag()");
