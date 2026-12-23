// The script namespace `snd::slot`: the mixer slots.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/snd.h"

/** Sets the volume of the mixer slot `name`. */
static void SetVolume(const as::string& name, f32 vol, f32 fade) {
    snd::slot::SetVolume(name.c_str(), vol, fade);
    as::Context::current()->done();
}

/** The volume of the mixer slot `name`. */
static f32 GetVolume(const as::string& name) {
    as::Context::current()->done();
    return snd::slot::GetVolume(name.c_str());
}

/** Sets the second volume of the mixer slot `name`. */
static void SetVolumeEx(const as::string& name, f32 vol, f32 fade) {
    snd::slot::SetVolumeEx(name.c_str(), vol, fade);
    as::Context::current()->done();
}

/** The second volume of the mixer slot `name`. */
static f32 GetVolumeEx(const as::string& name) {
    as::Context::current()->done();
    return snd::slot::GetVolumeEx(name.c_str());
}

/** Sets the third volume of the mixer slot `name`. */
static void SetVolumeExEx(const as::string& name, f32 vol, f32 fade) {
    snd::slot::SetVolumeExEx(name.c_str(), vol, fade);
    as::Context::current()->done();
}

/** The third volume of the mixer slot `name`. */
static f32 GetVolumeExEx(const as::string& name) {
    as::Context::current()->done();
    return snd::slot::GetVolumeExEx(name.c_str());
}

/** Turns the mixer slot `name` down to `rate` of its volume. */
static void Silent(const as::string& name, f32 rate, f32 fade) {
    snd::slot::Silent(name.c_str(), rate, fade);
    as::Context::current()->done();
}

/** Mutes the mixer slot `name`. */
static void Mute(const as::string& name, f32 fade) {
    snd::slot::Mute(name.c_str(), fade);
    as::Context::current()->done();
}

/** Ends the muting of the mixer slot `name`. */
static void ResumeMute(const as::string& name, f32 fade) {
    snd::slot::ResumeMute(name.c_str(), fade);
    as::Context::current()->done();
}

/** Pauses the mixer slot `name`. */
static void Pause(const as::string& name, f32 fade) {
    snd::slot::Pause(name.c_str(), fade);
    as::Context::current()->done();
}

/** Goes on with the paused mixer slot `name`. */
static void ResumePause(const as::string& name, f32 fade) {
    snd::slot::ResumePause(name.c_str(), fade);
    as::Context::current()->done();
}

/** Sets the low-pass filter of the mixer slot `name`. */
static void SetLPF(const as::string& name, f32 lpf, f32 fade) {
    snd::slot::SetLPF(name.c_str(), lpf, fade);
    as::Context::current()->done();
}

/** Sets the high-pass filter of the mixer slot `name`. */
static void SetHPF(const as::string& name, f32 hpf, f32 fade) {
    snd::slot::SetHPF(name.c_str(), hpf, fade);
    as::Context::current()->done();
}

/** Sets how much of the mixer slot `name` goes to the first effect bus. */
static void SetSendAuxA(const as::string& name, f32 send, f32 fade) {
    snd::slot::SetSendAuxA(name.c_str(), send, fade);
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd::slot");
static as::RegisterGlobalFunction s_SetVolume("snd::slot", asFUNCTION(SetVolume), "void SetVolume(const string& name, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_GetVolume("snd::slot", asFUNCTION(GetVolume), "float GetVolume(const string& name)");
static as::RegisterGlobalFunction s_SetVolumeEx("snd::slot", asFUNCTION(SetVolumeEx), "void SetVolumeEx(const string& name, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_GetVolumeEx("snd::slot", asFUNCTION(GetVolumeEx), "float GetVolumeEx(const string& name)");
static as::RegisterGlobalFunction s_SetVolumeExEx("snd::slot", asFUNCTION(SetVolumeExEx), "void SetVolumeExEx(const string& name, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_GetVolumeExEx("snd::slot", asFUNCTION(GetVolumeExEx), "float GetVolumeExEx(const string& name)");
static as::RegisterGlobalFunction s_Silent("snd::slot", asFUNCTION(Silent), "void Silent(const string& name, float rate, float fade=0.0f)");
static as::RegisterGlobalFunction s_Mute("snd::slot", asFUNCTION(Mute), "void Mute(const string& name, float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumeMute("snd::slot", asFUNCTION(ResumeMute), "void ResumeMute(const string& name, float fade=0.0f)");
static as::RegisterGlobalFunction s_Pause("snd::slot", asFUNCTION(Pause), "void Pause(const string& name, float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumePause("snd::slot", asFUNCTION(ResumePause), "void ResumePause(const string& name, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetLPF("snd::slot", asFUNCTION(SetLPF), "void SetLPF(const string& name, float lpf, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetHPF("snd::slot", asFUNCTION(SetHPF), "void SetHPF(const string& name, float hpf, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetSendAuxA("snd::slot", asFUNCTION(SetSendAuxA), "void SetSendAuxA(const string& name, float send, float fade=0.0f)");
