// The script namespace `chr`: characters that follow another character or one of its locators.

#include "as/context.h"
#include "as/handle.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::Chr;
using wld::chr::ChrHandle;

#define HIDDEN __attribute__((visibility("hidden")))

// FAKE: natives not decompiled yet, declared for their registration records.
HIDDEN void SetFollow(ChrHandle, ChrHandle, const as::string&, bool, bool);
HIDDEN void SetFollow(ChrHandle, ChrHandle, bool);
HIDDEN void SetFollow(ChrHandle, const as::string&, ChrHandle, const as::string&, bool);
HIDDEN void SetFollow(ChrHandle, const as::string&, ChrHandle, bool);
HIDDEN void SetFollow(ChrHandle, const as::string&, const as::string&, bool, bool);
HIDDEN void SetIgnoreVisibleOfFollow(ChrHandle, bool);
HIDDEN void SetIgnoreHitOfFollow(ChrHandle, bool);
HIDDEN void ForceEnableFollowFade(ChrHandle);
HIDDEN void ClearRelativeFollowMtx(ChrHandle);
HIDDEN void ClearRelativeFollowTranslate(ChrHandle);
HIDDEN void ClearFollow(ChrHandle);

static as::RegisterGlobalFunction s_SetFollow("chr", asFUNCTIONPR(SetFollow, (ChrHandle, ChrHandle, const as::string&, bool, bool), void), "void SetFollow(Handle handle, Handle target, const ::string& lct_name, bool keep_relative=false, bool only_translate=false)");
static as::RegisterGlobalFunction s_SetFollow2("chr", asFUNCTIONPR(SetFollow, (ChrHandle, ChrHandle, bool), void), "void SetFollow(Handle handle, Handle target, bool keep_relative=false)");
static as::RegisterGlobalFunction s_SetFollow3("chr", asFUNCTIONPR(SetFollow, (ChrHandle, const as::string&, ChrHandle, const as::string&, bool), void), "void SetFollow(Handle handle, const ::string& my_lct, Handle target, const ::string& target_lct, bool only_translate=false)");
static as::RegisterGlobalFunction s_SetFollow4("chr", asFUNCTIONPR(SetFollow, (ChrHandle, const as::string&, ChrHandle, bool), void), "void SetFollow(Handle handle, const ::string& my_lct, Handle target, bool only_translate=false)");
static as::RegisterGlobalFunction s_SetFollow5("chr", asFUNCTIONPR(SetFollow, (ChrHandle, const as::string&, const as::string&, bool, bool), void), "void SetFollow(Handle handle, const ::string& my_lct, const ::string& target_lct, bool keep_relative=false, bool only_translate=false)");
static as::RegisterGlobalFunction s_SetIgnoreVisibleOfFollow("chr", asFUNCTION(SetIgnoreVisibleOfFollow), "void SetIgnoreVisibleOfFollow(Handle handle, bool ignore)");
static as::RegisterGlobalFunction s_SetIgnoreHitOfFollow("chr", asFUNCTION(SetIgnoreHitOfFollow), "void SetIgnoreHitOfFollow(Handle handle, bool ignore)");
static as::RegisterGlobalFunction s_ForceEnableFollowFade("chr", asFUNCTION(ForceEnableFollowFade), "void ForceEnableFollowFade(Handle handle)");
static as::RegisterGlobalFunction s_ClearRelativeFollowMtx("chr", asFUNCTION(ClearRelativeFollowMtx), "void ClearRelativeFollowMtx(Handle handle)");
static as::RegisterGlobalFunction s_ClearRelativeFollowTranslate("chr", asFUNCTION(ClearRelativeFollowTranslate), "void ClearRelativeFollowTranslate(Handle handle)");
static as::RegisterGlobalFunction s_ClearFollow("chr", asFUNCTION(ClearFollow), "void ClearFollow(Handle handle)");
