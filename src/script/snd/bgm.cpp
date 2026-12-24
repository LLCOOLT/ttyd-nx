// The script namespace `snd::bgm`: background music.

#include "as/context.h"
#include "as/register.h"
#include "as/string.h"
#include "snd/battle.h"
#include "snd/custom_bgm.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/voice.h"
#include "../add_on/scriptarray/scriptarray.h"

/** Takes the pieces that no longer play off the music stack. */
static void CleanStack() {
    snd::bgm::CleanStack();
    as::Context::current()->done();
}

/** Plays part `no` of the music `bgm_id`, which is made of parts, from `skip_time` on. */
static void PlayOrderCtrlBGM(const as::string& bgm_id, s32 no, s32 skip_time) {
    snd::bgm::PlayOrderCtrlBGM(bgm_id.c_str(), no, skip_time);
    as::Context::current()->done();
}

/** Plays the music `bgm_id`, which is made of parts, in step with the music before it. */
static void PlaySyncCtrlBGM(const as::string& bgm_id, s32 skip_time) {
    snd::bgm::PlaySyncCtrlBGM(bgm_id.c_str(), skip_time);
    as::Context::current()->done();
}

/** Goes to part `no` of the music; `noBridge` leaves out the bridge between the parts. */
static void ChangeCtrlBGM(s32 no, bool noBridge) {
    snd::bgm::ChangeCtrlBGM(no, noBridge);
    as::Context::current()->done();
}

/** Waits until the music has reached the part ChangeCtrlBGM asked for. */
static void WaitDoneChangeCtrlBGM() {
    bool finished = snd::bgm::IsDoneChangeCtrlBGM();
    as::Context* context = as::Context::current();
    if (finished) {
        context->done();
    } else {
        context->wait();
    }
}

/** Loads the music `flag_name`, which Start then starts. */
static void Prepare(const as::string& flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    snd::bgm::Prepare(flag_name.c_str(), fade, dly, vol, skip_time);
    as::Context::current()->done();
}

/** Adds the names of a script array of strings. */
static void AddNames(snd::bgm::NameList& names, CScriptArray& list) {
    for (u32 i = 0; i < list.GetSize(); i++) {
        names.Add(static_cast<as::string*>(list.At(i))->c_str());
    }
}

/** Loads several tracks that play together, which Start then starts. */
static void Prepare(CScriptArray& list, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    snd::bgm::NameList names;
    AddNames(names, list);
    snd::bgm::Prepare(names, fade, dly, vol, skip_time);
    as::Context::current()->done();
}

/** Whether the prepared music can start. */
static bool IsPrepared() {
    as::Context::current()->done();
    return snd::bgm::IsPrepared();
}

/** Waits until the prepared music can start. */
static void WaitPrepared() {
    bool finished = snd::bgm::IsPrepared();
    as::Context* context = as::Context::current();
    if (finished) {
        context->done();
    } else {
        context->wait();
    }
}

/** Starts the prepared music. */
static void Start() {
    snd::bgm::Start();
    as::Context::current()->done();
}

/** Plays the music `flag_name`. */
static void Play(const as::string& flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    snd::bgm::Play(flag_name.c_str(), fade, dly, vol, skip_time);
    as::Context::current()->done();
}

/** Plays the music `flag_name`, or goes on with it when it is still on the stack. */
static void PlayOrResume(const as::string& flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    snd::bgm::PlayOrResume(flag_name.c_str(), fade, dly, vol, skip_time);
    as::Context::current()->done();
}

/** Plays several tracks together. */
static void Play(CScriptArray& list, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    snd::bgm::NameList names;
    AddNames(names, list);
    snd::bgm::Play(names, fade, dly, vol, skip_time);
    as::Context::current()->done();
}

/** Adds `flag_name` to the music as track `ch`. */
static void PlayAdd(s32 ch, const as::string& flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    snd::bgm::PlayAdd(ch, flag_name.c_str(), fade, dly, vol, skip_time);
    as::Context::current()->done();
}

/** Plays `flag_name` in step with the music before it. */
static void PlaySync(const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    snd::bgm::PlaySync(flag_name.c_str(), fade, dly, vol);
    as::Context::current()->done();
}

/** Adds `flag_name` as track `ch`, in step with the tracks that play. */
static void PlayAddSync(s32 ch, const as::string& flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    snd::bgm::PlayAddSync(ch, flag_name.c_str(), fade, dly, vol, skip_time);
    as::Context::current()->done();
}

/** Stops the music over `fade`. */
static void Stop(f32 fade) {
    snd::bgm::Stop(fade);
    as::Context::current()->done();
}

/** Stops track `ch` of the music. */
static void Stop(s32 ch, f32 fade) {
    snd::bgm::Stop(ch, fade);
    as::Context::current()->done();
}

/** Pauses the music. */
static void Pause(f32 fade) {
    snd::bgm::Pause(fade);
    as::Context::current()->done();
}

/** Pauses track `ch` of the music. */
static void Pause(s32 ch, f32 fade) {
    snd::bgm::Pause(ch, fade);
    as::Context::current()->done();
}

/** Goes on with the paused music. */
static void ResumePause(f32 fade) {
    snd::bgm::ResumePause(fade);
    as::Context::current()->done();
}

/** Goes on with the paused track `ch`. */
static void ResumePause(s32 ch, f32 fade) {
    snd::bgm::ResumePause(ch, fade);
    as::Context::current()->done();
}

/** Pauses the music in a second way, which ResumePause does not end. */
static void Pause2(f32 fade) {
    snd::bgm::Pause2(fade);
    as::Context::current()->done();
}

/** Ends the pause of Pause2. */
static void ResumePause2(f32 fade) {
    snd::bgm::ResumePause2(fade);
    as::Context::current()->done();
}

/** Mutes the music. */
static void _Mute(f32 fade) {
    snd::bgm::_Mute(fade);
    as::Context::current()->done();
}

/** Ends the muting of the music. */
static void _ResumeMute(f32 fade) {
    snd::bgm::_ResumeMute(fade);
    as::Context::current()->done();
}

/** Whether music is playing. */
static bool IsActive() {
    as::Context::current()->done();
    return snd::bgm::IsActive();
}

/** Whether track `ch` of the music is playing. */
static bool IsActive(s32 ch) {
    as::Context::current()->done();
    return snd::bgm::IsActive(ch);
}

/** Sets the volume of the music. */
static void SetVolume(f32 vol, f32 fade) {
    snd::bgm::SetVolume(vol, fade);
    as::Context::current()->done();
}

/** The volume of the music. */
static f32 GetVolume() {
    as::Context::current()->done();
    return snd::bgm::GetVolume();
}

/** Sets the volume of track `ch`. */
static void SetVolume(s32 ch, f32 vol, f32 fade) {
    snd::bgm::SetVolume(ch, vol, fade);
    as::Context::current()->done();
}

/** The volume of track `ch`. */
static f32 GetVolume(s32 ch) {
    as::Context::current()->done();
    return snd::bgm::GetVolume(ch);
}

/** Sets the volume of track `ch` used to fade from one track to another. */
static void SetVolumeForCrossFade(s32 ch, f32 vol, f32 fade) {
    snd::g_GogoS->SetVolumeForCrossFade(ch, vol, fade);
    as::Context::current()->done();
}

/** The cross-fade volume of track `ch`. */
static f32 GetVolumeForCrossFade(s32 ch) {
    as::Context::current()->done();
    return snd::g_GogoS->GetVolumeForCrossFade(ch);
}

/** Sets the second volume of the music. */
static void SetVolumeEx(f32 vol, f32 fade) {
    snd::bgm::SetVolumeEx(vol, fade);
    as::Context::current()->done();
}

/** Sets the second volume of track `ch`. */
static void SetVolumeEx(s32 ch, f32 vol, f32 fade) {
    snd::bgm::SetVolumeEx(ch, vol, fade);
    as::Context::current()->done();
}

/** Sets how far left or right the music is heard. */
static void SetPan(f32 pan, f32 fade) {
    snd::bgm::SetPan(pan, fade);
    as::Context::current()->done();
}

/** Sets how far left or right track `ch` of the music is heard. */
static void SetPan(s32 ch, f32 pan, f32 fade) {
    snd::bgm::SetPan(ch, pan, fade);
    as::Context::current()->done();
}

/** Sets how far to the front or back the music is heard. */
static void SetSurroundPan(f32 pan, f32 fade) {
    snd::bgm::SetSurroundPan(pan, fade);
    as::Context::current()->done();
}

/** Sets how far to the front or back track `ch` of the music is heard. */
static void SetSurroundPan(s32 ch, f32 pan, f32 fade) {
    snd::bgm::SetSurroundPan(ch, pan, fade);
    as::Context::current()->done();
}

/** Sets the pitch of the music. */
static void SetPitch(f32 pitch, f32 fade) {
    snd::bgm::SetPitch(pitch, fade);
    as::Context::current()->done();
}

/** The pitch of the music. */
static f32 GetPitch() {
    as::Context::current()->done();
    return snd::bgm::GetPitch();
}

/** Sets the pitch of track `ch`. */
static void SetPitch(s32 ch, f32 pitch, f32 fade) {
    snd::bgm::SetPitch(ch, pitch, fade);
    as::Context::current()->done();
}

/** The pitch of track `ch`. */
static f32 GetPitch(s32 ch) {
    as::Context::current()->done();
    return snd::bgm::GetPitch(ch);
}

/** Sets the low-pass filter of the music. */
static void SetLPF(f32 lpf, f32 fade) {
    snd::bgm::SetLPF(lpf, fade);
    as::Context::current()->done();
}

/** Sets the low-pass filter of track `ch` of the music. */
static void SetLPF(s32 ch, f32 lpf, f32 fade) {
    snd::bgm::SetLPF(ch, lpf, fade);
    as::Context::current()->done();
}

/** Sets the second low-pass filter of the music. */
static void SetLPFEx(f32 lpf, f32 fade) {
    snd::bgm::SetLPFEx(lpf, fade);
    as::Context::current()->done();
}

/** Turns the music down to `rate` of its volume. */
static void Silent(f32 rate, f32 fade) {
    snd::bgm::Silent(rate, fade);
    as::Context::current()->done();
}

/** Turns track `ch` down to `rate` of its volume. */
static void Silent(s32 ch, f32 rate, f32 fade) {
    snd::bgm::Silent(ch, rate, fade);
    as::Context::current()->done();
}

/** How long the music has played. */
static f32 GetPlayTime() {
    as::Context::current()->done();
    return snd::bgm::GetPlayTime();
}

/** How long track `ch` has played. */
static f32 GetPlayTime(s32 ch) {
    as::Context::current()->done();
    return snd::bgm::GetPlayTime(ch);
}

/** The flag name of the music that plays, or "". */
static as::string GetCurrentBGM() {
    as::Context::current()->done();
    const char* name = snd::bgm::GetCurrentBGM();
    if (name != nullptr) {
        return as::string(name);
    }
    return as::string("");
}

/** Plays the countdown's music `flag_name` over the music of the map. */
static void PlayTimer(const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    snd::bgm::PlayTimer(flag_name.c_str(), fade, dly, vol);
    as::Context::current()->done();
}

/** Stops the countdown's music. */
static void StopTimer(f32 fade) {
    snd::bgm::StopTimer(fade);
    as::Context::current()->done();
}

/** Whether the countdown's music is playing. */
static bool IsActiveTimer() {
    as::Context::current()->done();
    return snd::bgm::IsActiveTimer();
}

/** Sets the volume of the countdown's music. */
static void SetVolumeTimer(f32 vol, f32 fade) {
    snd::bgm::SetVolumeTimer(vol, fade);
    as::Context::current()->done();
}

/** The volume of the countdown's music. */
static f32 GetVolumeTimer() {
    as::Context::current()->done();
    return snd::bgm::GetVolumeTimer();
}

/** The half beat the music is at. */
static s32 GetHalfBeatCtrlBGM() {
    as::Context::current()->done();
    return snd::bgm::GetHalfBeatCtrlBGM();
}

/** The beat the music is at. */
static s32 GetBeatCtrlBGM() {
    as::Context::current()->done();
    return snd::bgm::GetBeatCtrlBGM();
}

/** The bar the music is at. */
static s32 GetMeasureCtrlBGM() {
    as::Context::current()->done();
    return snd::bgm::GetMeasureCtrlBGM();
}

/** The half beat the music is at, with its fraction. */
static f32 GetHalfBeatExCtrlBGM() {
    as::Context::current()->done();
    return snd::bgm::GetHalfBeatExCtrlBGM();
}

/** The beat the music is at, with its fraction. */
static f32 GetBeatExCtrlBGM() {
    as::Context::current()->done();
    return snd::bgm::GetBeatExCtrlBGM();
}

/** The bar the music is at, with its fraction. */
static f32 GetMeasureExCtrlBGM() {
    as::Context::current()->done();
    return snd::bgm::GetMeasureExCtrlBGM();
}

/** The time the music is at. */
static s32 GetTimeCtrlBGM() {
    as::Context::current()->done();
    return snd::bgm::GetTimeCtrlBGM();
}

/** Loads the music `flag_name`, whose beat the scripts follow. */
static void PrepareBeat(const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    snd::bgm::PrepareBeat(flag_name.c_str(), fade, dly, vol);
    as::Context::current()->done();
}

/** Plays the music `flag_name`, whose beat the scripts follow. */
static void PlayBeat(const as::string& flag_name, f32 fade, f32 dly, f32 vol) {
    snd::bgm::PlayBeat(flag_name.c_str(), fade, dly, vol);
    as::Context::current()->done();
}

/** Lets the train's music get quieter with the distance to the train. */
static void EnableTrainBGM() {
    snd::g_GogoS->GetBGM()->m_TrainEnabled = true;
    snd::bgm::EnableTrain();
    as::Context::current()->done();
}

/** Ends EnableTrainBGM. */
static void DisableTrainBGM() {
    snd::g_GogoS->GetBGM()->m_TrainEnabled = false;
    snd::bgm::DisableTrain();
    as::Context::current()->done();
}

/** Whether the train's music gets quieter with the distance. */
static bool IsEnableTrainBGM() {
    as::Context::current()->done();
    return snd::g_GogoS->GetBGM()->m_TrainEnabled;
}

/** Sets where the train's music comes from. */
static void SetPositionTrainBGM(f32 x, f32 y, f32 z) {
    snd::g_GogoS->GetBGM()->m_TrainPos.Set(x, y, z);
    as::Context::current()->done();
}

/** Sets the distance at which the train's music is quietest, and its volume and low-pass filter there. */
static void SetParamTrainBGM(f32 max_dist, f32 min_vol, f32 max_lpf) {
    snd::CustomBGM* bgm = snd::g_GogoS->GetBGM();
    bgm->m_TrainMaxDist = max_dist;
    bgm->m_TrainMinVol = min_vol;
    bgm->m_TrainMaxLPF = max_lpf;
    as::Context::current()->done();
}

/** Pauses the music while the music box plays. */
static void PauseBGMforMusicBox(f32 fade) {
    snd::g_GogoS->GetBGM()->PauseForMusicBox(fade);
    as::Context::current()->done();
}

/** Goes on with the music after the music box. */
static void ResumeBGMforMusicBox(f32 fade) {
    snd::g_GogoS->GetBGM()->ResumeForMusicBox(fade);
    as::Context::current()->done();
}

/** Plays the melody `id` of the music box. */
static void PlayMusicBox(const as::string& id, f32 fade) {
    snd::g_GogoS->GetBGM()->PlayMusicBox(id.c_str(), fade);
    as::Context::current()->done();
}

/** Stops the music box. */
static void StopMusicBox(f32 fade) {
    snd::g_GogoS->GetBGM()->StopMusicBox(fade);
    as::Context::current()->done();
}

/** Plays the battle music `flag_name`. */
static void PlayBattle(const as::string& flag_name) {
    const char* name = flag_name.c_str();
    snd::g_Battle->Play(name, false);
    as::Context::current()->done();
}

/** Stops the battle music. */
static void StopBattle(f32 fade) {
    snd::g_Battle->Stop(fade);
    as::Context::current()->done();
}

/** Pauses the battle music. */
static void PauseBattle(f32 fade) {
    snd::Battle* battle = snd::g_Battle;
    if (battle->m_CommandVoice.isValid()) {
        battle->m_CommandVoice.Get<snd::Voice>()->Pause(fade, false);
    }
    if (battle->m_MainVoice.isValid()) {
        battle->m_MainVoice.Get<snd::Voice>()->Pause(fade, false);
    }
    as::Context::current()->done();
}

/** Goes on with the paused battle music. */
static void ResumePauseBattle(f32 fade) {
    snd::Battle* battle = snd::g_Battle;
    if (battle->m_CommandVoice.isValid()) {
        battle->m_CommandVoice.Get<snd::Voice>()->ResumePause(fade);
    }
    if (battle->m_MainVoice.isValid()) {
        battle->m_MainVoice.Get<snd::Voice>()->ResumePause(fade);
    }
    as::Context::current()->done();
}

static as::RegisterNamespace s_Namespace("snd::bgm");
static as::RegisterGlobalFunction s_CleanStack("snd::bgm", asFUNCTION(CleanStack), "void CleanStack()");
static as::RegisterGlobalFunction s_PlayOrderCtrlBGM("snd::bgm", asFUNCTION(PlayOrderCtrlBGM), "void PlayOrderCtrlBGM(const string& bgm_id, int no=0, int skip_time=0)");
static as::RegisterGlobalFunction s_PlaySyncCtrlBGM("snd::bgm", asFUNCTION(PlaySyncCtrlBGM), "void PlaySyncCtrlBGM(const string& bgm_id, int skip_time=0)");
static as::RegisterGlobalFunction s_ChangeCtrlBGM("snd::bgm", asFUNCTION(ChangeCtrlBGM), "void ChangeCtrlBGM(int no, bool noBridge=false)");
static as::RegisterGlobalFunction s_WaitDoneChangeCtrlBGM("snd::bgm", asFUNCTION(WaitDoneChangeCtrlBGM), "void WaitDoneChangeCtrlBGM()");
static as::RegisterGlobalFunction s_Prepare("snd::bgm", asFUNCTIONPR(Prepare, (const as::string&, f32, f32, f32, s32), void), "void Prepare(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f, int skip_time=0)");
static as::RegisterGlobalFunction s_Prepare2("snd::bgm", asFUNCTIONPR(Prepare, (CScriptArray&, f32, f32, f32, s32), void), "void Prepare(array<string>& list, float fade=0.0f, float dly=0.0f, float vol=1.0f, int skip_time=0)");
static as::RegisterGlobalFunction s_IsPrepared("snd::bgm", asFUNCTION(IsPrepared), "bool IsPrepared()");
static as::RegisterGlobalFunction s_WaitPrepared("snd::bgm", asFUNCTION(WaitPrepared), "void WaitPrepared()");
static as::RegisterGlobalFunction s_Start("snd::bgm", asFUNCTION(Start), "void Start()");
static as::RegisterGlobalFunction s_Play("snd::bgm", asFUNCTIONPR(Play, (const as::string&, f32, f32, f32, s32), void), "void Play(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f, int skip_time=0)");
static as::RegisterGlobalFunction s_PlayOrResume("snd::bgm", asFUNCTION(PlayOrResume), "void PlayOrResume(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f, int skip_time=0)");
static as::RegisterGlobalFunction s_Play2("snd::bgm", asFUNCTIONPR(Play, (CScriptArray&, f32, f32, f32, s32), void), "void Play(array<string>& list, float fade=0.0f, float dly=0.0f, float vol=1.0f, int skip_time=0)");
static as::RegisterGlobalFunction s_PlayAdd("snd::bgm", asFUNCTION(PlayAdd), "void PlayAdd(int ch, const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f, int skip_time=0)");
static as::RegisterGlobalFunction s_PlaySync("snd::bgm", asFUNCTION(PlaySync), "void PlaySync(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlayAddSync("snd::bgm", asFUNCTION(PlayAddSync), "void PlayAddSync(int ch, const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f, int skip_time=0)");
static as::RegisterGlobalFunction s_Stop("snd::bgm", asFUNCTIONPR(Stop, (f32), void), "void Stop(float fade=0.0f)");
static as::RegisterGlobalFunction s_Stop2("snd::bgm", asFUNCTIONPR(Stop, (s32, f32), void), "void Stop(as_s32 ch, as_f32 fade)");
static as::RegisterGlobalFunction s_Pause("snd::bgm", asFUNCTIONPR(Pause, (f32), void), "void Pause(float fade=0.0f)");
static as::RegisterGlobalFunction s_PauseCh("snd::bgm", asFUNCTIONPR(Pause, (s32, f32), void), "void Pause(as_s32 ch, as_f32 fade)");
static as::RegisterGlobalFunction s_ResumePause("snd::bgm", asFUNCTIONPR(ResumePause, (f32), void), "void ResumePause(float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumePauseCh("snd::bgm", asFUNCTIONPR(ResumePause, (s32, f32), void), "void ResumePause(as_s32 ch, as_f32 fade)");
static as::RegisterGlobalFunction s_Pause2("snd::bgm", asFUNCTION(Pause2), "void Pause2(float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumePause2("snd::bgm", asFUNCTION(ResumePause2), "void ResumePause2(float fade=0.0f)");
static as::RegisterGlobalFunction s__Mute("snd::bgm", asFUNCTION(_Mute), "void _Mute(float fade=0.0f)");
static as::RegisterGlobalFunction s__ResumeMute("snd::bgm", asFUNCTION(_ResumeMute), "void _ResumeMute(float fade=0.0f)");
static as::RegisterGlobalFunction s_IsActive("snd::bgm", asFUNCTIONPR(IsActive, (), bool), "bool IsActive()");
static as::RegisterGlobalFunction s_IsActive2("snd::bgm", asFUNCTIONPR(IsActive, (s32), bool), "bool IsActive(as_s32 ch)");
static as::RegisterGlobalFunction s_SetVolume("snd::bgm", asFUNCTIONPR(SetVolume, (f32, f32), void), "void SetVolume(float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_GetVolume("snd::bgm", asFUNCTIONPR(GetVolume, (), f32), "as_f32 GetVolume()");
static as::RegisterGlobalFunction s_SetVolume2("snd::bgm", asFUNCTIONPR(SetVolume, (s32, f32, f32), void), "void SetVolume(as_s32 ch, as_f32 vol, as_f32 fade)");
static as::RegisterGlobalFunction s_GetVolume2("snd::bgm", asFUNCTIONPR(GetVolume, (s32), f32), "as_f32 GetVolume(as_s32 ch)");
static as::RegisterGlobalFunction s_SetVolumeForCrossFade("snd::bgm", asFUNCTION(SetVolumeForCrossFade), "void SetVolumeForCrossFade(as_s32 ch, as_f32 vol, as_f32 fade)");
static as::RegisterGlobalFunction s_GetVolumeForCrossFade("snd::bgm", asFUNCTION(GetVolumeForCrossFade), "as_f32 GetVolumeForCrossFade(as_s32 ch)");
static as::RegisterGlobalFunction s_SetVolumeEx("snd::bgm", asFUNCTIONPR(SetVolumeEx, (f32, f32), void), "void SetVolumeEx(float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetVolumeEx2("snd::bgm", asFUNCTIONPR(SetVolumeEx, (s32, f32, f32), void), "void SetVolumeEx(as_s32 ch, as_f32 vol, as_f32 fade)");
static as::RegisterGlobalFunction s_SetPan("snd::bgm", asFUNCTIONPR(SetPan, (f32, f32), void), "void SetPan(float pan, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetPan2("snd::bgm", asFUNCTIONPR(SetPan, (s32, f32, f32), void), "void SetPan(as_s32 ch, as_f32 pan, as_f32 fade)");
static as::RegisterGlobalFunction s_SetSurroundPan("snd::bgm", asFUNCTIONPR(SetSurroundPan, (f32, f32), void), "void SetSurroundPan(float pan, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetSurroundPan2("snd::bgm", asFUNCTIONPR(SetSurroundPan, (s32, f32, f32), void), "void SetSurroundPan(as_s32 ch, as_f32 pan, as_f32 fade)");
static as::RegisterGlobalFunction s_SetPitch("snd::bgm", asFUNCTIONPR(SetPitch, (f32, f32), void), "void SetPitch(float pitch, float fade=0.0f)");
static as::RegisterGlobalFunction s_GetPitch("snd::bgm", asFUNCTIONPR(GetPitch, (), f32), "as_f32 GetPitch()");
static as::RegisterGlobalFunction s_SetPitch2("snd::bgm", asFUNCTIONPR(SetPitch, (s32, f32, f32), void), "void SetPitch(as_s32 ch, as_f32 pitch, as_f32 fade)");
static as::RegisterGlobalFunction s_GetPitch2("snd::bgm", asFUNCTIONPR(GetPitch, (s32), f32), "as_f32 GetPitch(as_s32 ch)");
static as::RegisterGlobalFunction s_SetLPF("snd::bgm", asFUNCTIONPR(SetLPF, (f32, f32), void), "void SetLPF(float lpf, float fade=0.0f)");
static as::RegisterGlobalFunction s_SetLPF2("snd::bgm", asFUNCTIONPR(SetLPF, (s32, f32, f32), void), "void SetLPF(as_s32 ch, as_f32 lpf, as_f32 fade)");
static as::RegisterGlobalFunction s_SetLPFEx("snd::bgm", asFUNCTION(SetLPFEx), "void SetLPFEx(float lpf, float fade=0.0f)");
static as::RegisterGlobalFunction s_Silent("snd::bgm", asFUNCTIONPR(Silent, (f32, f32), void), "void Silent(float rate, float fade=0.0f)");
static as::RegisterGlobalFunction s_Silent2("snd::bgm", asFUNCTIONPR(Silent, (s32, f32, f32), void), "void Silent(as_s32 ch, as_f32 rate, as_f32 fade)");
static as::RegisterGlobalFunction s_GetPlayTime("snd::bgm", asFUNCTIONPR(GetPlayTime, (), f32), "as_f32 GetPlayTime()");
static as::RegisterGlobalFunction s_GetPlayTime2("snd::bgm", asFUNCTIONPR(GetPlayTime, (s32), f32), "as_f32 GetPlayTime(as_s32 ch)");
static as::RegisterGlobalFunction s_GetCurrentBGM("snd::bgm", asFUNCTION(GetCurrentBGM), "string GetCurrentBGM()");
static as::RegisterGlobalFunction s_PlayTimer("snd::bgm", asFUNCTION(PlayTimer), "void PlayTimer(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_StopTimer("snd::bgm", asFUNCTION(StopTimer), "void StopTimer(float fade=0.0f)");
static as::RegisterGlobalFunction s_IsActiveTimer("snd::bgm", asFUNCTION(IsActiveTimer), "bool IsActiveTimer()");
static as::RegisterGlobalFunction s_SetVolumeTimer("snd::bgm", asFUNCTION(SetVolumeTimer), "void SetVolumeTimer(float vol, float fade=0.0f)");
static as::RegisterGlobalFunction s_GetVolumeTimer("snd::bgm", asFUNCTION(GetVolumeTimer), "as_f32 GetVolumeTimer()");
static as::RegisterGlobalFunction s_GetHalfBeatCtrlBGM("snd::bgm", asFUNCTION(GetHalfBeatCtrlBGM), "as_s32 GetHalfBeatCtrlBGM()");
static as::RegisterGlobalFunction s_GetBeatCtrlBGM("snd::bgm", asFUNCTION(GetBeatCtrlBGM), "as_s32 GetBeatCtrlBGM()");
static as::RegisterGlobalFunction s_GetMeasureCtrlBGM("snd::bgm", asFUNCTION(GetMeasureCtrlBGM), "as_s32 GetMeasureCtrlBGM()");
static as::RegisterGlobalFunction s_GetHalfBeatExCtrlBGM("snd::bgm", asFUNCTION(GetHalfBeatExCtrlBGM), "as_f32 GetHalfBeatExCtrlBGM()");
static as::RegisterGlobalFunction s_GetBeatExCtrlBGM("snd::bgm", asFUNCTION(GetBeatExCtrlBGM), "as_f32 GetBeatExCtrlBGM()");
static as::RegisterGlobalFunction s_GetMeasureExCtrlBGM("snd::bgm", asFUNCTION(GetMeasureExCtrlBGM), "as_f32 GetMeasureExCtrlBGM()");
static as::RegisterGlobalFunction s_GetTimeCtrlBGM("snd::bgm", asFUNCTION(GetTimeCtrlBGM), "as_s32 GetTimeCtrlBGM()");
static as::RegisterGlobalFunction s_PrepareBeat("snd::bgm", asFUNCTION(PrepareBeat), "void PrepareBeat(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_PlayBeat("snd::bgm", asFUNCTION(PlayBeat), "void PlayBeat(const string& flag_name, float fade=0.0f, float dly=0.0f, float vol=1.0f)");
static as::RegisterGlobalFunction s_EnableTrainBGM("snd::bgm", asFUNCTION(EnableTrainBGM), "void EnableTrainBGM()");
static as::RegisterGlobalFunction s_DisableTrainBGM("snd::bgm", asFUNCTION(DisableTrainBGM), "void DisableTrainBGM()");
static as::RegisterGlobalFunction s_IsEnableTrainBGM("snd::bgm", asFUNCTION(IsEnableTrainBGM), "bool IsEnableTrainBGM()");
static as::RegisterGlobalFunction s_SetPositionTrainBGM("snd::bgm", asFUNCTION(SetPositionTrainBGM), "void SetPositionTrainBGM(as_f32 x, as_f32 y, as_f32 z)");
static as::RegisterGlobalFunction s_SetParamTrainBGM("snd::bgm", asFUNCTION(SetParamTrainBGM), "void SetParamTrainBGM(as_f32 max_dist, as_f32 min_vol, as_f32 max_lpf)");
static as::RegisterGlobalFunction s_PauseBGMforMusicBox("snd::bgm", asFUNCTION(PauseBGMforMusicBox), "void PauseBGMforMusicBox(as_f32 fade)");
static as::RegisterGlobalFunction s_ResumeBGMforMusicBox("snd::bgm", asFUNCTION(ResumeBGMforMusicBox), "void ResumeBGMforMusicBox(as_f32 fade)");
static as::RegisterGlobalFunction s_PlayMusicBox("snd::bgm", asFUNCTION(PlayMusicBox), "void PlayMusicBox(const string& id, as_f32 fade)");
static as::RegisterGlobalFunction s_StopMusicBox("snd::bgm", asFUNCTION(StopMusicBox), "void StopMusicBox(as_f32 fade)");
static as::RegisterGlobalFunction s_PlayBattle("snd::bgm", asFUNCTION(PlayBattle), "void PlayBattle(const string& flag_name)");
static as::RegisterGlobalFunction s_StopBattle("snd::bgm", asFUNCTION(StopBattle), "void StopBattle(float fade=0.0f)");
static as::RegisterGlobalFunction s_PauseBattle("snd::bgm", asFUNCTION(PauseBattle), "void PauseBattle(float fade=0.0f)");
static as::RegisterGlobalFunction s_ResumePauseBattle("snd::bgm", asFUNCTION(ResumePauseBattle), "void ResumePauseBattle(float fade=0.0f)");
