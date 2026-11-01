// The script namespace `snd::env`: environment sounds.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/snd.h"

static void Play(const as::string& flag_name) {
    snd::env::Play(flag_name.c_str(), 0.0f);
    as::Context::current()->done();
}

static void Play(const as::string& flag_name, f32 fade) {
    snd::env::Play(flag_name.c_str(), fade);
    as::Context::current()->done();
}

static void PlaySub(const as::string& flag_name) {
    snd::env::PlaySub(flag_name.c_str());
    as::Context::current()->done();
}

static void Stop(f32 fade) {
    snd::env::Stop(fade, false);
    as::Context::current()->done();
}

static void ForceStop(f32 fade) {
    snd::env::Stop(fade, true);
    as::Context::current()->done();
}

static void Resume() {
    snd::env::Resume();
    as::Context::current()->done();
}

static void Silent(f32 rate, f32 fade) {
    snd::env::Silent(rate, fade);
    as::Context::current()->done();
}

static void StopElement(const as::string& name, f32 fade) {
    snd::env::StopElement(name.c_str(), fade);
    as::Context::current()->done();
}

static void PlayElement(const as::string& name, f32 fade) {
    snd::env::PlayElement(name.c_str(), fade);
    as::Context::current()->done();
}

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
