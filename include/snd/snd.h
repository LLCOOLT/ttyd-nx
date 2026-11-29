#pragma once

// The sound library's API: the free functions the game's script natives call (src/script/snd).
// Each namespace mirrors a script namespace (`snd::bgm`, `snd::env`, ...), and each function works
// on the library object of its kind (snd::BGM, snd::Env, ...) or on snd::Manager. Names and
// parameter names follow the script declarations of the natives that call them; strings are
// passed as `c_str()`.

#include "snd/fade.h"
#include "snd/fnd/vec3.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

namespace data {
struct SurroundData;
}  // namespace data

// Whether the sound data has the label `label` (0x71000277f0).
bool IsExistLabel(const char* label);
// Handles to the voice and the mixer slot called `name` (0x7100026d30, 0x7100026d50).
VoiceHandle GetVoiceHandle(const char* name);
SlotHandle GetSlotHandle(const char* name);
// The position of the listener (0x7100026c30).
fnd::Vec3 GetListenerPos(Handle& handle);
// The listener in use (Manager::m_ListenerIndex): released from and held to its position
// (0x7100026b10, 0x7100026b30), placed (0x7100026b50), turned to `angle` degrees (0x7100026b70),
// its angle (0x7100026bd0) and both at once (0x7100026c90); SwitchListener uses the other one
// (0x7100026d10).
void ResumeListener();
void HoldListener();
void SetListenerPos(f32 x, f32 y, f32 z);
void SetListenerAngle(f32 angle);
f32 GetListenerAngle();
void SetListener(f32 x, f32 y, f32 z, f32 angle);
void SwitchListener();
// Where the player is (0x7100026d00), the centre of the surround set-up and the set-up itself
// (0x7100027650, 0x7100027690).
void SetPlayerPos(f32 x, f32 y, f32 z);
void SetSurroundCenter(f32 x, f32 y, f32 z, f32 angle);
void SetSurround(const data::SurroundData* data);
// A handle to the actor `name` (0x7100027510); gives one back (0x7100027530).
ActorHandle GetActorHandle(const char* name, s32 index);
void ReleaseActor(Handle& actor);
// The sound triggers (0x71000276b0, 0x71000276d0) and sound actions
// (0x7100027730-0x7100027770).
Handle CreateSoundTrigger(const char* name);
void DestroySoundTrigger(Handle& handle);
Handle CreateSoundAction(const char* name);
void DestroySoundAction(Handle& handle);
void StopAllSoundAction(f32 fade);
// Leaving the field: the sound effects and the rest fade out separately (0x7100088a10,
// 0x7100088a30).
void ExitFieldSE(f32 fade);
void ExitField(f32 fade);
// Whether stopped music is checked for (0x7100088a50, 0x7100088a70).
void DisableCheckStopBGM();
void EnableCheckStopBGM();
// The sound data that stays loaded for the whole game, the field and the battle
// (0x71000886a0, 0x7100088d10-0x7100088e90).
void LoadData(const char* name);
void CacheLoadCommon(const char* label);
void CacheUnloadCommonFull();
void CacheLoadField(const char* label);
void CacheUnloadFieldFull();
void CacheLoadBattle(const char* label);
void CacheUnloadBattleFull();
bool IsReadyCache();
// Volume control in cut scenes and pitch control of each kind of sound (0x7100088c10-0x7100088cf0).
void EnableCutSceneChangeVolCtrl();
void DisableCutSceneChangeVolCtrl();
void EnablePitchCtrlBGM();
void DisablePitchCtrlBGM();
void EnablePitchCtrlSE();
void DisablePitchCtrlSE();
void EnablePitchCtrlFF();
void DisablePitchCtrlFF();
// Skipping a scene: its start, pauses and end (0x7100088b70-0x7100088c00).
void StartSkipPoint();
void PauseSkipPoint();
void ResumeSkipPoint();
void DoneSkip(f32 fade);
// The field's sound effects around a battle: paused at an encounter (0x7100088a90), resumed
// after it (0x7100088ab0).
void PauseFieldSE(f32 fade);
void ResumeFieldSE(f32 fade);
// Entering the field does nothing (0x7100088ad0); the field's groups of the environment sounds,
// the environment music and the wind (0x7100088ae0); leaving the field's set-up (0x7100088b50);
// stopping everything (0x7100088b60).
void EnterField();
void PrepareField();
void ResetField();
void Reset();
// The listener: its position (0x7100026b50) and direction in degrees (0x7100026b70); switches to
// the other of the two listeners (0x7100026d10); the listener of the sound signals
// (0x7100027650); the surround of the vibration (0x7100027690).
void SetListenerPos(f32 x, f32 y, f32 z);
void SetListenerDir(f32 dir);
void SwitchListener();
void SetSubListener(f32 x, f32 y, f32 z, f32 dir);
void SetVibrationSurround(const data::SurroundData* data);
// The define data as numbers, 0 if there is none (0x7100027600, 0x7100027630).
f32 GetDefineFloat(const char* name);
s32 GetDefineInt(const char* name);
// Restarts the sequence voice `label` (0x7100027820).
void ResetSeqVoice(const char* label);
// The group controller stack (snd::GroupCtrl) (0x7100089870-0x71000898a0).
void GroupCtrlPush(const char* ctrl_name, const char* group_name);
void GroupCtrlPushCurrent(const char* group_name);
void GroupCtrlPop(const char* ctrl_name);

// The fade times the scripts use, in milliseconds, and the footstep volume of wandering
// characters (0x7100eca818-0x7100eca848). Defined in a unit not decompiled yet.
extern s32 SND_FADE_ULTRA_SLOW;
extern s32 SND_FADE_SUPER_SLOW;
extern s32 SND_FADE_VERY_SLOW;
extern s32 SND_FADE_SLOW;
extern s32 SND_FADE_NORMAL;
extern s32 SND_FADE_FAST;
extern s32 SND_FADE_VERY_FAST;
extern s32 SND_FADE_SUPER_FAST;
extern s32 SND_FADE_ULTRA_FAST;
extern s32 SND_FADE_CHANGEMAP;
extern s32 SND_FADE_BATTLE_IN;
extern s32 SND_FADE_BATTLE_OUT;
extern f32 SND_VOLUME_UROURO_FOOTSTEP;
// How much the player's silhouette muffles the voices that take it (0x7100eca84c; 0.5 until
// snd::SetupThread reads the define data).
extern f32 SND_SILHOUETTE_LPF_RATE;
// The pitch of one note for the event scripts.
const s32 EVT_SND_PITCH_NOTE = 50;

namespace bgm {

// Up to six names for the functions that take several tracks, ended by a null entry.
struct NameList {
    void Add(const char* name) {
        m_Names[m_Count] = name;
        m_Names[m_Count + 1] = nullptr;
        m_Count++;
    }

    const char* m_Names[7] = {};
    u32 m_Count = 0;
};

// Background music (snd::BGM) (0x71000757c0-0x7100076a44). `ch` picks one of the music channels;
// the functions without it work on the current one.
void CleanStack();
void PlayOrderCtrlBGM(const char* bgm_id, s32 no, s32 skip_time);
void PlaySyncCtrlBGM(const char* bgm_id, s32 skip_time);
void ChangeCtrlBGM(s32 no, bool noBridge);
// Whether the change ChangeCtrlBGM started is over.
bool IsDoneChangeCtrlBGM();
void Prepare(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
void Prepare(NameList list, f32 fade, f32 dly, f32 vol, s32 skip_time);
bool IsPrepared();
void Start();
void Play(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
void PlayOrResume(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
void Play(NameList list, f32 fade, f32 dly, f32 vol, s32 skip_time);
void PlayAdd(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
void PlaySync(const char* flag_name, f32 fade, f32 dly, f32 vol);
void PlayAddSync(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time);
void Stop(f32 fade);
void Stop(s32 ch, f32 fade);
void _Mute(f32 fade);
void _ResumeMute(f32 fade);
void Pause(f32 fade);
void Pause(s32 ch, f32 fade);
void ResumePause(f32 fade);
void ResumePause(s32 ch, f32 fade);
void Pause2(f32 fade);
void ResumePause2(f32 fade);
bool IsActive();
bool IsActive(s32 ch);
void SetVolume(f32 vol, f32 fade);
void SetVolumeEx(f32 vol, f32 fade);
f32 GetVolume();
void SetVolume(s32 ch, f32 vol, f32 fade);
void SetVolumeEx(s32 ch, f32 vol, f32 fade);
f32 GetVolume(s32 ch);
void SetPan(f32 pan, f32 fade);
void SetPan(s32 ch, f32 pan, f32 fade);
void SetSurroundPan(f32 pan, f32 fade);
void SetSurroundPan(s32 ch, f32 pan, f32 fade);
void SetPitch(f32 pitch, f32 fade);
f32 GetPitch();
void SetPitch(s32 ch, f32 pitch, f32 fade);
f32 GetPitch(s32 ch);
void SetLPF(f32 lpf, f32 fade);
void SetLPF(s32 ch, f32 lpf, f32 fade);
void SetLPFEx(f32 lpf, f32 fade);
void Silent(f32 rate, f32 fade);
void Silent(s32 ch, f32 rate, f32 fade);
f32 GetPlayTime();
f32 GetPlayTime(s32 ch);
// The flag name of the music playing, or null.
const char* GetCurrentBGM();
void PlayTimer(const char* flag_name, f32 fade, f32 dly, f32 vol);
// Whether the top music is paused (0x7100075eb0); the mute volume of the current music and the
// extra volume of the timer's (0x7100076320, 0x7100076540).
bool IsPaused();
void SetMuteVolume(f32 vol, f32 fade);
void SetVolumeExTimer(f32 vol, f32 fade);
void StopTimer(f32 fade);
bool IsActiveTimer();
void SetVolumeTimer(f32 vol, f32 fade);
f32 GetVolumeTimer();
s32 GetHalfBeatCtrlBGM();
s32 GetBeatCtrlBGM();
s32 GetMeasureCtrlBGM();
f32 GetHalfBeatExCtrlBGM();
f32 GetBeatExCtrlBGM();
f32 GetMeasureExCtrlBGM();
s32 GetTimeCtrlBGM();
void PrepareBeat(const char* flag_name, f32 fade, f32 dly, f32 vol);
void PlayBeat(const char* flag_name, f32 fade, f32 dly, f32 vol);
// Turn the train music on and off, after the natives set snd::CustomBGM::m_TrainEnabled.
void EnableTrain();
void DisableTrain();

}  // namespace bgm

namespace bus {

// Switches the bus set-up to the one named `id` (0x71000275e0); the natives pass `mode` 1.
void Change(const char* id, s32 mode);

}  // namespace bus

namespace evt {

// Sets and reads the event flag `flag_name` (0x7100027790, 0x71000277b0).
void SetEventValue(const char* flag_name, s32 val);
s32 GetEventValue(const char* flag_name);
// Starts the event `event`; the handle names its script (0x71000277d0).
EventHandle Run(const char* event);
// Puts the parameters of every action set back over `fade` (0x7100027770).
void ResetParams(f32 fade);

}  // namespace evt

namespace se {

// Sound effects (0x7100025800-0x7100026ab0). Prepare loads the voice `name` with the replace
// flag `flag_name` for a later Start; Play starts it at once; the Pos variants place it. The last
// three parameters go into the play parameters unchanged; every caller passes the defaults.
// The variant for an actor.
VoiceHandle Play(const char* name, const char* flag_name, const Handle& actor, Fade fade, f32 dly, f32 vol,
                 s32 mode = 0, u32 flags = 0x10001, s32 id = 0);
VoiceHandle Play(const char* name, const char* flag_name, Fade fade, f32 dly, f32 vol, s32 mode = 0,
                 u32 flags = 0x10001, s32 id = 0);
VoiceHandle PlayPos(const char* name, const char* flag_name, f32 x, f32 y, f32 z, Fade fade, f32 dly,
                    f32 vol, s32 mode = 0, u32 flags = 0x10001, s32 id = 0);
// The variant with the position as a vector (0x7100025b70).
VoiceHandle PlayPos(const char* name, const char* flag_name, const fnd::Vec3& pos, Fade fade, f32 dly, f32 vol,
                    s32 mode = 0, u32 flags = 0x10001, s32 id = 0);
VoiceHandle Prepare(const char* name, const char* flag_name, Fade fade, f32 dly, f32 vol, s32 mode = 0,
                    u32 flags = 0x10001, s32 id = 0);
VoiceHandle PreparePos(const char* name, const char* flag_name, f32 x, f32 y, f32 z, Fade fade, f32 dly,
                       f32 vol, s32 mode = 0, u32 flags = 0x10001, s32 id = 0);
// The variant with the position as a vector (0x7100025ed0).
VoiceHandle PreparePos(const char* name, const char* flag_name, const fnd::Vec3& pos, Fade fade, f32 dly,
                       f32 vol, s32 mode = 0, u32 flags = 0x10001, s32 id = 0);
void Start(Handle& handle);
void Stop(Handle& handle, Fade fade);
// Stops the voice called `name` (0x7100026030).
void Stop(const char* name, Fade fade);
// Stops without the voice's release phase.
void StopNoRelease(Handle& handle, Fade fade);
void Kill(Handle& handle);
void StopAll(Fade fade);
void KillAll();
void Silent(Handle& handle, f32 rate, Fade fade);
void SetVolume(Handle& handle, f32 vol, Fade fade);
f32 GetVolume(Handle& handle);
// The second volume stage (0x7100026470).
void SetVolumeEx(Handle& handle, f32 vol, f32 fade);
void SetPitch(Handle& handle, f32 pitch, Fade fade);
void SetPan(Handle& handle, f32 pan, f32 fade);
void SetSpan(Handle& handle, f32 pan, f32 fade);
bool IsActive(Handle& handle);
void Mute(Handle& handle, f32 fade);
void ResumeMute(Handle& handle, f32 fade);
void Pause(Handle& handle, f32 fade);
void ResumePause(Handle& handle, f32 fade);
void SetBiquad(Handle& handle, f32 pow, f32 fade);
void SetLpf(Handle& handle, f32 pow, f32 fade);
bool IsPrepared(Handle& handle);
void SetPos(Handle& handle, const fnd::Vec3& pos);
void SetPos(Handle& handle, f32 x, f32 y, f32 z);
void GetPos(Handle& handle, fnd::Vec3& pos);
f32 GetPlayTime(Handle& handle);

}  // namespace se

namespace slot {

// The mixer slot `name`: volume (three stages), silencing, mute, pause, filters and the aux send,
// each over `fade` milliseconds (0x7100026d70-0x7100027440).
void SetVolume(const char* name, f32 vol, f32 fade);
void SetVolumeEx(const char* name, f32 vol, f32 fade);
void SetVolumeExEx(const char* name, f32 vol, f32 fade);
f32 GetVolume(const char* name);
f32 GetVolumeEx(const char* name);
f32 GetVolumeExEx(const char* name);
void Silent(const char* name, f32 rate, f32 fade);
void Mute(const char* name, f32 fade);
void ResumeMute(const char* name, f32 fade);
void Pause(const char* name, f32 fade);
void ResumePause(const char* name, f32 fade);
void SetLPF(const char* name, f32 lpf, f32 fade);
// The second low-pass stage and the low-pass value; no native calls them (0x71000272e0,
// 0x7100027360).
void SetLPFEx(const char* name, f32 lpf, f32 fade);
f32 GetLPF(const char* name);
void SetHPF(const char* name, f32 hpf, f32 fade);
void SetSendAuxA(const char* name, f32 send, f32 fade);
// The same for every slot but the master's: volume, low-pass and aux A send (0x71000274c0,
// 0x71000274f0, 0x7100027500).
void SetVolumeAll(f32 vol, f32 fade);
// The second and third volume stages of every slot but the master's (0x71000274d0, 0x71000274e0).
// The second and third volume stages of every slot (0x71000274d0, 0x71000274e0).
void SetVolumeExAll(f32 vol, f32 fade);
void SetVolumeExExAll(f32 vol, f32 fade);
void SetLPFAll(f32 lpf, f32 fade);
void SetSendAuxAAll(f32 send, f32 fade);

}  // namespace slot

namespace dispos {

// The sound set-up ("disposition") of the map `name`: its groups, which load in the background
// (IsReadyGroup), music, environment sounds, wind, effects, aux buses, surround and events
// (0x7100088700-0x71000889f0). The natives without a name pass the current map's.
bool IsReadyGroup();
void SetupGroup(const char* name);
void PlayBGM(const char* name, f32 fade);
void PlayEnvBGM(const char* name);
void PlayEnv(const char* name);
void PlayWind(const char* name);
void SetupEffect(const char* name);
void SetupAuxBus(const char* name);
void SetupSurround(const char* name);
void SetupEvent(const char* name);

}  // namespace dispos

namespace effect {

// The effect parameter SetReturnGain sets on bus 0.
const s32 PARAM_RETURN_GAIN = 11;

// Switches the effect set-up to `id`; the natives pass `mode` 0 (0x7100027580).
void Change(const char* id, s32 mode);
// Sets parameter `param` of effect bus `bus` (0x71000275a0).
void SetParam(s32 bus, s32 param, f32 value, f32 fade);
// Sets the effect's env level, Effect::m_EnvLevel (0x71000275c0).
void SetEnvLevel(f32 level);
// Sets Effect::m_UserParam (0x71000275c0).
void SetUserParam(s32 param);

}  // namespace effect

namespace env {

// Environment sounds (snd::Env): the group of flag `flag_name`, its sub-group, stopping
// (`force` skips the release), elements by name (0x710007a960-0x710007ac10).
void Play(const char* flag_name, f32 fade);
void PlaySub(const char* flag_name);
void Stop(f32 fade, bool force);
void Resume();
void Silent(f32 rate, f32 fade);
void PlayElement(const char* name, f32 fade);
void StopElement(const char* name, f32 fade);
void ForceStopRequest();

}  // namespace env

namespace envbgm {

// Environment music (snd::EnvBGM) (0x7100081c80-0x7100081fa0).
void Play(const char* flag_name);
void Change(const char* flag_name);
void Stop(f32 fade);
void Resume();
void Silent(f32 rate, f32 fade);
void Pause(f32 fade);
void ResumePause(f32 fade);
void Mute(f32 fade);
void ResumeMute(f32 fade);
void SetVolume(f32 vol, f32 fade);
void SetVolume(s32 ch, f32 vol, f32 fade);
void PlayElement(const char* name, f32 fade);
void StopElement(const char* name, f32 fade);
void SetVolumeElement(const char* name, f32 vol, f32 fade);
void SetLPFElement(const char* name, f32 lpf, f32 fade);
void ResetBGM(f32 fade);

}  // namespace envbgm

namespace ff {

// Fanfares (snd::FF) (0x7100085900-0x7100085b30).
void Play(const char* flag_name, f32 fade, f32 dly, f32 vol);
void PlayMuteBGM(const char* flag_name, f32 fade, f32 dly, f32 vol);
void PlaySilentBGM(const char* flag_name, f32 rate, f32 fade, f32 dly, f32 vol);
void PlayNoCtrlBGM(const char* flag_name, f32 fade, f32 dly, f32 vol);
void Stop(f32 fade);
bool IsActive();
void SetVolume(f32 vol, f32 fade);
void SetPan(f32 pan, f32 fade);
void SetSurroundPan(f32 pan, f32 fade);
void SetLPF(f32 lpf, f32 fade);

}  // namespace ff

namespace wind {

// Wind sounds (snd::Wind): plays the group set up under `name` (0x7100084a00), stops every
// playing group (0x7100084a40), plays the current group again (0x7100084aa0).
void Play(const char* name);
void Stop(f32 fade);
void Resume();

}  // namespace wind

// Makes the sound trigger set called `name` (0x71000276b0) and takes it back (0x71000276d0);
// the same for the sound action set called `name` (0x7100027730, 0x7100027750).
Handle CreateSoundTrigger(const char* name);
void ReleaseSoundTrigger(Handle& trigger);
Handle CreateSoundAction(const char* name);
void ReleaseSoundAction(Handle& action);

// Passes the string `str` to the sound trigger `trigger` (0x71000276f0).
void SoundTriggerSetString(Handle& trigger, const char* str);

}  // namespace snd
