// The script namespace `snd::wind`: wind sounds.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/snd.h"

/** Starts the wind sound `name`. */
static void Play(const as::string& name) {
    snd::wind::Play(name.c_str());
    as::Context::current()->done();
}

/** Stops the wind sound over `fade`. */
static void Stop(f32 fade) {
    snd::wind::Stop(fade);
    as::Context::current()->done();
}

/** Goes on with the stopped wind sound. */
static void Resume() {
    snd::wind::Resume();
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd::wind");
static as::RegisterGlobalFunction s_Play("snd::wind", asFUNCTION(Play), "void Play(const string& flag_name)");
static as::RegisterGlobalFunction s_Stop("snd::wind", asFUNCTION(Stop), "void Stop(float fade=0.0f)");
static as::RegisterGlobalFunction s_Resume("snd::wind", asFUNCTION(Resume), "void Resume()");
