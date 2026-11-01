// The script namespace `save`: saving the game.
//
// FAKE: natives not decompiled yet are only declared, with hidden visibility (HIDDEN), and
// data/lto_symbols.txt gives them stand-ins: the registration records take their addresses with
// adrp/add, as from this file.

#include "../add_on/scriptarray/scriptarray.h"
#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "script/game.h"

#define HIDDEN __attribute__((visibility("hidden")))

HIDDEN void Save();

HIDDEN void SaveByGameover(CScriptArray& gsFlags, CScriptArray& gfFlags, bool revert);

HIDDEN void Revert();

// The script API.
static as::RegisterNamespace s_Namespace("save");
static as::RegisterGlobalFunction s_Save("save", asFUNCTION(Save), "void Save()");
static as::RegisterGlobalFunction s_SaveByGameover("save", asFUNCTION(SaveByGameover), "void SaveByGameover(array<string>& gs_flags, array<string>& gf_flags, bool revert)");
static as::RegisterGlobalFunction s_Revert("save", asFUNCTION(Revert), "void Revert()");
