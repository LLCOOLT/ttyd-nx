#include "snd/bgm.h"

#include "snd/voice.h"

namespace snd {

namespace {

BGM* s_Instance;

}  // namespace

BGM::~BGM() { Clear(0.0f); }

void BGM::Clear(f32 fade) {
    while (m_Stack.size() != 0) {
        Stop(fade, true);
    }
}

void BGM::Mute(f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->Mute(fade, false);
        }
    }
    entry.m_IsMuted = true;
}

void BGM::MuteForFF(f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->Mute(fade, false);
        }
    }
    entry.m_IsMutedForFF = true;
}

void BGM::Pause(f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->Pause(fade, false);
        }
    }
    entry.m_IsPaused = true;
}

void BGM::Pause2(f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->Pause(fade, false);
        }
    }
    entry.m_IsPaused2 = true;
}

void BGM::ResumeMute(f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    entry.m_IsMuted = false;
    if (entry.m_IsMutedForFF) {
        return;
    }
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->ResumeMute(fade);
        }
    }
}

void BGM::ResumeMuteForFF(f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    entry.m_IsMutedForFF = false;
    if (entry.m_IsMuted) {
        return;
    }
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->ResumeMute(fade);
        }
    }
}

void BGM::ResumePause(f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    entry.m_IsPaused = false;
    if (entry.m_IsPaused2) {
        return;
    }
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->ResumePause(fade);
        }
    }
}

void BGM::ResumePause2(f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    entry.m_IsPaused2 = false;
    if (entry.m_IsPaused) {
        return;
    }
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->ResumePause(fade);
        }
    }
}

f32 BGM::GetVolume() {
    if (m_Stack.size() == 0) {
        return 0.0f;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            return static_cast<Param*>(voice)->GetVolume();
        }
    }
    return 0.0f;
}

f32 BGM::GetPitch() {
    if (m_Stack.size() == 0) {
        return 0.0f;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            return static_cast<Param*>(voice)->GetPitch();
        }
    }
    return 0.0f;
}

void BGM::SetPan(f32 pan, f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            static_cast<Param*>(voice)->SetPan(pan, fade);
        }
    }
}

void BGM::SetSurroundPan(f32 pan, f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            static_cast<Param*>(voice)->SetSpan(pan, fade);
        }
    }
}

void BGM::SetLPF(f32 lpf, f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            static_cast<Param*>(voice)->SetLpf(entry.m_Channels[i].m_LpfBase + lpf, fade);
        }
    }
}

void BGM::SetLPFEx(f32 lpf, f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            static_cast<Param*>(voice)->SetLpfEx(entry.m_Channels[i].m_LpfBase + lpf, fade);
        }
    }
}

void BGM::SetPitch(f32 pitch, f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            static_cast<Param*>(voice)->SetPitch(pitch, Fade(fade));
        }
    }
}

void BGM::SetVolumeTimer(f32 vol, f32 fade) {
    if (m_Stack.size() == 0 || !m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            static_cast<Param*>(voice)->SetVolume(vol, Fade(fade));
        }
    }
}

f32 BGM::GetVolumeTimer() {
    if (m_Stack.size() == 0 || !m_Stack.back().m_IsTimer) {
        return 0.0f;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            return static_cast<Param*>(voice)->GetVolume();
        }
    }
    return 0.0f;
}

void BGM::Stop(f32 fade, bool force) {
    if (!force && m_Stack.size() != 0 && m_Stack.back().m_IsTimer) {
        return;
    }
    if (m_Stack.size() == 0) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->Stop(Fade(fade), false);
        }
    }
    m_Stack.pop_back();
    m_StopCount = 0;
}

void BGM::StopTimer(f32 fade) {
    if (m_Stack.size() == 0 || !m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->Stop(Fade(fade), false);
        }
    }
    m_Stack.pop_back();
}

void BGM::SetVolumeEx(s32 ch, f32 vol, f32 fade) {
    if (m_Stack.size() == 0) {
        return;
    }
    if (m_Stack.back().m_IsTimer) {
        if (m_Stack.size() == 1) {
            return;
        }
        Entry& entry = m_Stack[m_Stack.size() - 2];
        if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
            Voice* voice = entry.GetChannel(ch).m_Voice.Get<Voice>();
            if (voice != nullptr) {
                voice->SetVolumeExEx(vol, fade);
            }
        }
        return;
    }
    Entry& entry = m_Stack.back();
    Voice* voice = entry.GetChannel(ch).m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->SetVolumeExEx(vol, fade);
    }
    entry.GetChannel(ch).m_VolumeEx = vol;
}

namespace bgm {

bool IsActiveTimer() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return false;
    }
    return bgm->m_Stack.back().m_IsTimer;
}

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

void ChangeCtrlBGM(s32 no, bool noBridge) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    BGM::Entry& entry = bgm->m_Stack.back();
    if (entry.m_Sync != 0 || entry.m_CtrlNo == no) {
        return;
    }
    entry.m_NextCtrlNo = no;
    entry.m_ChangeTime = 0.0f;
    entry.m_NoBridge = noBridge;
    bgm->m_ChangeState = 3;
}

bool IsDoneChangeCtrlBGM() {
    return s_Instance->m_ChangeState == 2;
}

void Start() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    Voice* voice = bgm->m_Stack.back().m_Channels[0].m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->Start();
    }
}

bool IsActive() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return false;
    }
    BGM::Entry* entry = &bgm->m_Stack.back();
    if (entry->m_IsTimer) {
        if (bgm->m_Stack.size() == 1) {
            return false;
        }
        entry = &bgm->m_Stack[bgm->m_Stack.size() - 2];
    }
    HandlePtr* voice = entry->m_Channels[0].m_Voice.GetPtr();
    if (voice == nullptr) {
        return false;
    }
    return static_cast<Voice*>(voice)->IsActive();
}

bool IsActive(s32 ch) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return false;
    }
    BGM::Entry* entry = &bgm->m_Stack.back();
    if (entry->m_IsTimer) {
        if (bgm->m_Stack.size() == 1) {
            return false;
        }
        entry = &bgm->m_Stack[bgm->m_Stack.size() - 2];
    }
    HandlePtr* voice = entry->GetChannel(ch).m_Voice.GetPtr();
    if (voice == nullptr) {
        return false;
    }
    return static_cast<Voice*>(voice)->IsActive();
}

void SetVolumeEx(s32 ch, f32 vol, f32 fade) {
    s_Instance->SetVolumeEx(ch, vol, fade);
}

f32 GetVolume(s32 ch) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    Voice* voice = bgm->m_Stack.back().GetChannel(ch).m_Voice.Get<Voice>();
    if (voice == nullptr) {
        return 0.0f;
    }
    return static_cast<Param*>(voice)->GetVolume();
}


s32 GetHalfBeatCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0;
    }
    return bgm->m_Stack.back().m_HalfBeat;
}

s32 GetBeatCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0;
    }
    return bgm->m_Stack.back().m_Beat;
}

s32 GetMeasureCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0;
    }
    return bgm->m_Stack.back().m_Measure;
}

f32 GetHalfBeatExCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    return bgm->m_Stack.back().m_HalfBeatEx;
}

f32 GetBeatExCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    return bgm->m_Stack.back().m_BeatEx;
}

f32 GetMeasureExCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    return bgm->m_Stack.back().m_MeasureEx;
}

s32 GetTimeCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 4;
    }
    return bgm->m_Stack.back().m_Time;
}

void EnableTrain() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    bgm->m_Stack.back().m_IsTrain = true;
}

void DisableTrain() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    bgm->m_Stack.back().m_IsTrain = false;
}

void PlayOrderCtrlBGM(const char* bgm_id, s32 no, s32 skip_time) {
    s_Instance->PlayCtrlBGM(bgm_id, false, no, skip_time);
}

void PlaySyncCtrlBGM(const char* bgm_id, s32 skip_time) {
    s_Instance->PlayCtrlBGM(bgm_id, true, 0, skip_time);
}

void Prepare(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer()) {
        return;
    }
    NameList list;
    list.Add(flag_name);
    s_Instance->Prepare(list, fade, dly, vol, skip_time, -1);
}

void Prepare(NameList list, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->Prepare(list, fade, dly, vol, skip_time, -1);
}

bool IsPrepared() {
    return s_Instance->IsPrepared();
}

void Play(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer() || flag_name == nullptr) {
        return;
    }
    NameList list;
    list.Add(flag_name);
    s_Instance->Play(list, fade, dly, vol, skip_time, 0);
}

void PlayOrResume(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer() || flag_name == nullptr) {
        return;
    }
    NameList list;
    list.Add(flag_name);
    s_Instance->Play(list, fade, dly, vol, skip_time, 1);
}

void Play(NameList list, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->Play(list, fade, dly, vol, skip_time, 0);
}

void PlayAdd(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->PlayAdd(ch, flag_name, fade, dly, vol, skip_time);
}

void PlaySync(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    if (IsActiveTimer()) {
        return;
    }
    NameList list;
    list.Add(flag_name);
    s_Instance->PlaySync(list, fade, dly, vol);
}

void PlayAddSync(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->PlayAddSync(ch, flag_name, fade, dly, vol, skip_time);
}

void Stop(f32 fade) {
    s_Instance->Stop(fade, false);
}

void Stop(s32 ch, f32 fade) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() != 0 && bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    if (ch == 0) {
        bgm->Stop(fade, false);
        return;
    }
    if (bgm->m_Stack.size() == 0) {
        return;
    }
    BGM::Channel& channel = bgm->m_Stack.back().GetChannel(ch);
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->Stop(Fade(fade), false);
    }
    channel.m_FlagName[0] = '\0';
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

void Pause(s32 ch, f32 fade) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    BGM::Entry& entry = bgm->m_Stack.back();
    Voice* voice = entry.GetChannel(ch).m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->Pause(fade, false);
    }
    entry.m_IsPaused = true;
}

void ResumePause(f32 fade) {
    s_Instance->ResumePause(fade);
}

void ResumePause(s32 ch, f32 fade) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    BGM::Entry& entry = bgm->m_Stack.back();
    entry.m_IsPaused = false;
    if (entry.m_IsPaused2) {
        return;
    }
    Voice* voice = entry.GetChannel(ch).m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->ResumePause(fade);
    }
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

void SetPan(s32 ch, f32 pan, f32 fade) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    Voice* voice = bgm->m_Stack.back().GetChannel(ch).m_Voice.Get<Voice>();
    if (voice != nullptr) {
        static_cast<Param*>(voice)->SetPan(pan, fade);
    }
}

void SetSurroundPan(f32 pan, f32 fade) {
    s_Instance->SetSurroundPan(pan, fade);
}

void SetSurroundPan(s32 ch, f32 pan, f32 fade) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    Voice* voice = bgm->m_Stack.back().GetChannel(ch).m_Voice.Get<Voice>();
    if (voice != nullptr) {
        static_cast<Param*>(voice)->SetSpan(pan, fade);
    }
}

void SetPitch(f32 pitch, f32 fade) {
    s_Instance->SetPitch(pitch, fade);
}

void SetPitch(s32 ch, f32 pitch, f32 fade) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    Voice* voice = bgm->m_Stack.back().GetChannel(ch).m_Voice.Get<Voice>();
    if (voice != nullptr) {
        static_cast<Param*>(voice)->SetPitch(pitch, Fade(fade));
    }
}

f32 GetPitch() {
    return s_Instance->GetPitch();
}

f32 GetPitch(s32 ch) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    Voice* voice = bgm->m_Stack.back().GetChannel(ch).m_Voice.Get<Voice>();
    if (voice == nullptr) {
        return 0.0f;
    }
    return static_cast<Param*>(voice)->GetPitch();
}

void SetLPF(f32 lpf, f32 fade) {
    s_Instance->SetLPF(lpf, fade);
}

void SetLPF(s32 ch, f32 lpf, f32 fade) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    BGM::Entry& entry = bgm->m_Stack.back();
    Voice* voice = entry.GetChannel(ch).m_Voice.Get<Voice>();
    if (voice != nullptr) {
        static_cast<Param*>(voice)->SetLpf(entry.GetChannel(ch).m_LpfBase + lpf, fade);
    }
}

void SetLPFEx(f32 lpf, f32 fade) {
    s_Instance->SetLPFEx(lpf, fade);
}

void Silent(f32 rate, f32 fade) {
    s_Instance->Silent(rate, fade);
}

f32 GetPlayTime() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    Voice* voice = bgm->m_Stack.back().m_Channels[0].m_Voice.Get<Voice>();
    if (voice == nullptr || !voice->IsActive()) {
        return 0.0f;
    }
    return voice->GetPlayTime(false);
}

f32 GetPlayTime(s32 ch) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    Voice* voice = bgm->m_Stack.back().GetChannel(ch).m_Voice.Get<Voice>();
    if (voice == nullptr || !voice->IsActive()) {
        return 0.0f;
    }
    return voice->GetPlayTime(false);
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
