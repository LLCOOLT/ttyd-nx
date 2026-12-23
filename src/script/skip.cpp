// The script namespace `skip`: whether the previous scene was skipped.

#include "as/context.h"
#include "as/register.h"
#include "wld/fld/manager.h"

/** Whether the scene before was skipped. */
static bool IsPrevSkip() {
    as::Context::current()->done();
    return wld::fld::g_Manager->m_PrevSkip;
}

/** Notes that a scene was skipped. */
static void SetPrevSkip() {
    wld::fld::g_Manager->m_PrevSkip = true;
    as::Context::current()->done();
}

/** Forgets that a scene was skipped. */
static void ClearPrevSkip() {
    wld::fld::g_Manager->m_PrevSkip = false;
    as::Context::current()->done();
}

/** The script API of namespace `skip`. */
static as::RegisterNamespace s_Namespace("skip");
static as::RegisterGlobalFunction s_IsPrevSkip("skip", asFUNCTION(IsPrevSkip), "bool IsPrevSkip()");
static as::RegisterGlobalFunction s_SetPrevSkip("skip", asFUNCTION(SetPrevSkip), "void SetPrevSkip()");
static as::RegisterGlobalFunction s_ClearPrevSkip("skip", asFUNCTION(ClearPrevSkip), "void ClearPrevSkip()");
