// The script namespace `btl::unit::lecture`: natives for the lectures (tutorial battles) and the
// action-command master mode.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "wld/btl/battle.h"
#include "wld/btl/unit/lecture/constants.h"

using namespace wld::btl;

/** Sets which actions the player may choose while practising action commands. */
static void SetACMasterSelectAction(s32 mode) {
    g_BattleWork->m_ACMasterSelectAction = mode;
    as::Context::current()->done();
}


/** Which actions the player may choose while practising action commands. */
static s32 GetACMasterSelectAction() {
    as::Context::current()->done();
    return g_BattleWork->m_ACMasterSelectAction;
}


/** Sets the selected action, not the mode, in this version. */
static void SetACMasterMode(s32 mode) {
    g_BattleWork->m_ACMasterSelectAction = mode;
    as::Context::current()->done();
}


/** The mode of the practice of action commands (BTLLECTURE_AC_MASTER_MODE_*). */
static s32 GetACMasterMode() {
    as::Context::current()->done();
    return g_BattleWork->m_ACMasterMode;
}


/** Whether the player is practising action commands. */
static bool IsACMasterMode() {
    u32 flags = g_BattleWork->m_BattleFlags;
    as::Context::current()->done();
    return (flags & BATTLE_FLAG_AC_MASTER) != 0;
}


/** Whether the action command of the special move succeeded in Professor Frankly's lesson. */
static bool CheckSacFrankliACResult() {
    s32 result = g_BattleWork->m_SacFrankliACResult;
    as::Context::current()->done();
    return result != 0;
}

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
