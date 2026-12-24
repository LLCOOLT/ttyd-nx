// The script namespace `snd::env`: environment sounds.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/snd.h"

/** Starts the environment sound `flag_name`. */
static void Play(const as::string& flag_name) {
    snd::env::Play(flag_name.c_str(), 0.0f);
    as::Context::current()->done();
}

/** Starts the environment sound `flag_name`, faded in over `fade`. */
static void Play(const as::string& flag_name, f32 fade) {
    snd::env::Play(flag_name.c_str(), fade);
    as::Context::current()->done();
}

/** Starts `flag_name` as a second environment sound beside the first. */
static void PlaySub(const as::string& flag_name) {
    snd::env::PlaySub(flag_name.c_str());
    as::Context::current()->done();
}

/** Stops the environment sound over `fade`. */
static void Stop(f32 fade) {
    snd::env::Stop(fade, false);
    as::Context::current()->done();
}

/** Stops the environment sound over `fade`, without its release. */
static void ForceStop(f32 fade) {
    snd::env::Stop(fade, true);
    as::Context::current()->done();
}

/** Goes on with the stopped environment sound. */
static void Resume() {
    snd::env::Resume();
    as::Context::current()->done();
}

/** Turns the environment sound down to `rate` of its volume. */
static void Silent(f32 rate, f32 fade) {
    snd::env::Silent(rate, fade);
    as::Context::current()->done();
}

/** Stops one part of the environment sound. */
static void StopElement(const as::string& name, f32 fade) {
    snd::env::StopElement(name.c_str(), fade);
    as::Context::current()->done();
}

/** Starts one part of the environment sound. */
static void PlayElement(const as::string& name, f32 fade) {
    snd::env::PlayElement(name.c_str(), fade);
    as::Context::current()->done();
}

/** Asks for the environment sound to be stopped by force. */
static void ForceStopRequest() {
    snd::env::ForceStopRequest();
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd::env");
static as::RegisterGlobalFunction s_Play("snd::env", asFUNCTIONPR(Play, (const as::string&), void), "void Play(const string& flag_name)");
static as::RegisterGlobalFunction s_Play2("snd::env", asFUNCTIONPR(Play, (const as::string&, f32), void), "void Play(const string& flag_name, as_f32 fade)");
static as::RegisterGlobalFunction s_PlaySub("snd::env", asFUNCTION(PlaySub), "void PlaySub(const string& flag_name)");
static as::RegisterGlobalFunction s_Stop("snd::env", asFUNCTION(Stop), "void Stop(float fade=0.0f)");
static as::RegisterGlobalFunction s_ForceStop("snd::env", asFUNCTION(ForceStop), "void ForceStop(float fade=0.0f)");
static as::RegisterGlobalFunction s_Resume("snd::env", asFUNCTION(Resume), "void Resume()");
static as::RegisterGlobalFunction s_Silent("snd::env", asFUNCTION(Silent), "void Silent(float rate, float fade=0.0f)");
static as::RegisterGlobalFunction s_StopElement("snd::env", asFUNCTION(StopElement), "void StopElement(const string& name, float fade=0.0f)");
static as::RegisterGlobalFunction s_PlayElement("snd::env", asFUNCTION(PlayElement), "void PlayElement(const string& name, float fade=0.0f)");
static as::RegisterGlobalFunction s_ForceStopRequest("snd::env", asFUNCTION(ForceStopRequest), "void ForceStopRequest()");
