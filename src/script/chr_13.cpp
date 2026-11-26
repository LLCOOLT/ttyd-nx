// The script namespace `chr`: whether a character is on screen.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN bool IsInScreen(ChrHandle, f32, f32);

static bool IsInScreen(ChrHandle handle) {
    return IsInScreen(handle, 0.0f, 0.0f);
}

static as::RegisterGlobalFunction s_IsInScreen("chr", asFUNCTIONPR(IsInScreen, (ChrHandle, f32, f32), bool), "bool IsInScreen( Handle handle, float expand_w, float expand_h) ");
static as::RegisterGlobalFunction s_IsInScreen2("chr", asFUNCTIONPR(IsInScreen, (ChrHandle), bool), "bool IsInScreen( Handle handle) ");
