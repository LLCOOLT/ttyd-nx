#include "snd/bgm.h"

#include <string.h>

#include "snd/voice.h"

namespace snd {

namespace {

BGM* s_Instance;

// Whether every voice of the entry is prepared.
inline bool IsEntryPrepared(BGM::Entry& entry) {
    for (s32 i = 0; i < BGM::CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr && !voice->IsPrepared()) {
            return false;
        }
    }
    return true;
}

// Starts every voice of the entry.
inline void StartEntry(BGM::Entry& entry) {
    for (s32 i = 0; i < BGM::CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->Start();
        }
    }
}

// Whether a voice of the entry plays.
inline bool IsEntryActive(BGM::Entry& entry) {
    for (s32 i = 0; i < BGM::CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            return true;
        }
    }
    return false;
}

// The play position of the voice in beats at `bpm` beats a minute; -1 before it plays.
inline f32 CalcBeatPos(Handle& handle, f32 bpm) {
    Voice* voice = handle.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        f32 time = voice->GetPlayTime(0) + 66.0f;
        if (time > 66.0f) {
            return time / (60000.0f / bpm);
        }
    }
    return -1.0f;
}

// The play time of the beat voice past its 66 ms lead into `time`; false while it does not play.
inline bool BeatTime(Handle& handle, f32* time) {
    Voice* voice = handle.Get<Voice>();
    if (voice == nullptr || !voice->IsActive()) {
        return false;
    }
    *time = voice->GetPlayTime(0) + 66.0f;
    return !(*time <= 66.0f);
}

inline s32 DivOrZero(s32 a, s32 b) { return b != 0 ? a / b : 0; }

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

// 0x7100073690
void BGM::SetVolumeEx(s32 ch, f32 vol, f32 fade) {
    if (m_Stack.size() == 0) {
        return;
    }
    // The entry under the top one (under the timer's music); its index is taken before the timer test.
    std::size_t under = m_Stack.size() - 2;
    if (m_Stack.back().m_IsTimer) {
        if (m_Stack.size() == 1) {
            return;
        }
        Entry& entry = m_Stack[under];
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

// 0x71000729f8
void BGM::Silent(f32 rate, f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->ApplySilent(rate, Fade(fade));
        }
    }
}

// 0x710007341c
void BGM::SetVolume(s32 ch, f32 vol, f32 fade) {
    if (m_Stack.size() == 0) {
        return;
    }
    // The entry under the top one (under the timer's music); its index is taken before the timer test.
    std::size_t under = m_Stack.size() - 2;
    if (m_Stack.back().m_IsTimer) {
        // Under the timer's music the volume only reaches music that is muted or paused.
        if (m_Stack.size() == 1) {
            return;
        }
        Entry& entry = m_Stack[under];
        if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
            Voice* voice = entry.GetChannel(ch).m_Voice.Get<Voice>();
            if (voice != nullptr) {
                voice->SetVolume(vol, Fade(fade));
            }
        }
        return;
    }
    Channel& channel = m_Stack.back().GetChannel(ch);
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->SetVolume(vol, Fade(fade));
    }
    channel.m_Volume = vol;
}

// 0x710007357c
void BGM::SetTrackVolume(s32 ch, f32 vol, f32 fade) {
    if (m_Stack.size() == 0) {
        return;
    }
    // The entry under the top one (under the timer's music); its index is taken before the timer test.
    std::size_t under = m_Stack.size() - 2;
    if (!m_Stack.back().m_IsTimer) {
        Channel& channel = m_Stack.back().GetChannel(ch);
        Voice* voice = channel.m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetVolumeEx(vol, fade);
        }
        channel.m_TrackVolume = vol;
        return;
    }
    if (m_Stack.size() == 1) {
        return;
    }
    Entry& entry = m_Stack[under];
    if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
        Voice* voice = entry.GetChannel(ch).m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetVolumeEx(vol, fade);
        }
    }
}

// 0x710007312c
void BGM::SetVolumeEx(f32 vol, f32 fade) {
    if (m_Stack.size() == 0) {
        return;
    }
    // The entry under the top one (under the timer's music); its index is taken before the timer test.
    std::size_t under = m_Stack.size() - 2;
    if (m_Stack.back().m_IsTimer) {
        if (m_Stack.size() == 1) {
            return;
        }
        Entry& entry = m_Stack[under];
        if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
            for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
                if (voice != nullptr) {
                    voice->SetVolumeExEx(vol, fade);
                }
            }
        }
        return;
    }
    Entry& top = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = top.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetVolumeExEx(vol, fade);
        }
    }
}

// 0x71000717e8
void BGM::PlayAdd(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (m_Stack.size() != 0) {
        Entry& entry = m_Stack.back();
        if (entry.m_IsTimer) {
            return;
        }
        if (ch != 0) {
            if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
                return;
            }
            Channel& channel = entry.GetChannel(ch);
            if (channel.m_Voice.GetPtr() != nullptr) {
                if (strcmp(channel.m_FlagName, flag_name) == 0) {
                    return;
                }
                StopChannel(ch, 500.0f);
            }
            PlayAddNew(ch, flag_name, fade, dly, vol, skip_time);
            return;
        }
    } else if (ch != 0) {
        return;
    }
    if (flag_name != nullptr) {
        bgm::NameList list;
        list.Add(flag_name);
        Play(list, fade, dly, vol, skip_time, 0);
    }
}

// 0x7100071a28
void BGM::PlayAddNew(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (m_Stack.size() == 0) {
        return;
    }
    Channel& channel = m_Stack.back().GetChannel(ch);
    strcpy(channel.m_FlagName, flag_name);
    channel.m_Voice = se::Play("BGM", flag_name, Fade(fade), dly, 1.0f, skip_time);
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->SetVolume(vol, Fade(0.0f));
        voice->SetFlags(1);
        channel.m_LpfBase = voice->GetLpf();
        channel.m_Volume = vol;
        channel.m_TrackVolume = 1.0f;
        channel.m_VolumeEx = 1.0f;
        OnPlay(voice, flag_name);
    }
}

// 0x7100071bac
void BGM::PlaySync(const bgm::NameList& list, f32 fade, f32 dly, f32 vol) {
    if (m_Stack.size() == 0) {
        return;
    }
    Entry& entry = m_Stack.back();
    if (entry.m_IsTimer || entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
        return;
    }
    for (u32 i = 0; i < list.m_Count; i++) {
        if (strcmp(entry.m_Channels[i].m_FlagName, list.m_Names[i]) != 0) {
            Voice* voice = entry.m_Channels[0].m_Voice.Get<Voice>();
            if (voice == nullptr) {
                return;
            }
            s32 time = static_cast<s32>(voice->GetPlayTime(0));
            Stop(fade, false);
            PlaySyncNew(list, time, fade, dly, vol);
            m_Stack.back().m_StartOnPrepared = true;
            return;
        }
    }
}

// 0x7100072100
void BGM::PlayAddSync(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (m_Stack.size() != 0) {
        Entry& entry = m_Stack.back();
        if (entry.m_IsTimer) {
            return;
        }
        if (ch != 0) {
            if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
                return;
            }
            Channel& channel = entry.GetChannel(ch);
            if (channel.m_Voice.GetPtr() != nullptr) {
                if (strcmp(channel.m_FlagName, flag_name) == 0) {
                    return;
                }
                StopChannel(ch, 500.0f);
            }
            PlayAddSyncNew(ch, flag_name, static_cast<s32>(GetPlayTime()), fade, dly, vol);
            return;
        }
    } else if (ch != 0) {
        return;
    }
    if (flag_name != nullptr) {
        bgm::NameList list;
        list.Add(flag_name);
        Play(list, fade, dly, vol, skip_time, 0);
    }
}

// 0x71000722bc
void BGM::PlayAddSyncNew(s32 ch, const char* flag_name, s32 skip_time, f32 fade, f32 dly, f32 vol) {
    Channel& channel = m_Stack.back().GetChannel(ch);
    strcpy(channel.m_FlagName, flag_name);
    channel.m_Voice = se::Play("BGM", flag_name, Fade(fade), dly, 1.0f, skip_time);
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->SetFlags(1);
        channel.m_LpfBase = voice->GetLpf();
        voice->SetVolume(vol, Fade(0.0f));
        channel.m_Volume = vol;
        channel.m_TrackVolume = 1.0f;
        channel.m_VolumeEx = 1.0f;
        OnPlay(voice, flag_name);
    }
}

// 0x710006ec60
BGM::BGM() : m_ChangeState(0), m_StopCount(0) {}

// 0x710006fbe0
s32 BGM::CalcBeat(Handle& voice, s32 bpm, s32 beats) {
    Voice* ptr = voice.Get<Voice>();
    if (ptr != nullptr && ptr->IsActive()) {
        f32 time = ptr->GetPlayTime(0) + 66.0f;
        if (time <= 66.0f) {
            return -1;
        }
        return static_cast<s32>(time / (60000.0f / static_cast<f32>(bpm))) % beats;
    }
    return -1;
}

// 0x710006fe4c
bool BGM::IsActiveTimer() {
    if (m_Stack.size() == 0) {
        return false;
    }
    return m_Stack.back().m_IsTimer;
}

// 0x7100070bc8
bool BGM::IsPrepared() {
    if (m_Stack.size() == 0) {
        return true;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr && !voice->IsPrepared()) {
            return false;
        }
    }
    return true;
}

// 0x7100070c90
bool BGM::Play(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer()) {
        return false;
    }
    if (flag_name == nullptr) {
        return false;
    }
    bgm::NameList list;
    list.Add(flag_name);
    return Play(list, fade, dly, vol, skip_time, 0);
}

// 0x710007193c
void BGM::StopChannel(s32 ch, f32 fade) {
    if (m_Stack.size() != 0) {
        Entry& entry = m_Stack.back();
        if (entry.m_IsTimer) {
            return;
        }
        if (ch != 0) {
            Channel& channel = entry.GetChannel(ch);
            Voice* voice = channel.m_Voice.Get<Voice>();
            if (voice != nullptr) {
                voice->Stop(Fade(fade), false);
            }
            channel.m_FlagName[0] = '\0';
            return;
        }
    } else if (ch != 0) {
        return;
    }
    // Channel 0 is the whole entry.
    Stop(fade, false);
}

// 0x710007224c
f32 BGM::GetPlayTime() {
    if (m_Stack.size() == 0) {
        return 0.0f;
    }
    Voice* voice = m_Stack.back().m_Channels[0].m_Voice.Get<Voice>();
    if (voice == nullptr || !voice->IsActive()) {
        return 0.0f;
    }
    return voice->GetPlayTime(0);
}

// 0x7100072b88
void BGM::SetMuteVolume(f32 vol, f32 fade) {
    if (m_Stack.size() == 0 || m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->ApplyMuteVolume(vol, fade);
        }
    }
}

// The music the non-timer functions work on: the top one, or the one under the timer's.
// 0x7100072c78
bool BGM::IsActive() {
    if (IsActiveTimer()) {
        if (m_Stack.size() == 1) {
            return false;
        }
        HandlePtr* voice = m_Stack[m_Stack.size() - 2].m_Channels[0].m_Voice.GetPtr();
        if (voice == nullptr) {
            return false;
        }
        return static_cast<Voice*>(voice)->IsActive();
    }
    if (m_Stack.size() == 0) {
        return false;
    }
    HandlePtr* voice = m_Stack.back().m_Channels[0].m_Voice.GetPtr();
    if (voice == nullptr) {
        return false;
    }
    return static_cast<Voice*>(voice)->IsActive();
}

// 0x7100072cd8
bool BGM::IsActive(s32 ch) {
    if (IsActiveTimer()) {
        if (m_Stack.size() == 1) {
            return false;
        }
        HandlePtr* voice = m_Stack[m_Stack.size() - 2].GetChannel(ch).m_Voice.GetPtr();
        if (voice == nullptr) {
            return false;
        }
        return static_cast<Voice*>(voice)->IsActive();
    }
    if (m_Stack.size() == 0) {
        return false;
    }
    HandlePtr* voice = m_Stack.back().GetChannel(ch).m_Voice.GetPtr();
    if (voice == nullptr) {
        return false;
    }
    return static_cast<Voice*>(voice)->IsActive();
}

// 0x7100073ebc
bool BGM::IsPlaying() {
    if (m_Stack.size() == 0) {
        return false;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive() && !voice->IsMuted() && !voice->IsPaused()) {
            return true;
        }
    }
    return false;
}

// 0x71000740ec
f32 BGM::GetStopTime() {
    if (!IsPlaying() || m_Stack.size() == 0) {
        return 0.0f;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive() && !voice->IsMuted() && !voice->IsPaused()) {
            return voice->GetStopTime();
        }
    }
    return 0.0f;
}

// 0x710007433c
const char* BGM::GetCurrentBGM() {
    if (m_Stack.size() == 0) {
        return nullptr;
    }
    Channel& channel = m_Stack.back().m_Channels[0];
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice == nullptr) {
        return nullptr;
    }
    return voice->IsActive() ? channel.m_FlagName : nullptr;
}

// 0x7100075610
void BGM::SetVolumeExTimer(f32 vol, f32 fade) {
    if (m_Stack.size() == 0 || !m_Stack.back().m_IsTimer) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetVolumeEx(vol, fade);
        }
    }
}

// 0x71000757c0
void BGM::UpdateTrain(Entry& entry) {}

// 0x71000767c8
void BGM::OnPrepare(Voice* voice, const char* flag_name) {}

// 0x71000767cc
void BGM::OnPlay(Voice* voice, const char* flag_name) {}

// 0x710006ee24
void BGM::Update() {
    UpdateCtrlBGM();
    if (m_Stack.size() == 0) {
        return;
    }
    Entry& entry = m_Stack.back();
    // The voice the beat is taken from.
    Handle* handle = &entry.m_Channels[0].m_Voice;
    // FAKE: branch weight (0.70 to 0.73 work): sync 0's block is then too cold for block placement to
    // copy the return block in after it, so the last value's store falls into the epilogue as in main.
    if (__builtin_expect_with_probability(entry.m_IsBeat, true, 0.72)) {
        if (entry.m_CtrlData == nullptr) {
            return;
        }
        if (!handle->isValid()) {
            return;
        }
    } else {
        if (entry.m_CtrlData == nullptr) {
            return;
        }
        if (entry.m_Sync == 0) {
            handle = &entry.GetChannel(entry.m_CtrlNo).m_Voice;
            bool valid;
            // FAKE: nomerge keeps this test out of the post-RA tail merge with the beat test and the last
            // loop step (main keeps all three apart).
            [[clang::nomerge]] valid = handle->isValid();
            if (!valid) {
                return;
            }
        } else if (entry.m_Sync == 1) {
            // The first voice that plays.
            handle = nullptr;
            for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                if (entry.m_Channels[i].m_Voice.isValid()) {
                    handle = &entry.m_Channels[i].m_Voice;
                    break;
                }
            }
            if (handle == nullptr) {
                return;
            }
        } else {
            return;
        }
    }

    // Each value reads the tempo and the voice again.
    f32 time;
    {
        s32 bpm = entry.m_CtrlData->m_Bpm;
        s32 beats = entry.m_CtrlData->m_Beats;
        entry.m_Measure = BeatTime(*handle, &time) ? static_cast<s32>(time / (60000.0f / bpm)) / beats : -1;
    }
    {
        s32 bpm = entry.m_CtrlData->m_Bpm;
        s32 beats = entry.m_CtrlData->m_Beats;
        entry.m_Beat = BeatTime(*handle, &time) ? static_cast<s32>(time / (60000.0f / bpm)) % beats : -1;
    }
    {
        s32 bpm = entry.m_CtrlData->m_Bpm;
        s32 beats = entry.m_CtrlData->m_Beats;
        entry.m_HalfBeat =
            BeatTime(*handle, &time)
                ? static_cast<s32>(time / (60000.0f / (static_cast<f32>(bpm) + static_cast<f32>(bpm)))) % (beats * 2)
                : -1;
    }
    {
        s32 bpm = entry.m_CtrlData->m_Bpm;
        s32 beats = entry.m_CtrlData->m_Beats;
        entry.m_MeasureEx = BeatTime(*handle, &time) ? time / (60000.0f / bpm) / static_cast<f32>(beats) : -1.0f;
    }
    {
        s32 bpm = entry.m_CtrlData->m_Bpm;
        s32 beats = entry.m_CtrlData->m_Beats;
        f32 pos;
        if (BeatTime(*handle, &time)) {
            pos = time / (60000.0f / bpm);
            pos -= static_cast<f32>(static_cast<s32>(pos) / beats * beats);
        } else {
            pos = -1.0f;
        }
        entry.m_BeatEx = pos;
    }
    {
        s32 bpm = entry.m_CtrlData->m_Bpm;
        s32 beats = entry.m_CtrlData->m_Beats;
        f32 pos;
        if (BeatTime(*handle, &time)) {
            pos = time / (60000.0f / (static_cast<f32>(bpm) + static_cast<f32>(bpm)));
            pos -= static_cast<f32>(static_cast<s32>(pos) / (beats * 2) * (beats * 2));
        } else {
            pos = -1.0f;
        }
        entry.m_HalfBeatEx = pos;
    }
}

// 0x710006f280
void BGM::UpdateCtrlBGM() {
    // TODO: GetListenerPos reads no argument (the call passes `this` in x0 untouched); snd.h
    // declares it with a Handle.
    Handle none;
    if (GetListenerPos(none).y <= -100000.0f) {
        return;
    }
    if (m_Stack.size() == 0) {
        return;
    }
    // Start the music that waits for its voices to load.
    for (Entry& waiting : m_Stack) {
        if (!waiting.m_StartOnPrepared) {
            continue;
        }
        bool prepared = true;
        for (s32 i = 0; i < CHANNEL_COUNT; i++) {
            Voice* voice = waiting.m_Channels[i].m_Voice.Get<Voice>();
            if (voice != nullptr && !voice->IsPrepared()) {
                prepared = false;
                break;
            }
        }
        if (!prepared) {
            continue;
        }
        waiting.m_StartOnPrepared = false;
        for (s32 i = 0; i < CHANNEL_COUNT; i++) {
            Voice* voice = waiting.m_Channels[i].m_Voice.Get<Voice>();
            if (voice != nullptr) {
                voice->Start();
            }
        }
    }

    Entry& entry = m_Stack.back();
    const data::CtrlBgmData* ctrl = entry.m_CtrlData;
    if (ctrl == nullptr || entry.m_IsBeat) {
        // Drop the music that has ended; the timer's music resumes what it paused.
        while (m_Stack.size() != 0 && !m_Stack.back().m_Keep) {
            Entry& top = m_Stack.back();
            bool active = false;
            for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                Voice* voice = top.m_Channels[i].m_Voice.Get<Voice>();
                if (voice != nullptr && voice->IsActive()) {
                    active = true;
                    break;
                }
            }
            if (active) {
                break;
            }
            bool timer = top.m_IsTimer;
            m_Stack.pop_back();
            if (timer) {
                ResumePause(1000.0f);
            }
        }
    } else if (m_ChangeState == 4) {
        // Bridging: count the beats down, fade the old part out and start the new one.
        s32 cur = entry.m_CtrlNo;
        Handle& next = entry.GetChannel(entry.m_NextCtrlNo).m_Voice;
        if (!next.isValid()) {
            Stop(0.0f, false);
            return;
        }
        Handle& current = entry.GetChannel(cur).m_Voice;
        if (!entry.m_NoBridge) {
            s32 beat = CalcBeat(current, entry.m_CtrlData->m_Bpm, entry.m_CtrlData->m_Beats);
            if (beat >= 0) {
                if (entry.m_Beat == beat) {
                    goto end;
                }
                if (--entry.m_FadeOutWait == 0) {
                    current.Get<Voice>()->SetVolume(
                        0.0f, Fade(static_cast<f32>(entry.m_CtrlData->m_FadeTimes[cur])));
                }
                s32 wait = entry.m_ChangeWait--;
                if (wait - 1 != 0 && wait > 0) {
                    goto end;
                }
            }
        }
        current.Get<Voice>()->SetVolume(0.0f, Fade(static_cast<f32>(entry.m_CtrlData->m_FadeTimes[cur])));
        next.Get<Voice>()->Start();
        next.Get<Voice>()->SetVolume(1.0f, Fade(0.0f));
        entry.m_CtrlNo = entry.m_NextCtrlNo;
        m_ChangeState = 2;
    } else if (m_ChangeState == 3) {
        // ChangeCtrlBGM asked for another part: wait for the part's change timing (at most 600
        // frames), then start the bridge.
        Handle& current = entry.GetChannel(entry.m_CtrlNo).m_Voice;
        s32 beat = CalcBeat(current, ctrl->m_Bpm, ctrl->m_Beats);
        if (beat >= 0) {
            entry.m_ChangeTime += 1.0f;
            if (entry.m_ChangeTime < 600.0f) {
                switch (entry.m_CtrlData->m_ChangeTimings[entry.m_CtrlNo]) {
                case 0:
                    if (entry.m_Beat != 3 || beat == 3) {
                        return;
                    }
                    break;
                case 2:
                    if ((entry.m_Beat | 2) != 3 || entry.m_Beat == beat) {
                        return;
                    }
                    break;
                case 1:
                    if (entry.m_Beat == beat) {
                        return;
                    }
                    break;
                }
            }
        }
        if (!entry.m_NoBridge) {
            s32 cur = entry.m_CtrlNo;
            Handle bridge;
            const char* name = entry.m_CtrlData->m_BridgeNames[cur];
            if (name != nullptr) {
                bridge = se::Play("BGM_Bridge", name, Fade(0.0f), 0.0f, 1.0f);
            }
            if (bridge.isValid()) {
                bridge.Get<Voice>()->SetFlags(1);
            }
            entry.m_FadeOutWait = entry.m_CtrlData->m_FadeOutBeats[cur];
            entry.m_ChangeWait = entry.m_CtrlData->m_ChangeBeats[cur];
            if (entry.m_FadeOutWait == 0) {
                current.Get<Voice>()->SetVolume(
                    0.0f, Fade(static_cast<f32>(entry.m_CtrlData->m_FadeTimes[cur])));
            }
        }
        m_ChangeState = 4;
    } else if (m_ChangeState == 1) {
        // PlayCtrlBGM's music: start it once loaded, only the first part unless in sync.
        for (s32 i = 0; i < CHANNEL_COUNT; i++) {
            Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
            if (voice != nullptr && !voice->IsPrepared()) {
                goto end;
            }
        }
        if (entry.m_Sync == 0) {
            Voice* voice = entry.GetChannel(entry.m_CtrlNo).m_Voice.Get<Voice>();
            if (voice != nullptr) {
                voice->Start();
                voice->SetVolume(1.0f, Fade(0.0f));
            }
        } else if (entry.m_Sync == 1) {
            for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
                if (voice != nullptr) {
                    voice->Start();
                }
            }
        }
        entry.m_StartOnPrepared = false;
        m_ChangeState = 2;
    }

end:
    if (!entry.m_Keep) {
        for (s32 i = 0; i < CHANNEL_COUNT; i++) {
            Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
            if (voice != nullptr) {
                entry.m_Channels[i].m_PlayTime = voice->GetPlayTime(0);
            }
        }
    }
    if (entry.m_IsTrain) {
        UpdateTrain(entry);
    }
}

// 0x710006fc94
void BGM::PlayCtrlBGM(const char* id, s32 sync, s32 no, s32 skip_time) {
    if (m_Stack.size() != 0 && m_Stack.back().m_IsTimer) {
        return;
    }
    const data::CtrlBgmData* ctrl = data::GetCtrlBgmData(id);
    if (ctrl == nullptr) {
        return;
    }
    // Only over no music, or music that is muted or paused.
    if (m_Stack.size() != 0) {
        Entry& top = m_Stack.back();
        if (!top.m_IsMutedForFF && !top.m_IsMuted && !top.m_IsPaused && !top.m_IsPaused2) {
            return;
        }
    }
    bgm::NameList list;
    list.Add(ctrl->m_Names[0]);
    for (s32 i = 1; i < CHANNEL_COUNT; i++) {
        if (ctrl->m_Names[i] != nullptr) {
            list.Add(ctrl->m_Names[i]);
        }
    }
    Prepare(list, 0.0f, 0.0f, 1.0f, skip_time, no);
    Entry& entry = m_Stack.back();
    entry.m_CtrlData = ctrl;
    entry.m_CtrlNo = no;
    entry.m_NextCtrlNo = no;
    entry.m_Sync = sync;
    entry.m_Time = ctrl->m_Beats;
    m_ChangeState = 1;
}

// `no` is the ctrl part that gets `skip_time` (all of them when negative).
// 0x710006fe70
void BGM::Prepare(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 no) {
    if (m_Stack.size() == 0) {
        PrepareNew(list, fade, dly, vol, skip_time, no);
        return;
    }
    Entry& entry = m_Stack.back();
    if (entry.m_IsTimer) {
        return;
    }
    if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
        // The music under the mute stays; other music goes over it.
        for (u32 i = 0; i < list.m_Count; i++) {
            if (strcmp(entry.m_Channels[i].m_FlagName, list.m_Names[i]) != 0) {
                PrepareNew(list, fade, dly, vol, skip_time, no);
                return;
            }
        }
        return;
    }
    // The same first name replaces the other channels; another one replaces the music.
    bool same_first = false;
    for (u32 i = 0; i < list.m_Count; i++) {
        if (strcmp(entry.m_Channels[i].m_FlagName, list.m_Names[i]) != 0) {
            if (same_first) {
                PrepareReplace(list, fade, dly, vol, skip_time, -1);
                return;
            }
            Stop(500.0f, false);
            PrepareNew(list, fade, dly, vol, skip_time, no);
            return;
        }
        if (i == 0) {
            same_first = true;
        }
    }
    for (u32 i = list.m_Count; i < CHANNEL_COUNT; i++) {
        Channel& channel = entry.m_Channels[i];
        Voice* voice = channel.m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->Stop(Fade(500), false);
        }
        channel.m_FlagName[0] = '\0';
    }
}

// 0x71000700a4
void BGM::PrepareNew(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 no) {
    Entry entry;
    for (u32 i = 0; i < list.m_Count; i++) {
        Channel& channel = entry.m_Channels[i];
        const char* name = list.m_Names[i];
        strcpy(channel.m_FlagName, name);
        if (no < 0 || static_cast<s32>(i) == no) {
            channel.m_Voice = se::Prepare("BGM", name, Fade(fade), dly, 1.0f, skip_time);
        } else {
            channel.m_Voice = se::Prepare("BGM", name, Fade(fade), dly, 1.0f, 0);
        }
        Voice* voice = channel.m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetFlags(1);
            channel.m_LpfBase = voice->GetLpf();
            if (i == 0) {
                // Only the first channel is heard at first.
                voice->SetVolume(vol, Fade(0.0f));
                channel.m_Volume = vol;
            } else {
                voice->SetVolume(0.0f, Fade(0.0f));
                channel.m_Volume = 0.0f;
            }
            channel.m_TrackVolume = 1.0f;
            channel.m_VolumeEx = 1.0f;
            OnPrepare(voice, list.m_Names[i]);
        }
    }
    m_Stack.push_back(entry);
}


// 0x710007058c
void BGM::PrepareReplace(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 no) {
    if (list.m_Count == 0) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (u32 i = 0; i < list.m_Count; i++) {
        Channel& channel = entry.m_Channels[i];
        if (strcmp(channel.m_FlagName, list.m_Names[i]) == 0) {
            continue;
        }
        Voice* old = channel.m_Voice.Get<Voice>();
        if (old != nullptr) {
            old->Stop(Fade(500), false);
        }
        strcpy(channel.m_FlagName, list.m_Names[i]);
        if (no < 0 || static_cast<s32>(i) == no) {
            channel.m_Voice = se::Prepare("BGM", list.m_Names[i], Fade(fade), dly, 1.0f, skip_time);
        } else {
            channel.m_Voice = se::Prepare("BGM", list.m_Names[i], Fade(fade), dly, 1.0f, 0);
        }
        Voice* voice = channel.m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetFlags(1);
            channel.m_LpfBase = voice->GetLpf();
            if (i == 0) {
                voice->SetVolume(vol, Fade(0.0f));
                channel.m_Volume = vol;
            } else {
                voice->SetVolume(0.0f, Fade(0.0f));
                channel.m_Volume = 0.0f;
            }
            channel.m_TrackVolume = 1.0f;
            channel.m_VolumeEx = 1.0f;
            OnPrepare(voice, list.m_Names[i]);
        }
    }
}

// 0x7100070d14
bool BGM::Play(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 resume) {
    if (m_Stack.size() == 0) {
        PrepareNew(list, fade, dly, vol, skip_time, -1);
    } else {
        Entry& entry = m_Stack.back();
        if (entry.m_IsTimer) {
            return false;
        }
        // FAKE: see docs/FAKES.md (BGM::Play).
        if (__builtin_expect_with_probability(entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused ||
                                                  entry.m_IsPaused2,
                                              0, 0.6)) {
            if (!resume) {
                // Other music goes over the muted one.
                u32 i;
                for (i = 0; i != list.m_Count; i++) {
                    if (strcmp(entry.m_Channels[i].m_FlagName, list.m_Names[i]) != 0) {
                        break;
                    }
                }
                if (i == list.m_Count) {
                    return true;
                }
                PrepareNew(list, fade, dly, vol, skip_time, -1);
            } else {
                if (entry.m_IsMutedForFF) {
                    ResumeMuteForFF(2000.0f);
                }
                if (entry.m_IsMuted) {
                    ResumeMute(2000.0f);
                }
                // The second pause flag is read before the first is resumed (ResumePause leaves it).
                bool paused2 = entry.m_IsPaused2;
                if (entry.m_IsPaused) {
                    ResumePause(2000.0f);
                }
                if (paused2) {
                    ResumePause2(2000.0f);
                }
            }
        } else {
            // The same first name replaces the other channels; another one replaces the music.
            bool same_first = false;
            for (u32 i = 0; i < list.m_Count; i++) {
                if (strcmp(entry.m_Channels[i].m_FlagName, list.m_Names[i]) != 0) {
                    if (same_first) {
                        PrepareReplace(list, fade, dly, vol, skip_time, -1);
                    } else {
                        Stop(500.0f, false);
                        PrepareNew(list, fade, dly, vol, skip_time, -1);
                    }
                    m_Stack.back().m_StartOnPrepared = true;
                    return false;
                }
                same_first = true;
            }
            for (u32 i = list.m_Count; i < CHANNEL_COUNT; i++) {
                Channel& channel = entry.m_Channels[i];
                Voice* voice = channel.m_Voice.Get<Voice>();
                if (voice != nullptr) {
                    voice->Stop(Fade(500), false);
                }
                channel.m_FlagName[0] = '\0';
            }
            return true;
        }
    }
    m_Stack.back().m_StartOnPrepared = true;
    return false;
}

// 0x7100070fd4
void BGM::PrepareBeat(const char* id, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer()) {
        return;
    }
    if (id == nullptr) {
        return;
    }
    const data::CtrlBgmData* ctrl = data::GetCtrlBgmData(id);
    if (ctrl == nullptr) {
        return;
    }
    union RawList {
        RawList() {}
        bgm::NameList list;
    } u;
    if (m_Stack.size() != 0) {
        Entry& top = m_Stack.back();
        if (top.m_IsMutedForFF || top.m_IsMuted || top.m_IsPaused || top.m_IsPaused2) {
            const char* name = ctrl->m_Names[0];
            if (strcmp(top.m_Channels[0].m_FlagName, name) == 0) {
                return;
            }
            {
                __builtin_memset(&u.list.m_Names[2], 0, 40);
                u.list.m_Names[0] = name;
            }
            goto prepare;
        }
        if (strcmp(top.m_Channels[0].m_FlagName, ctrl->m_Names[0]) == 0) {
            return;
        }
        Stop(500.0f, false);
    }
    {
        u64* p = reinterpret_cast<u64*>(&u.list);
        p[2] = 0;
        p[3] = 0;
        p[6] = 0;
        p[0] = reinterpret_cast<u64>(ctrl->m_Names[0]);
        p[4] = 0;
        p[5] = 0;
    }
prepare:
    u.list.m_Names[1] = nullptr;
    u.list.m_Count = 1;
    PrepareNew(u.list, fade, dly, vol, skip_time, -1);
    Entry& entry = m_Stack.back();
    register u8 isBeat asm("w9") = 1;
    asm("" : "+r"(isBeat));
    *reinterpret_cast<u8*>(&entry.m_IsBeat) = isBeat;
    entry.m_CtrlData = ctrl;
    entry.m_Time = ctrl->m_Beats;
}

// 0x710007112c
void BGM::PlayBeat(const char* id, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer()) {
        return;
    }
    if (id == nullptr) {
        return;
    }
    const data::CtrlBgmData* ctrl = data::GetCtrlBgmData(id);
    if (ctrl == nullptr) {
        return;
    }
    union RawList {
        RawList() {}
        bgm::NameList list;
    } u;
    if (m_Stack.size() != 0) {
        Entry& top = m_Stack.back();
        if (top.m_IsMutedForFF || top.m_IsMuted || top.m_IsPaused || top.m_IsPaused2) {
            const char* name = ctrl->m_Names[0];
            if (strcmp(top.m_Channels[0].m_FlagName, name) == 0) {
                return;
            }
            {
                __builtin_memset(&u.list.m_Names[2], 0, 40);
                u.list.m_Names[0] = name;
            }
            goto prepare;
        }
        if (strcmp(top.m_Channels[0].m_FlagName, ctrl->m_Names[0]) == 0) {
            return;
        }
        Stop(500.0f, false);
    }
    {
        u64* p = reinterpret_cast<u64*>(&u.list);
        p[2] = 0;
        p[3] = 0;
        p[6] = 0;
        p[0] = reinterpret_cast<u64>(ctrl->m_Names[0]);
        p[4] = 0;
        p[5] = 0;
    }
prepare:
    u.list.m_Names[1] = nullptr;
    u.list.m_Count = 1;
    PrepareNew(u.list, fade, dly, vol, skip_time, -1);
    Entry& entry = m_Stack.back();
    register u8 isBeat asm("w9") = 1;
    asm("" : "+r"(isBeat));
    *reinterpret_cast<u8*>(&entry.m_StartOnPrepared) = isBeat;
    *reinterpret_cast<u8*>(&entry.m_IsBeat) = isBeat;
    entry.m_CtrlData = ctrl;
    entry.m_Time = ctrl->m_Beats;
}

// 0x7100071cd0
void BGM::PlaySyncNew(const bgm::NameList& list, s32 skip_time, f32 fade, f32 dly, f32 vol) {
    Entry entry;
    for (u32 i = 0; i < list.m_Count; i++) {
        Channel& channel = entry.m_Channels[i];
        const char* name = list.m_Names[i];
        strcpy(channel.m_FlagName, name);
        channel.m_Voice = se::Play("BGM", name, Fade(fade), dly, 1.0f, skip_time);
        Voice* voice = channel.m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetFlags(1);
            channel.m_LpfBase = voice->GetLpf();
            if (i == 0) {
                // Only the first channel is heard at first.
                voice->SetVolume(vol, Fade(0.0f));
                channel.m_Volume = vol;
            } else {
                voice->SetVolume(0.0f, Fade(0.0f));
                channel.m_Volume = 0.0f;
            }
            channel.m_TrackVolume = 1.0f;
            channel.m_VolumeEx = 1.0f;
            OnPlay(voice, list.m_Names[i]);
        }
    }
    m_Stack.push_back(entry);
}

// 0x7100072d48
void BGM::SetVolume(f32 vol, f32 fade) {
    if (m_Stack.size() == 0) {
        return;
    }
    // The entry under the top one (under the timer's music); its index is taken before the timer test.
    std::size_t under = m_Stack.size() - 2;
    Entry& top = m_Stack.back();
    if (top.m_IsTimer) {
        // Under the timer's music the volume only reaches music that is muted or paused.
        if (m_Stack.size() == 1) {
            return;
        }
        Entry& entry = m_Stack[under];
        if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
            for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
                if (voice != nullptr) {
                    voice->SetVolume(vol, Fade(fade));
                }
            }
        }
        return;
    }
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Channel& channel = top.m_Channels[i];
        Voice* voice = channel.m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetVolume(vol, Fade(fade));
        }
        channel.m_Volume = vol;
    }
}

// Kills every piece of music but the top one.
// 0x71000743a4
void BGM::CleanStack() {
    if (m_Stack.size() < 2) {
        return;
    }
    Entry top = m_Stack.back();
    m_Stack.pop_back();
    while (m_Stack.size() != 0) {
        Entry entry = m_Stack.back();
        for (s32 i = 0; i < CHANNEL_COUNT; i++) {
            Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
            if (voice != nullptr) {
                voice->Kill();
            }
        }
        m_Stack.pop_back();
    }
    m_Stack.push_back(top);
}

// 0x7100074fbc
void BGM::PlayTimer(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    Entry entry = {};
    Channel& channel = entry.m_Channels[0];
    strcpy(channel.m_FlagName, flag_name);
    channel.m_Voice = se::Play("BGM", flag_name, Fade(fade), dly, 1.0f, skip_time);
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->SetVolume(vol, Fade(0.0f));
        voice->SetFlags(1);
        channel.m_LpfBase = voice->GetLpf();
        channel.m_Volume = vol;
        channel.m_TrackVolume = 1.0f;
        channel.m_VolumeEx = 1.0f;
        OnPlay(voice, flag_name);
    }
    m_Stack.push_back(entry);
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

BGM* Create() {
    s_Instance = new BGM;
    return s_Instance;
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

// 0x7100075dc0
bool IsActive() {
    BGM* bgm = s_Instance;
    if (bgm->IsActiveTimer()) {
        if (bgm->m_Stack.size() == 1) {
            return false;
        }
        HandlePtr* voice = bgm->m_Stack[bgm->m_Stack.size() - 2].m_Channels[0].m_Voice.GetPtr();
        if (voice == nullptr) {
            return false;
        }
        return static_cast<Voice*>(voice)->IsActive();
    }
    if (bgm->m_Stack.size() == 0) {
        return false;
    }
    HandlePtr* voice = bgm->m_Stack.back().m_Channels[0].m_Voice.GetPtr();
    if (voice == nullptr) {
        return false;
    }
    return static_cast<Voice*>(voice)->IsActive();
}

// 0x7100075e30
bool IsActive(s32 ch) {
    BGM* bgm = s_Instance;
    if (bgm->IsActiveTimer()) {
        if (bgm->m_Stack.size() == 1) {
            return false;
        }
        HandlePtr* voice = bgm->m_Stack[bgm->m_Stack.size() - 2].GetChannel(ch).m_Voice.GetPtr();
        if (voice == nullptr) {
            return false;
        }
        return static_cast<Voice*>(voice)->IsActive();
    }
    if (bgm->m_Stack.size() == 0) {
        return false;
    }
    HandlePtr* voice = bgm->m_Stack.back().GetChannel(ch).m_Voice.GetPtr();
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
    return voice->GetPlayTime(0);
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
    return voice->GetPlayTime(0);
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

// 0x7100075eb0
bool IsPaused() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return false;
    }
    return bgm->m_Stack.back().m_IsPaused;
}

// 0x7100076280
void Silent(s32 ch, f32 rate, f32 fade) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    Voice* voice = bgm->m_Stack.back().GetChannel(ch).m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->ApplySilent(rate, Fade(fade));
    }
}

// 0x7100076320
void SetMuteVolume(f32 vol, f32 fade) {
    s_Instance->SetMuteVolume(vol, fade);
}

// 0x7100076430
void PlayTimer(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() != 0) {
        BGM::Entry& entry = bgm->m_Stack.back();
        if (entry.m_IsTimer) {
            return;
        }
        if (!entry.m_IsMutedForFF && !entry.m_IsMuted && !entry.m_IsPaused) {
            if (strcmp(entry.m_Channels[0].m_FlagName, flag_name) == 0) {
                return;
            }
            bgm->Stop(0.0f, false);
        }
    }
    bgm->PlayTimer(flag_name, fade, 0.0f, 1.0f, 0);
    bgm->m_Stack.back().m_IsTimer = true;
}

// 0x7100076540
void SetVolumeExTimer(f32 vol, f32 fade) {
    s_Instance->SetVolumeExTimer(vol, fade);
}

// 0x71000765b0
const char* GetCurrentBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return nullptr;
    }
    BGM::Channel& channel = bgm->m_Stack.back().m_Channels[0];
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice == nullptr) {
        return nullptr;
    }
    return voice->IsActive() ? channel.m_FlagName : nullptr;
}

}  // namespace bgm

}  // namespace snd
