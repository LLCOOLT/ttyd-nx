// The script namespace `btl::acrobat`: natives for the audience acrobatics (stylish moves). None of them is decompiled yet; this
// file holds the namespace's registration records.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/acrobat/constants.h"

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void Start(s32, f32, f32, f32, f32);
__attribute__((visibility("hidden"))) s32 GetResult(s32&);
__attribute__((visibility("hidden"))) bool IsResultAcrobatSuccess();
__attribute__((visibility("hidden"))) s32 GetResultAcrobat();
__attribute__((visibility("hidden"))) void ResetResultAcrobat();

static as::RegisterNamespace s_Namespace("btl::acrobat");
static as::RegisterGlobalProperty s_ACROBAT_SUCCESS("btl::acrobat", "const as_s32 ACROBAT_SUCCESS", &wld::btl::acrobat::ACROBAT_SUCCESS);
static as::RegisterGlobalProperty s_ACROBAT_NOTRY("btl::acrobat", "const as_s32 ACROBAT_NOTRY", &wld::btl::acrobat::ACROBAT_NOTRY);
static as::RegisterGlobalProperty s_ACROBAT_PROGRESS("btl::acrobat", "const as_s32 ACROBAT_PROGRESS", &wld::btl::acrobat::ACROBAT_PROGRESS);
static as::RegisterGlobalProperty s_ACROBAT_FAILED("btl::acrobat", "const as_s32 ACROBAT_FAILED", &wld::btl::acrobat::ACROBAT_FAILED);
static as::RegisterGlobalProperty s_ACROBAT_FAILED_PREMATURE("btl::acrobat", "const as_s32 ACROBAT_FAILED_PREMATURE", &wld::btl::acrobat::ACROBAT_FAILED_PREMATURE);
static as::RegisterGlobalProperty s_ACROBAT_FAILED_LATER("btl::acrobat", "const as_s32 ACROBAT_FAILED_LATER", &wld::btl::acrobat::ACROBAT_FAILED_LATER);
static as::RegisterGlobalFunction s_Start("btl::acrobat", asFUNCTION(Start), "void Start(int id, float start, float end, float frame, float ngframe=0)");
static as::RegisterGlobalFunction s_GetResult("btl::acrobat", asFUNCTION(GetResult), "as_s32 GetResult(as_s32& progress)");
static as::RegisterGlobalFunction s_IsResultAcrobatSuccess("btl::acrobat", asFUNCTION(IsResultAcrobatSuccess), "bool IsResultAcrobatSuccess()");
static as::RegisterGlobalFunction s_GetResultAcrobat("btl::acrobat", asFUNCTION(GetResultAcrobat), "as_s32 GetResultAcrobat()");
static as::RegisterGlobalFunction s_ResetResultAcrobat("btl::acrobat", asFUNCTION(ResetResultAcrobat), "void ResetResultAcrobat()");
