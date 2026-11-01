// The script namespace `fs`: file preloading and the file cache.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "script/game.h"

#define HIDDEN __attribute__((visibility("hidden")))

HIDDEN void DisableCpuBoost();

HIDDEN void DisableAutoPreLoad();

HIDDEN void EnableAutoPreLoad();

HIDDEN void PreLoad(const as::string& mapId);

HIDDEN void PreLoadDetail(const as::string& mapId, bool cludeDispos, bool cludeScript, bool decomped);

HIDDEN void PreLoadFile(const as::string& path);

HIDDEN void PreLoadFileDecomped(const as::string& path);

HIDDEN void DisableCache();

HIDDEN void EnableCache();

// The script API.
static as::RegisterNamespace s_Namespace("fs");
static as::RegisterGlobalFunction s_DisableCpuBoost("fs", asFUNCTION(DisableCpuBoost), "void DisableCpuBoost()");
static as::RegisterGlobalFunction s_DisableAutoPreLoad("fs", asFUNCTION(DisableAutoPreLoad), "void DisableAutoPreLoad()");
static as::RegisterGlobalFunction s_EnableAutoPreLoad("fs", asFUNCTION(EnableAutoPreLoad), "void EnableAutoPreLoad()");
static as::RegisterGlobalFunction s_PreLoad("fs", asFUNCTION(PreLoad), "void PreLoad(const string& map_id)");
static as::RegisterGlobalFunction s_PreLoadDetail("fs", asFUNCTION(PreLoadDetail), "void PreLoadDetail(const string& map_id, bool include_dispos, bool include_script, bool decomped)");
static as::RegisterGlobalFunction s_PreLoadFile("fs", asFUNCTION(PreLoadFile), "void PreLoadFile(const string& path)");
static as::RegisterGlobalFunction s_PreLoadFileDecomped("fs", asFUNCTION(PreLoadFileDecomped), "void PreLoadFileDecomped(const string& path)");
static as::RegisterGlobalFunction s_DisableCache("fs", asFUNCTION(DisableCache), "void DisableCache()");
static as::RegisterGlobalFunction s_EnableCache("fs", asFUNCTION(EnableCache), "void EnableCache()");
