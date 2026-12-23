// The script namespace `gogo2`: a native that holds the script while a flag is set.

#include "as/context.h"
#include "as/register.h"

/** Waits (the native is called again) while `flag` is non-zero. */
static void HALT(s32& flag) {
    s32 halt = flag;
    as::Context* context = as::Context::current();
    if (halt != 0) {
        context->wait();
    } else {
        context->done();
    }
}

/** The script API of namespace `gogo2`. */
static as::RegisterNamespace s_Namespace("gogo2");
static as::RegisterGlobalFunction s_HALT("gogo2", asFUNCTION(HALT), "void HALT(s32 &flag)");
