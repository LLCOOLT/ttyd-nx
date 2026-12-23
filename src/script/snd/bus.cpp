// The script namespace `snd::bus`: the bus set-up.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/snd.h"

/** Changes to the sound settings `id`. */
static void Change(const as::string& id) {
    snd::bus::Change(id.c_str(), 1);
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd::bus");
static as::RegisterGlobalFunction s_Change("snd::bus", asFUNCTION(Change), "void Change(const string& id)");
