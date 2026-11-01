// The script namespace `field`.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "script/game.h"

// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// `direct` lines in data/lto_symbols.txt give them stand-ins, so the registration records take
// their addresses with adrp/add as from the file that defines them.
#define HIDDEN __attribute__((visibility("hidden")))

namespace field_native {
HIDDEN void GetFloatParameter();
HIDDEN void GetStringParameter();
HIDDEN void CacheLoad();
HIDDEN void CacheUnload();
HIDDEN void IsBusySystemEvent();
}  // namespace field_native

using namespace field_native;


// The script API of namespace `field`.
static as::RegisterGlobalFunction s_GetFloatParameter("field", asFUNCTION(GetFloatParameter), "f32 GetFloatParameter(const string& id, int offset = 0)");
static as::RegisterGlobalFunction s_GetStringParameter("field", asFUNCTION(GetStringParameter), "string GetStringParameter(const string& id, int offset = 0)");
static as::RegisterGlobalFunction s_CacheLoad("field", asFUNCTION(CacheLoad), "void CacheLoad(const string& map_id)");
static as::RegisterGlobalFunction s_CacheUnload("field", asFUNCTION(CacheUnload), "void CacheUnload()");
static as::RegisterGlobalFunction s_IsBusySystemEvent("field", asFUNCTION(IsBusySystemEvent), "bool IsBusySystemEvent()");
