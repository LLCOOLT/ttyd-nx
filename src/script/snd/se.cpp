// The script namespace `snd::se`: sound effects, each played voice named by a VoiceHandle.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "math/vector.h"
#include "snd/fade.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "snd/snd.h"

/** Loads the sound `flag_name` under the name `name`, which Start then starts. The fade is a time. */
static snd::VoiceHandle Prepare(const as::string& name, const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::Prepare(name.c_str(), flag_name.c_str(), snd::Fade(fade), dly, vol);
}

/** Loads the sound `flag_name` under the name `name`, which Start then starts. `fade` names a fade setting. */
static snd::VoiceHandle Prepare(const as::string& name, const as::string& flag_name, const as::string& fade, f32 dly,
                               f32 vol) {
    as::Context::current()->done();
    return snd::se::Prepare(name.c_str(), flag_name.c_str(), snd::Fade(fade.c_str()), dly, vol);
}

/** Prepare for a sound that is heard from a point. */
static snd::VoiceHandle PreparePos(const as::string& name, const as::string& flag_name, f32 x, f32 y, f32 z, f32 fade,
                                  f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::PreparePos(name.c_str(), flag_name.c_str(), x, y, z, snd::Fade(fade), dly, vol);
}

/** Loads a sound that is heard from a point, which Start then starts. `fade` names a fade setting. */
static snd::VoiceHandle PreparePos(const as::string& name, const as::string& flag_name, f32 x, f32 y, f32 z,
                                  const as::string& fade, f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::PreparePos(name.c_str(), flag_name.c_str(), x, y, z, snd::Fade(fade.c_str()), dly, vol);
}

/** Loads a sound that is heard from a point, given as a vector, which Start then starts. The fade is a time. */
static snd::VoiceHandle PreparePos(const as::string& name, const as::string& flag_name, const math::Vec3& pos, f32 fade,
                                  f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::PreparePos(name.c_str(), flag_name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(fade),
                              dly, vol);
}

/**
 * Loads a sound that is heard from a point, given as a vector, which Start then starts. `fade` names a fade
 * setting.
 */
static snd::VoiceHandle PreparePos(const as::string& name, const as::string& flag_name, const math::Vec3& pos,
                                  const as::string& fade, f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::PreparePos(name.c_str(), flag_name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                              snd::Fade(fade.c_str()), dly, vol);
}

/** Plays the sound `flag_name` under the name `name`. The fade is a time. */
static snd::VoiceHandle Play(const as::string& name, const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::Play(name.c_str(), flag_name.c_str(), snd::Fade(fade), dly, vol);
}

/** Plays the sound `flag_name` under the name `name`. `fade` names a fade setting. */
static snd::VoiceHandle Play(const as::string& name, const as::string& flag_name, const as::string& fade, f32 dly,
                               f32 vol) {
    as::Context::current()->done();
    return snd::se::Play(name.c_str(), flag_name.c_str(), snd::Fade(fade.c_str()), dly, vol);
}

/** Plays a sound that is heard from a point. */
static snd::VoiceHandle PlayPos(const as::string& name, const as::string& flag_name, f32 x, f32 y, f32 z, f32 fade,
                                  f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::PlayPos(name.c_str(), flag_name.c_str(), x, y, z, snd::Fade(fade), dly, vol);
}

/** Plays a sound that is heard from a point. `fade` names a fade setting. */
static snd::VoiceHandle PlayPos(const as::string& name, const as::string& flag_name, f32 x, f32 y, f32 z,
                                  const as::string& fade, f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::PlayPos(name.c_str(), flag_name.c_str(), x, y, z, snd::Fade(fade.c_str()), dly, vol);
}

/** Plays a sound that is heard from a point, given as a vector. The fade is a time. */
static snd::VoiceHandle PlayPos(const as::string& name, const as::string& flag_name, const math::Vec3& pos, f32 fade,
                                  f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::PlayPos(name.c_str(), flag_name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(), snd::Fade(fade),
                              dly, vol);
}

/** Plays a sound that is heard from a point, given as a vector. `fade` names a fade setting. */
static snd::VoiceHandle PlayPos(const as::string& name, const as::string& flag_name, const math::Vec3& pos,
                                  const as::string& fade, f32 dly, f32 vol) {
    as::Context::current()->done();
    return snd::se::PlayPos(name.c_str(), flag_name.c_str(), pos.get_x(), pos.get_y(), pos.get_z(),
                              snd::Fade(fade.c_str()), dly, vol);
}

/** Starts a prepared sound. */
static void Start(snd::VoiceHandle& handle) {
    snd::se::Start(handle);
    as::Context::current()->done();
}

/** Whether a prepared sound can start. */
static bool IsPrepared(snd::VoiceHandle& handle) {
    as::Context::current()->done();
    return snd::se::IsPrepared(handle);
}

/** Waits until a prepared sound can start. */
static void WaitPrepared(snd::VoiceHandle& handle) {
    bool finished = snd::se::IsPrepared(handle);
    as::Context* context = as::Context::current();
    if (finished) {
        context->done();
    } else {
        context->wait();
    }
}

/** Stops a sound; the fade is a time. */
static void Stop(snd::VoiceHandle& handle, f32 fade) {
    snd::se::Stop(handle, snd::Fade(fade));
    as::Context::current()->done();
}

/** Stops a sound; `fade` names a fade setting. */
static void Stop(snd::VoiceHandle& handle, const as::string& fade) {
    snd::se::Stop(handle, snd::Fade(fade.c_str()));
    as::Context::current()->done();
}

/** Stops a sound without the release that belongs to it. */
static void StopNoRelease(snd::VoiceHandle& handle, f32 fade) {
    snd::se::StopNoRelease(handle, snd::Fade(fade));
    as::Context::current()->done();
}

/** Stops a sound without the release that belongs to it; `fade` names a fade setting. */
static void StopNoRelease(snd::VoiceHandle& handle, const as::string& fade) {
    snd::se::StopNoRelease(handle, snd::Fade(fade.c_str()));
    as::Context::current()->done();
}

/** Ends a sound at once. */
static void Kill(snd::VoiceHandle& handle) {
    snd::se::Kill(handle);
    as::Context::current()->done();
}

/** Stops every sound; the fade is a time. */
static void StopAll(f32 fade) {
    snd::se::StopAll(snd::Fade(fade));
    as::Context::current()->done();
}

/** Stops every sound; `fade` names a fade setting. */
static void StopAll(const as::string& fade) {
    snd::se::StopAll(snd::Fade(fade.c_str()));
    as::Context::current()->done();
}

/** Ends every sound at once. */
static void Kill() {
    snd::se::KillAll();
    as::Context::current()->done();
}

/** Turns a sound down to `rate` of its volume. */
static void Silent(snd::VoiceHandle& handle, f32 rate, f32 fade) {
    snd::se::Silent(handle, rate, snd::Fade(fade));
    as::Context::current()->done();
}

/** Turns a sound down to `rate` of its volume; `fade` names a fade setting. */
static void Silent(snd::VoiceHandle& handle, f32 rate, const as::string& fade) {
    snd::se::Silent(handle, rate, snd::Fade(fade.c_str()));
    as::Context::current()->done();
}

/** Sets the volume of a sound. */
static void SetVolume(snd::VoiceHandle& handle, f32 vol, f32 fade) {
    snd::se::SetVolume(handle, vol, snd::Fade(fade));
    as::Context::current()->done();
}

/** Sets the volume of a sound; `fade` names a fade setting. */
static void SetVolume(snd::VoiceHandle& handle, f32 vol, const as::string& fade) {
    snd::se::SetVolume(handle, vol, snd::Fade(fade.c_str()));
    as::Context::current()->done();
}

/** The volume of a sound. */
static f32 GetVolume(snd::VoiceHandle& handle) {
    as::Context::current()->done();
    return snd::se::GetVolume(handle);
}

/** Sets the pitch of a sound. */
static void SetPitch(snd::VoiceHandle& handle, f32 pitch, f32 fade) {
    snd::se::SetPitch(handle, pitch, snd::Fade(fade));
    as::Context::current()->done();
}

/** Sets how far left or right a sound is heard. */
static void SetPan(snd::VoiceHandle& handle, f32 pan, f32 fade) {
    snd::se::SetPan(handle, pan, fade);
    as::Context::current()->done();
}

/** Sets how far to the front or back a sound is heard. */
static void SetSpan(snd::VoiceHandle& handle, f32 pan, f32 fade) {
    snd::se::SetSpan(handle, pan, fade);
    as::Context::current()->done();
}

/** Whether a sound is playing. */
static bool IsActive(snd::VoiceHandle& handle) {
    as::Context::current()->done();
    return snd::se::IsActive(handle);
}

/** Mutes a sound. */
static void Mute(snd::VoiceHandle& handle, f32 fade) {
    snd::se::Mute(handle, fade);
    as::Context::current()->done();
}

/** Ends the muting of a sound. */
static void ResumeMute(snd::VoiceHandle& handle, f32 fade) {
    snd::se::ResumeMute(handle, fade);
    as::Context::current()->done();
}

/** Pauses a sound. */
static void Pause(snd::VoiceHandle& handle, f32 fade) {
    snd::se::Pause(handle, fade);
    as::Context::current()->done();
}

/** Goes on with a paused sound. */
static void ResumePause(snd::VoiceHandle& handle, f32 fade) {
    snd::se::ResumePause(handle, fade);
    as::Context::current()->done();
}

/** Sets how strong the filter of a sound is. */
static void SetBiquad(snd::VoiceHandle& handle, f32 pow, f32 fade) {
    snd::se::SetBiquad(handle, pow, fade);
    as::Context::current()->done();
}

/** Sets the low-pass filter of a sound. */
static void SetLpf(snd::VoiceHandle& handle, f32 pow, f32 fade) {
    snd::se::SetLpf(handle, pow, fade);
    as::Context::current()->done();
}

/** Moves the point a sound is heard from. */
static void SetPos(snd::VoiceHandle& handle, const math::Vec3& pos) {
    snd::se::SetPos(handle, snd::fnd::Vec3(pos.get_x(), pos.get_y(), pos.get_z()));
    as::Context::current()->done();
}

/** The point a sound is heard from. */
static void GetPos(snd::VoiceHandle& handle, math::Vec3& pos) {
    snd::fnd::Vec3 v;
    snd::se::GetPos(handle, v);
    pos = math::Vec3(v.x, v.y, v.z);
    as::Context::current()->done();
}

/** How long a sound has played. */
static f32 GetPlayTime(snd::VoiceHandle& handle) {
    as::Context::current()->done();
    return snd::se::GetPlayTime(handle);
}

static as::RegisterNamespace s_Namespace("snd::se");
static as::RegisterGlobalFunction s_Prepare("snd::se", asFUNCTIONPR(Prepare, (const as::string&, const as::string&, f32, f32, f32), snd::VoiceHandle), "VoiceHandle Prepare(const string& name, const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_Prepare2("snd::se", asFUNCTIONPR(Prepare, (const as::string&, const as::string&, const as::string&, f32, f32), snd::VoiceHandle), "VoiceHandle Prepare(const string& name, const string& flag_name, const string& fade, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PreparePos("snd::se", asFUNCTIONPR(PreparePos, (const as::string&, const as::string&, f32, f32, f32, f32, f32, f32), snd::VoiceHandle), "VoiceHandle PreparePos(const string& name, const string& flag_name, float x, float y, float z, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PreparePos2("snd::se", asFUNCTIONPR(PreparePos, (const as::string&, const as::string&, f32, f32, f32, const as::string&, f32, f32), snd::VoiceHandle), "VoiceHandle PreparePos(const string& name, const string& flag_name, float x, float y, float z, const string& fade, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PreparePos3("snd::se", asFUNCTIONPR(PreparePos, (const as::string&, const as::string&, const math::Vec3&, f32, f32, f32), snd::VoiceHandle), "VoiceHandle PreparePos(const string& name, const string& flag_name, const math::Vec3& pos, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PreparePos4("snd::se", asFUNCTIONPR(PreparePos, (const as::string&, const as::string&, const math::Vec3&, const as::string&, f32, f32), snd::VoiceHandle), "VoiceHandle PreparePos(const string& name, const string& flag_name, const math::Vec3& pos, const string& fade, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_Play("snd::se", asFUNCTIONPR(Play, (const as::string&, const as::string&, f32, f32, f32), snd::VoiceHandle), "VoiceHandle Play(const string& name, const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_Play2("snd::se", asFUNCTIONPR(Play, (const as::string&, const as::string&, const as::string&, f32, f32), snd::VoiceHandle), "VoiceHandle Play(const string& name, const string& flag_name, const string& fade, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlayPos("snd::se", asFUNCTIONPR(PlayPos, (const as::string&, const as::string&, f32, f32, f32, f32, f32, f32), snd::VoiceHandle), "VoiceHandle PlayPos(const string& name, const string& flag_name, float x, float y, float z, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlayPos2("snd::se", asFUNCTIONPR(PlayPos, (const as::string&, const as::string&, f32, f32, f32, const as::string&, f32, f32), snd::VoiceHandle), "VoiceHandle PlayPos(const string& name, const string& flag_name, float x, float y, float z, const string& fade, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlayPos3("snd::se", asFUNCTIONPR(PlayPos, (const as::string&, const as::string&, const math::Vec3&, f32, f32, f32), snd::VoiceHandle), "VoiceHandle PlayPos(const string& name, const string& flag_name, const math::Vec3& pos, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlayPos4("snd::se", asFUNCTIONPR(PlayPos, (const as::string&, const as::string&, const math::Vec3&, const as::string&, f32, f32), snd::VoiceHandle), "VoiceHandle PlayPos(const string& name, const string& flag_name, const math::Vec3& pos, const string& fade, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_Start("snd::se", asFUNCTION(Start), "void Start(VoiceHandle& handle)");
static as::RegisterGlobalFunction s_IsPrepared("snd::se", asFUNCTION(IsPrepared), "bool IsPrepared(VoiceHandle& handle)");
static as::RegisterGlobalFunction s_WaitPrepared("snd::se", asFUNCTION(WaitPrepared), "void WaitPrepared(VoiceHandle& handle)");
static as::RegisterGlobalFunction s_Stop("snd::se", asFUNCTIONPR(Stop, (snd::VoiceHandle&, f32), void), "void Stop(VoiceHandle& handle, float fade=0.0f)");
static as::RegisterGlobalFunction s_Stop2("snd::se", asFUNCTIONPR(Stop, (snd::VoiceHandle&, const as::string&), void), "void Stop(VoiceHandle& handle, const string& fade)");
static as::RegisterGlobalFunction s_StopNoRelease("snd::se", asFUNCTIONPR(StopNoRelease, (snd::VoiceHandle&, f32), void), "void StopNoRelease(VoiceHandle& handle, float fade=0.0f)");
static as::RegisterGlobalFunction s_StopNoRelease2("snd::se", asFUNCTIONPR(StopNoRelease, (snd::VoiceHandle&, const as::string&), void), "void StopNoRelease(VoiceHandle& handle, const string& fade)");
static as::RegisterGlobalFunction s_Kill("snd::se", asFUNCTIONPR(Kill, (snd::VoiceHandle&), void), "void Kill(VoiceHandle& handle)");
static as::RegisterGlobalFunction s_StopAll("snd::se", asFUNCTIONPR(StopAll, (f32), void), "void StopAll(as_f32 fade=0.0f)");
static as::RegisterGlobalFunction s_StopAll2("snd::se", asFUNCTIONPR(StopAll, (const as::string&), void), "void StopAll(const string& fade)");
static as::RegisterGlobalFunction s_Kill2("snd::se", asFUNCTIONPR(Kill, (), void), "void Kill()");
static as::RegisterGlobalFunction s_Silent("snd::se", asFUNCTIONPR(Silent, (snd::VoiceHandle&, f32, f32), void), "void Silent(VoiceHandle& handle, float rate, float fade=0.0f)");
static as::RegisterGlobalFunction s_Silent2("snd::se", asFUNCTIONPR(Silent, (snd::VoiceHandle&, f32, const as::string&), void), "void Silent(VoiceHandle& handle, float rate, const string& fade)");
static as::RegisterGlobalFunction s_SetVolume("snd::se", asFUNCTIONPR(SetVolume, (snd::VoiceHandle&, f32, f32), void), "void SetVolume(VoiceHandle& handle, float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetVolume2("snd::se", asFUNCTIONPR(SetVolume, (snd::VoiceHandle&, f32, const as::string&), void), "void SetVolume(VoiceHandle& handle, float vol, const string& fade)");
static as::RegisterGlobalFunction s_GetVolume("snd::se", asFUNCTION(GetVolume), "as_f32 GetVolume(VoiceHandle& handle)");
static as::RegisterGlobalFunction s_SetPitch("snd::se", asFUNCTION(SetPitch), "void SetPitch(VoiceHandle& handle, float pitch, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetPan("snd::se", asFUNCTION(SetPan), "void SetPan(VoiceHandle& handle, float pan, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetSpan("snd::se", asFUNCTION(SetSpan), "void SetSpan(VoiceHandle& handle, float pan, float fade=0.0f)");
static as::RegisterGlobalFunction s_IsActive("snd::se", asFUNCTION(IsActive), "bool IsActive(VoiceHandle& handle)");
static as::RegisterGlobalFunction s_Mute("snd::se", asFUNCTION(Mute), "void Mute(VoiceHandle& handle, float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumeMute("snd::se", asFUNCTION(ResumeMute), "void ResumeMute(VoiceHandle& handle, float fade=0.0f)");
static as::RegisterGlobalFunction s_Pause("snd::se", asFUNCTION(Pause), "void Pause(VoiceHandle& handle, float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumePause("snd::se", asFUNCTION(ResumePause), "void ResumePause(VoiceHandle& handle, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetBiquad("snd::se", asFUNCTION(SetBiquad), "void SetBiquad(VoiceHandle& handle, float pow, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetLpf("snd::se", asFUNCTION(SetLpf), "void SetLpf(VoiceHandle& handle, float pow, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetPos("snd::se", asFUNCTION(SetPos), "void SetPos(VoiceHandle& handle, const math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetPos("snd::se", asFUNCTION(GetPos), "void GetPos(VoiceHandle& handle, math::Vec3& pos)");
static as::RegisterGlobalFunction s_GetPlayTime("snd::se", asFUNCTION(GetPlayTime), "float GetPlayTime(VoiceHandle& handle)");
