// The script namespace `btl::unit::lecture`: natives for the tutorial battle unit. None of them is decompiled yet; this
// file holds the namespace's registration records.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/lecture/constants.h"

// FAKE: natives not decompiled yet. They are declared with external linkage and hidden
// visibility, with stand-in definitions from data/lto_symbols.txt (`direct`), so that the
// records below take their addresses with adrp/add as in main.
__attribute__((visibility("hidden"))) void SetACMasterSelectAction(s32);
__attribute__((visibility("hidden"))) s32 GetACMasterSelectAction();
__attribute__((visibility("hidden"))) void SetACMasterMode(s32);
__attribute__((visibility("hidden"))) s32 GetACMasterMode();
__attribute__((visibility("hidden"))) bool IsACMasterMode();
__attribute__((visibility("hidden"))) bool CheckSacFrankliACResult();

static as::RegisterNamespace s_Namespace("btl::unit::lecture");
static as::RegisterGlobalProperty s_BTLLECTURE_AC_MASTER_MODE_NONE("btl::unit::lecture", "as_s32 BTLLECTURE_AC_MASTER_MODE_NONE", &wld::btl::unit::lecture::BTLLECTURE_AC_MASTER_MODE_NONE);
static as::RegisterGlobalProperty s_BTLLECTURE_AC_MASTER_MODE_MARIO_HAMMER("btl::unit::lecture", "as_s32 BTLLECTURE_AC_MASTER_MODE_MARIO_HAMMER", &wld::btl::unit::lecture::BTLLECTURE_AC_MASTER_MODE_MARIO_HAMMER);
static as::RegisterGlobalProperty s_BTLLECTURE_AC_MASTER_MODE_MARIO_JUMP("btl::unit::lecture", "as_s32 BTLLECTURE_AC_MASTER_MODE_MARIO_JUMP", &wld::btl::unit::lecture::BTLLECTURE_AC_MASTER_MODE_MARIO_JUMP);
static as::RegisterGlobalProperty s_BTLLECTURE_AC_MASTER_MODE_SPECIAL("btl::unit::lecture", "as_s32 BTLLECTURE_AC_MASTER_MODE_SPECIAL", &wld::btl::unit::lecture::BTLLECTURE_AC_MASTER_MODE_SPECIAL);
static as::RegisterGlobalProperty s_BTLLECTURE_AC_MASTER_MODE_PARTY_WAZA("btl::unit::lecture", "as_s32 BTLLECTURE_AC_MASTER_MODE_PARTY_WAZA", &wld::btl::unit::lecture::BTLLECTURE_AC_MASTER_MODE_PARTY_WAZA);
static as::RegisterGlobalProperty s_BTLLECTURE_AC_MASTER_MODE_GUARD("btl::unit::lecture", "as_s32 BTLLECTURE_AC_MASTER_MODE_GUARD", &wld::btl::unit::lecture::BTLLECTURE_AC_MASTER_MODE_GUARD);
static as::RegisterGlobalProperty s_BTLLECTURE_AC_MASTER_MODE_COUNTER("btl::unit::lecture", "as_s32 BTLLECTURE_AC_MASTER_MODE_COUNTER", &wld::btl::unit::lecture::BTLLECTURE_AC_MASTER_MODE_COUNTER);
static as::RegisterGlobalFunction s_SetACMasterSelectAction("btl::unit::lecture", asFUNCTION(SetACMasterSelectAction), "void SetACMasterSelectAction(as_s32 mode)");
static as::RegisterGlobalFunction s_GetACMasterSelectAction("btl::unit::lecture", asFUNCTION(GetACMasterSelectAction), "as_s32 GetACMasterSelectAction()");
static as::RegisterGlobalFunction s_SetACMasterMode("btl::unit::lecture", asFUNCTION(SetACMasterMode), "void SetACMasterMode(as_s32 mode)");
static as::RegisterGlobalFunction s_GetACMasterMode("btl::unit::lecture", asFUNCTION(GetACMasterMode), "as_s32 GetACMasterMode()");
static as::RegisterGlobalFunction s_IsACMasterMode("btl::unit::lecture", asFUNCTION(IsACMasterMode), "bool IsACMasterMode()");
static as::RegisterGlobalFunction s_CheckSacFrankliACResult("btl::unit::lecture", asFUNCTION(CheckSacFrankliACResult), "bool CheckSacFrankliACResult()");
