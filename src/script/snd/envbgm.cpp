// The script namespace `snd::envbgm`: environment music.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/snd.h"

/** Starts the environment music `flag_name`. */
static void Play(const as::string& flag_name) {
    snd::envbgm::Play(flag_name.c_str());
    as::Context::current()->done();
}

/** Changes the environment music to `flag_name`. */
static void Change(const as::string& flag_name) {
    snd::envbgm::Change(flag_name.c_str());
    as::Context::current()->done();
}

/** Stops the environment music over `fade`. */
static void Stop(f32 fade) {
    snd::envbgm::Stop(fade);
    as::Context::current()->done();
}

/** Goes on with the stopped environment music. */
static void Resume() {
    snd::envbgm::Resume();
    as::Context::current()->done();
}

/** Sets the volume of the environment music. */
static void SetVolume(f32 vol, f32 fade) {
    snd::envbgm::SetVolume(vol, fade);
    as::Context::current()->done();
}

/** Sets the volume of track `ch` of the environment music. */
static void SetVolume(s32 ch, f32 vol, f32 fade) {
    snd::envbgm::SetVolume(ch, vol, fade);
    as::Context::current()->done();
}

/** Turns the environment music down to `rate` of its volume. */
static void Silent(f32 rate, f32 fade) {
    snd::envbgm::Silent(rate, fade);
    as::Context::current()->done();
}

/** Pauses the environment music. */
static void Pause(f32 fade) {
    snd::envbgm::Pause(fade);
    as::Context::current()->done();
}

/** Goes on with the paused environment music. */
static void ResumePause(f32 fade) {
    snd::envbgm::ResumePause(fade);
    as::Context::current()->done();
}

/** Mutes the environment music. */
static void Mute(f32 fade) {
    snd::envbgm::Mute(fade);
    as::Context::current()->done();
}

/** Ends the muting of the environment music. */
static void ResumeMute(f32 fade) {
    snd::envbgm::ResumeMute(fade);
    as::Context::current()->done();
}

/** Stops one part of the environment music. */
static void StopElement(const as::string& name, f32 fade) {
    snd::envbgm::StopElement(name.c_str(), fade);
    as::Context::current()->done();
}

/** Starts one part of the environment music. */
static void PlayElement(const as::string& name, f32 fade) {
    snd::envbgm::PlayElement(name.c_str(), fade);
    as::Context::current()->done();
}

/** Sets the volume of one part of the environment music. */
static void SetVolumeElement(const as::string& name, f32 vol, f32 fade) {
    snd::envbgm::SetVolumeElement(name.c_str(), vol, fade);
    as::Context::current()->done();
}

/** Sets the low-pass filter of one part of the environment music. */
static void SetLPFElement(const as::string& name, f32 lpf, f32 fade) {
    snd::envbgm::SetLPFElement(name.c_str(), lpf, fade);
    as::Context::current()->done();
}

/** Resets the environment music over `fade`. */
static void ResetBGM(f32 fade) {
    snd::envbgm::ResetBGM(fade);
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd::envbgm");
static as::RegisterGlobalFunction s_Play("snd::envbgm", asFUNCTION(Play), "void Play(const string& flag_name)");
static as::RegisterGlobalFunction s_Change("snd::envbgm", asFUNCTION(Change), "void Change(const string& flag_name)");
static as::RegisterGlobalFunction s_Stop("snd::envbgm", asFUNCTION(Stop), "void Stop(float fade=0.0f)");
static as::RegisterGlobalFunction s_Resume("snd::envbgm", asFUNCTION(Resume), "void Resume()");
static as::RegisterGlobalFunction s_SetVolume("snd::envbgm", asFUNCTIONPR(SetVolume, (f32, f32), void), "void SetVolume(float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetVolume2("snd::envbgm", asFUNCTIONPR(SetVolume, (s32, f32, f32), void), "void SetVolume(int ch, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_Silent("snd::envbgm", asFUNCTION(Silent), "void Silent(float rate, float fade=0.0f)");
static as::RegisterGlobalFunction s_Pause("snd::envbgm", asFUNCTION(Pause), "void Pause(float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumePause("snd::envbgm", asFUNCTION(ResumePause), "void ResumePause(float fade=0.0f)");
static as::RegisterGlobalFunction s_Mute("snd::envbgm", asFUNCTION(Mute), "void Mute(float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumeMute("snd::envbgm", asFUNCTION(ResumeMute), "void ResumeMute(float fade=0.0f)");
static as::RegisterGlobalFunction s_StopElement("snd::envbgm", asFUNCTION(StopElement), "void StopElement(const string& name, float fade=0.0f)");
static as::RegisterGlobalFunction s_PlayElement("snd::envbgm", asFUNCTION(PlayElement), "void PlayElement(const string& name, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetVolumeElement("snd::envbgm", asFUNCTION(SetVolumeElement), "void SetVolumeElement(const string& name, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetLPFElement("snd::envbgm", asFUNCTION(SetLPFElement), "void SetLPFElement(const string& name, float lpf, float fade=0.0f)");
static as::RegisterGlobalFunction s_ResetBGM("snd::envbgm", asFUNCTION(ResetBGM), "void ResetBGM(float fade=0.0f)");
