// The script namespace `chr`: ForceUpdateMatrix.

#include "as/context.h"
#include "as/register.h"
#include "wld/chr/chr.h"
#include "wld/chr/handle.h"

using wld::chr::ChrHandle;

static void ForceUpdateMatrix(ChrHandle handle) {
    handle->updateAttached();
    as::Context::current()->done();
}

static as::RegisterGlobalFunction s_ForceUpdateMatrix("chr", asFUNCTION(ForceUpdateMatrix), "void ForceUpdateMatrix(Handle handle)");
