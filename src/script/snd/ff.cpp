// The script namespace `snd::ff`: fanfares.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/snd.h"

/** Plays the fanfare `flag_name`. */
static void Play(const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    snd::ff::Play(flag_name.c_str(), fade, dly, vol);
    as::Context::current()->done();
}

/** Plays the fanfare `flag_name` with the music muted. */
static void PlayMuteBGM(const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    snd::ff::PlayMuteBGM(flag_name.c_str(), fade, dly, vol);
    as::Context::current()->done();
}

/** Plays the fanfare `flag_name` with the music turned down to `rate`. */
static void PlaySilentBGM(const as::string& flag_name, f32 rate, f32 fade, f32 dly, f32 vol) {
    snd::ff::PlaySilentBGM(flag_name.c_str(), rate, fade, dly, vol);
    as::Context::current()->done();
}

/** Plays the fanfare `flag_name` and leaves the music as it is. */
static void PlayNoCtrlBGM(const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    snd::ff::PlayNoCtrlBGM(flag_name.c_str(), fade, dly, vol);
    as::Context::current()->done();
}

/** Whether a fanfare is playing. */
static bool IsActive() {
    as::Context::current()->done();
    return snd::ff::IsActive();
}

/** Stops the fanfare over `fade`. */
static void Stop(f32 fade) {
    snd::ff::Stop(fade);
    as::Context::current()->done();
}

/** Sets the volume of the fanfare. */
static void SetVolume(f32 vol, f32 fade) {
    snd::ff::SetVolume(vol, fade);
    as::Context::current()->done();
}

/** Sets how far left or right the fanfare is heard. */
static void SetPan(f32 pan, f32 fade) {
    snd::ff::SetPan(pan, fade);
    as::Context::current()->done();
}

/** Sets how far to the front or back the fanfare is heard. */
static void SetSurroundPan(f32 pan, f32 fade) {
    snd::ff::SetSurroundPan(pan, fade);
    as::Context::current()->done();
}

/** Sets the low-pass filter of the fanfare. */
static void SetLPF(f32 lpf, f32 fade) {
    snd::ff::SetLPF(lpf, fade);
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd::ff");
static as::RegisterGlobalFunction s_Play("snd::ff", asFUNCTION(Play), "void Play(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlayMuteBGM("snd::ff", asFUNCTION(PlayMuteBGM), "void PlayMuteBGM(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlaySilentBGM("snd::ff", asFUNCTION(PlaySilentBGM), "void PlaySilentBGM(const string& flag_name, float rate, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlayNoCtrlBGM("snd::ff", asFUNCTION(PlayNoCtrlBGM), "void PlayNoCtrlBGM(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_IsActive("snd::ff", asFUNCTION(IsActive), "bool IsActive()");
static as::RegisterGlobalFunction s_Stop("snd::ff", asFUNCTION(Stop), "void Stop(float fade=0.0f)");
static as::RegisterGlobalFunction s_SetVolume("snd::ff", asFUNCTION(SetVolume), "void SetVolume(float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetPan("snd::ff", asFUNCTION(SetPan), "void SetPan(float pan, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetSurroundPan("snd::ff", asFUNCTION(SetSurroundPan), "void SetSurroundPan(float pan, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetLPF("snd::ff", asFUNCTION(SetLPF), "void SetLPF(float lpf, float fade=0.0f)");
