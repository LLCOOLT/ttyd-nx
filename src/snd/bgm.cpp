#include "snd/bgm.h"

namespace snd {

namespace {

BGM* s_Instance;

}  // namespace

void BGM::Clear(f32 fade) {
    while (m_Stack.size() != 0) {
        Stop(fade, true);
    }
}

namespace bgm {

void SetInstance(BGM* bgm) {
    s_Instance = bgm;
}

void Create() {
    s_Instance = new BGM;
}

void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

BGM* GetInstance() {
    return s_Instance;
}

void PlayOrderCtrlBGM(const char* bgm_id, s32 no, s32 skip_time) {
    s_Instance->PlayCtrlBGM(bgm_id, false, no, skip_time);
}

void PlaySyncCtrlBGM(const char* bgm_id, s32 skip_time) {
    s_Instance->PlayCtrlBGM(bgm_id, true, 0, skip_time);
}

void Prepare(NameList list, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->Prepare(list, fade, dly, vol, skip_time, -1);
}

bool IsPrepared() {
    return s_Instance->IsPrepared();
}

void Play(NameList list, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->Play(list, fade, dly, vol, skip_time, 0);
}

void PlayAdd(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->PlayAdd(ch, flag_name, fade, dly, vol, skip_time);
}

void PlayAddSync(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->PlayAddSync(ch, flag_name, fade, dly, vol, skip_time);
}

void Stop(f32 fade) {
    s_Instance->Stop(fade, false);
}

void _Mute(f32 fade) {
    s_Instance->Mute(fade);
}

void _ResumeMute(f32 fade) {
    s_Instance->ResumeMute(fade);
}

void Pause(f32 fade) {
    s_Instance->Pause(fade);
}

void ResumePause(f32 fade) {
    s_Instance->ResumePause(fade);
}

void Pause2(f32 fade) {
    s_Instance->Pause2(fade);
}

void ResumePause2(f32 fade) {
    s_Instance->ResumePause2(fade);
}

void SetVolume(f32 vol, f32 fade) {
    s_Instance->SetVolume(vol, fade);
}

void SetVolumeEx(f32 vol, f32 fade) {
    s_Instance->SetVolumeEx(vol, fade);
}

f32 GetVolume() {
    return s_Instance->GetVolume();
}

void SetVolume(s32 ch, f32 vol, f32 fade) {
    s_Instance->SetVolume(ch, vol, fade);
}

void SetPan(f32 pan, f32 fade) {
    s_Instance->SetPan(pan, fade);
}

void SetSurroundPan(f32 pan, f32 fade) {
    s_Instance->SetSurroundPan(pan, fade);
}

void SetPitch(f32 pitch, f32 fade) {
    s_Instance->SetPitch(pitch, fade);
}

f32 GetPitch() {
    return s_Instance->GetPitch();
}

void SetLPF(f32 lpf, f32 fade) {
    s_Instance->SetLPF(lpf, fade);
}

void SetLPFEx(f32 lpf, f32 fade) {
    s_Instance->SetLPFEx(lpf, fade);
}

void Silent(f32 rate, f32 fade) {
    s_Instance->Silent(rate, fade);
}

void StopTimer(f32 fade) {
    s_Instance->StopTimer(fade);
}

void SetVolumeTimer(f32 vol, f32 fade) {
    s_Instance->SetVolumeTimer(vol, fade);
}

f32 GetVolumeTimer() {
    return s_Instance->GetVolumeTimer();
}

void PrepareBeat(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->PrepareBeat(flag_name, fade, 0.0f, 1.0f, 0);
}

void PlayBeat(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->PlayBeat(flag_name, fade, 0.0f, 1.0f, 0);
}

void CleanStack() {
    s_Instance->CleanStack();
}

}  // namespace bgm

}  // namespace snd
