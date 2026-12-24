#include "snd/bgm.h"

#include <string.h>

#include "snd/voice.h"

namespace snd {

namespace {

BGM* s_Instance;

/** Whether every voice of the entry is prepared. */
inline bool IsEntryPrepared(BGM::Entry& entry) {
    for (s32 i = 0; i < BGM::CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr && !voice->IsPrepared()) {
            return false;
        }
    }
    return true;
}

/** Starts the channel's voice, if it has one. */
inline void StartChannel(BGM::Channel& channel) {
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->Start();
    }
}

/** The play time of the beat voice past its 66 ms lead into `time`; false while it does not play. */
inline bool BeatTime(Handle& handle, f32* time) {
    Voice* voice = handle.Get<Voice>();
    if (voice == nullptr || !voice->IsActive()) {
        return false;
    }
    *time = voice->GetPlayTime(0) + 66.0f;
    return !(*time <= 66.0f);
}

}  // namespace

/** Stops all music at once. */
BGM::~BGM() {
    Clear(0.0f);
}

/** Stops and removes every piece of music on the stack. */
void BGM::Clear(f32 fade) {
    while (m_Stack.size() != 0) {
        Stop(fade, true);
    }
}

/**
 * Mutes the music over `fade` milliseconds; it plays on unheard. Like most functions here it leaves the timer's
 * music alone.
 */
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

/** The mute a fanfare puts on the music while it plays. */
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

/** Pauses the music over `fade` milliseconds. */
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

/** A second pause besides Pause: the music goes on only when both have been taken back. */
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

/** Takes Mute back. The music stays silent while a fanfare still mutes it. */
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

/** Takes a fanfare's mute back. The music stays silent while Mute still holds. */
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

/** Takes Pause back. The music stays paused while Pause2 still holds. */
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

/** Takes Pause2 back. The music stays paused while Pause still holds. */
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

/** The volume of the top music's first track that has a voice, 0 without music. */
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

/** The pitch of the top music's first track that has a voice, 0 without music. */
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

/** Moves the music between left and right. */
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

/** Moves the music between front and rear. */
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

/** Sets the music's low-pass filter, on top of each track's own setting. */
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

/** Sets the second low-pass setting, which is added to the first. */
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

/** Changes the music's pitch over `fade` milliseconds. */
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

/** Sets the volume of the timer's music while it plays. */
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

/** The volume of the timer's music, 0 while none plays. */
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

/**
 * Stops the top music over `fade` milliseconds and removes it from the stack; without
 * `force` the timer's music stays.
 */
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

/** Stops the timer's music and removes it, which leaves the music under it on top. */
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

/**
 * Sets the extra volume of track `ch`. Under the timer's music this reaches only music that is
 * muted or paused.
 */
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

/** Turns the music down to `rate` of its volume, for example while a fanfare plays. */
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

/** Sets the volume of track `ch`. */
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

/**
 * Sets the second volume of track `ch`. The music under the timer's takes it only
 * while it is muted or paused.
 */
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

/** Sets the extra volume of every track. */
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

/**
 * Adds the music `flag_name` as track `ch` to what is playing, replacing what the track played.
 * Track 0 starts it as new music instead. Nothing happens while the music is muted or paused.
 */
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

/** Starts an added track `ch`, as part of PlayAdd. */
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
        voice->SetFlags(VOICE_FLAG_MUSIC);
        channel.m_LpfBase = voice->GetLpf();
        channel.m_Volume = vol;
        channel.m_TrackVolume = 1.0f;
        channel.m_VolumeEx = 1.0f;
        OnPlay(voice, flag_name);
    }
}

/** Plays the list in time with the music playing. */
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

/** Adds the music `flag_name` as track `ch`, starting at the time the music has reached. */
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

/** Plays an added track on channel `ch`, `skip_time` into it. */
void BGM::PlayAddSyncNew(s32 ch, const char* flag_name, s32 skip_time, f32 fade, f32 dly, f32 vol) {
    Channel& channel = m_Stack.back().GetChannel(ch);
    strcpy(channel.m_FlagName, flag_name);
    channel.m_Voice = se::Play("BGM", flag_name, Fade(fade), dly, 1.0f, skip_time);
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->SetFlags(VOICE_FLAG_MUSIC);
        channel.m_LpfBase = voice->GetLpf();
        voice->SetVolume(vol, Fade(0.0f));
        channel.m_Volume = vol;
        channel.m_TrackVolume = 1.0f;
        channel.m_VolumeEx = 1.0f;
        OnPlay(voice, flag_name);
    }
}

/** No music yet. */
BGM::BGM() : m_ChangeState(CHANGE_NONE), m_StopCount(0) {}

/**
 * The beat of the voice's play position at `bpm` beats a minute, within `beats` (-1 before it
 * plays).
 */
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

/** Whether the top of the stack is the timer's music. */
bool BGM::IsActiveTimer() {
    if (m_Stack.size() == 0) {
        return false;
    }
    return m_Stack.back().m_IsTimer;
}

/** Whether every track of the top music has loaded far enough to start. True without music. */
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

/** Plays the music `flag_name` unless the timer's music plays; false if it did not start. */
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

/** Stops one channel of the top music; channel 0 stops it all. */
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

/** How many milliseconds the first track of the top music has played, 0 without music. */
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

/** Sets the volume stage that muting otherwise moves to 0. */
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

/** Whether music plays. While the timer's music plays, it looks at the music below. */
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

/**
 * Whether track `ch` of the music plays. While the timer's music plays, it looks at the music
 * below.
 */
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

/** Whether a track of the top music plays, neither muted nor paused. */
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

/** How loud the back end plays the top music now, 0 when none is heard. */
f32 BGM::GetCurrentVolume() {
    if (!IsPlaying() || m_Stack.size() == 0) {
        return 0.0f;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive() && !voice->IsMuted() && !voice->IsPaused()) {
            return voice->GetCurrentVolume();
        }
    }
    return 0.0f;
}

/** The flag name of the top music while it plays. */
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

/** Sets the extra volume of the timer's music. */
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

/**
 * Called every frame for the top music while the train's music is on. Does nothing here;
 * snd::CustomBGM overrides it.
 */
void BGM::UpdateTrain(Entry& entry) {}

/**
 * Called with each voice the music prepares and its flag name. Does nothing here; snd::CustomBGM
 * overrides it.
 */
void BGM::OnPrepare(Voice* voice, const char* flag_name) {}

/**
 * Called with each voice the music starts and its flag name. Does nothing here; snd::CustomBGM
 * overrides it.
 */
void BGM::OnPlay(Voice* voice, const char* flag_name) {}

/**
 * The work of a frame: starts music that has loaded, drops music that has ended and counts the
 * beats of beat music.
 */
void BGM::Update() {
    UpdateCtrlBGM();
    if (m_Stack.size() == 0) {
        return;
    }
    Entry& entry = m_Stack.back();
    // The voice the beat is taken from.
    Handle* handle = &entry.m_Channels[0].m_Voice;
    // FAKE: a branch weight that only decides the order of the code.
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
            // FAKE: nomerge keeps this test apart from the beat test and the end of the loop.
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

/** The ctrl music's update, called by Update. */
void BGM::UpdateCtrlBGM() {
    // FAKE: the cast fills in an argument that GetListenerPos never reads; the original passes none.
    fnd::Vec3 pos = GetListenerPos(*reinterpret_cast<Handle*>(this));
    if (pos.y <= -100000.0f) {
        return;
    }
    if (m_Stack.size() == 0) {
        return;
    }
    // Start the music that waits for its voices to load.
    for (Entry& waiting : m_Stack) {
        if (waiting.m_StartOnPrepared && IsEntryPrepared(waiting)) {
            waiting.m_StartOnPrepared = false;
            for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                StartChannel(waiting.m_Channels[i]);
            }
        }
    }

    Entry& entry = m_Stack.back();
    if (entry.m_CtrlData == nullptr || entry.m_IsBeat) {
        // Drop the music that has ended; the timer's music resumes what it paused.
        bool active = false;
        while (m_Stack.size() != 0 && !active) {
            Entry& top = m_Stack.back();
            if (top.m_Keep) {
                break;
            }
            for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                Voice* voice = top.m_Channels[i].m_Voice.Get<Voice>();
                if (voice != nullptr && voice->IsActive()) {
                    active = true;
                    break;
                }
            }
            if (!active) {
                bool timer = top.m_IsTimer;
                m_Stack.pop_back();
                if (timer) {
                    ResumePause(1000.0f);
                }
            }
        }
    } else {
        switch (m_ChangeState) {
        case CHANGE_LOAD: {
            // PlayCtrlBGM's music: start it once loaded, only the first part unless all of them play at once.
            bool prepared = true;
            for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
                if (voice != nullptr && !voice->IsPrepared()) {
                    prepared = false;
                    break;
                }
            }
            if (!prepared) {
                break;
            }
            if (entry.m_Sync == 0) {
                Voice* voice = entry.GetChannel(entry.m_CtrlNo).m_Voice.Get<Voice>();
                if (voice != nullptr) {
                    voice->Start();
                    voice->SetVolume(1.0f, Fade(0.0f));
                }
            } else if (entry.m_Sync == 1) {
                for (s32 i = 0; i < CHANNEL_COUNT; i++) {
                    StartChannel(entry.m_Channels[i]);
                }
            }
            entry.m_StartOnPrepared = false;
            m_ChangeState = CHANGE_DONE;
            break;
        }
        case CHANGE_WAIT_BEAT: {
            // ChangeCtrlBGM asked for another part: wait for the part's change timing (at most 600
            // frames), then start the bridge.
            Handle& current = entry.GetChannel(entry.m_CtrlNo).m_Voice;
            s32 beat = CalcBeat(current, entry.m_CtrlData->m_Bpm, entry.m_CtrlData->m_Beats);
            if (beat >= 0) {
                s32 no = entry.m_CtrlNo;
                entry.m_ChangeTime += 1.0f;
                if (entry.m_ChangeTime < 600.0f) {
                    switch (entry.m_CtrlData->m_ChangeTimings[no]) {
                    case data::CtrlBgmData::TIMING_BEAT:
                        if (entry.m_Beat == beat) {
                            return;
                        }
                        break;
                    case data::CtrlBgmData::TIMING_HALF_MEASURE:
                        if ((entry.m_Beat != 1 && entry.m_Beat != 3) || entry.m_Beat == beat) {
                            return;
                        }
                        break;
                    case data::CtrlBgmData::TIMING_MEASURE:
                        if (entry.m_Beat != 3 || beat == 3) {
                            return;
                        }
                        break;
                    }
                }
            }
            if (!entry.m_NoBridge) {
                Handle bridge;
                s32 cur = entry.m_CtrlNo;
                const char* name = entry.m_CtrlData->m_BridgeNames[cur];
                if (name != nullptr) {
                    bridge = se::Play("BGM_Bridge", name, Fade(0.0f), 0.0f, 1.0f);
                }
                if (bridge.isValid()) {
                    bridge.Get<Voice>()->SetFlags(VOICE_FLAG_MUSIC);
                }
                entry.m_FadeOutWait = entry.m_CtrlData->m_FadeOutBeats[cur];
                entry.m_ChangeWait = entry.m_CtrlData->m_ChangeBeats[cur];
                if (entry.m_FadeOutWait == 0) {
                    current.Get<Voice>()->SetVolume(
                        0.0f, Fade(static_cast<f32>(entry.m_CtrlData->m_FadeTimes[cur])));
                }
            }
            m_ChangeState = CHANGE_BRIDGE;
            break;
        }
        case CHANGE_BRIDGE: {
            // Bridging: count the beats down, fade the old part out and start the new one.
            s32 cur = entry.m_CtrlNo;
            Handle& current = entry.GetChannel(cur).m_Voice;
            Handle& next = entry.GetChannel(entry.m_NextCtrlNo).m_Voice;
            if (!next.isValid()) {
                Stop(0.0f, false);
                return;
            }
            if (!entry.m_NoBridge) {
                s32 beat = CalcBeat(current, entry.m_CtrlData->m_Bpm, entry.m_CtrlData->m_Beats);
                if (beat >= 0) {
                    if (entry.m_Beat == beat) {
                        break;
                    }
                    if (--entry.m_FadeOutWait == 0) {
                        current.Get<Voice>()->SetVolume(
                            0.0f, Fade(static_cast<f32>(entry.m_CtrlData->m_FadeTimes[cur])));
                    }
                    if (--entry.m_ChangeWait > 0) {
                        break;
                    }
                }
            }
            current.Get<Voice>()->SetVolume(0.0f, Fade(static_cast<f32>(entry.m_CtrlData->m_FadeTimes[cur])));
            next.Get<Voice>()->Start();
            next.Get<Voice>()->SetVolume(1.0f, Fade(0.0f));
            entry.m_CtrlNo = entry.m_NextCtrlNo;
            m_ChangeState = CHANGE_DONE;
            break;
        }
        }
    }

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

/**
 * Plays the music `id` under control of the "ctrl" data. Its parts take turns, beginning with `no`; with `sync` they
 * all play at once.
 */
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
    m_ChangeState = CHANGE_LOAD;
}

/**
 * Loads the tracks of `list` for a later Start. For controlled music `no` is the part that starts
 * `skip_time` into it; when negative, all of them do.
 */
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

/** Pushes a new entry for the list, or loads the list into the top one. */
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
            voice->SetFlags(VOICE_FLAG_MUSIC);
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

/** Loads the tracks of `list` in place of those of the top music. */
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
            voice->SetFlags(VOICE_FLAG_MUSIC);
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

/**
 * Plays the tracks of `list` as music. Returns true if that music already plays, so that nothing
 * was started. With `resume` music that is muted or paused goes on instead of being compared.
 */
bool BGM::Play(const bgm::NameList& list, f32 fade, f32 dly, f32 vol, s32 skip_time, s32 resume) {
    bool changed = false;
    if (m_Stack.size() == 0) {
        PrepareNew(list, fade, dly, vol, skip_time, -1);
    } else {
        Entry& entry = m_Stack.back();
        if (entry.m_IsTimer) {
            return false;
        }
        const bool resumes = resume & 1;
        const f32 resume_fade = static_cast<f32>(resumes) * 2000.0f;
        if (entry.m_IsMutedForFF || entry.m_IsMuted || entry.m_IsPaused || entry.m_IsPaused2) {
            if (!resumes) {
                // Other music goes over the muted one.
                for (u32 i = 0; i != list.m_Count; i++) {
                    if (strcmp(entry.m_Channels[i].m_FlagName, list.m_Names[i]) != 0) {
                        PrepareNew(list, fade, dly, vol, skip_time, -1);
                        changed = true;
                        break;
                    }
                }
            } else {
                if (entry.m_IsMutedForFF) {
                    ResumeMuteForFF(resume_fade);
                }
                if (entry.m_IsMuted) {
                    ResumeMute(2000.0f);
                }
                if (entry.m_IsPaused) {
                    ResumePause(2000.0f);
                }
                if (entry.m_IsPaused2) {
                    ResumePause2(2000.0f);
                }
                changed = true;
            }
        } else {
            // The same first name replaces the other channels; another one replaces the music.
            bool same_first = false;
            u32 i;
            for (i = 0; i < list.m_Count; i++) {
                if (strcmp(entry.m_Channels[i].m_FlagName, list.m_Names[i]) != 0) {
                    changed = true;
                    break;
                }
                if (i == 0) {
                    same_first = true;
                }
            }
            // FAKE: `!changed` says the same as the index test; it keeps the flag in use.
            if (i == list.m_Count || !changed) {
                for (u32 j = list.m_Count; j < CHANNEL_COUNT; j++) {
                    Channel& channel = entry.m_Channels[j];
                    Voice* voice = channel.m_Voice.Get<Voice>();
                    if (voice != nullptr) {
                        voice->Stop(Fade(500), false);
                    }
                    channel.m_FlagName[0] = '\0';
                }
            } else if (same_first) {
                PrepareReplace(list, fade, dly, vol, skip_time, -1);
            } else {
                Stop(500.0f, false);
                PrepareNew(list, fade, dly, vol, skip_time, -1);
            }
        }
        if (!changed) {
            return true;
        }
    }
    m_Stack.back().m_StartOnPrepared = true;
    return false;
}

/**
 * Loads the beat music `id` for a later Start, stopping the music that plays unless it is muted or
 * paused. Beat music has its beat counted, so that the game can follow it.
 */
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
        u.list.m_Names[2] = nullptr;
        u.list.m_Names[3] = nullptr;
        u.list.m_Names[6] = nullptr;
        u.list.m_Names[0] = ctrl->m_Names[0];
        u.list.m_Names[4] = nullptr;
        u.list.m_Names[5] = nullptr;
    }
prepare:
    u.list.m_Names[1] = nullptr;
    u.list.m_Count = 1;
    PrepareNew(u.list, fade, dly, vol, skip_time, -1);
    Entry& entry = m_Stack.back();
    // FAKE: two empty blocks make the constant of the flags anew after the call, and the barrier keeps the
    // stores below behind them.
    FAKE_NEW_BLOCK();
    FAKE_NEW_BLOCK();
    entry.m_IsBeat = true;
    FAKE_BARRIER();
    entry.m_CtrlData = ctrl;
    entry.m_Time = ctrl->m_Beats;
}

/** As PrepareBeat, but the music starts as soon as it is loaded. */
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
        u.list.m_Names[2] = nullptr;
        u.list.m_Names[3] = nullptr;
        u.list.m_Names[6] = nullptr;
        u.list.m_Names[0] = ctrl->m_Names[0];
        u.list.m_Names[4] = nullptr;
        u.list.m_Names[5] = nullptr;
    }
prepare:
    u.list.m_Names[1] = nullptr;
    u.list.m_Count = 1;
    PrepareNew(u.list, fade, dly, vol, skip_time, -1);
    Entry& entry = m_Stack.back();
    // FAKE: two empty blocks make the constant of the flags anew after the call, and the barrier keeps the
    // stores below behind them.
    FAKE_NEW_BLOCK();
    FAKE_NEW_BLOCK();
    entry.m_StartOnPrepared = true;
    entry.m_IsBeat = true;
    FAKE_BARRIER();
    entry.m_CtrlData = ctrl;
    entry.m_Time = ctrl->m_Beats;
}

/** Plays new music, `skip_time` into it. */
void BGM::PlaySyncNew(const bgm::NameList& list, s32 skip_time, f32 fade, f32 dly, f32 vol) {
    Entry entry;
    for (u32 i = 0; i < list.m_Count; i++) {
        Channel& channel = entry.m_Channels[i];
        const char* name = list.m_Names[i];
        strcpy(channel.m_FlagName, name);
        channel.m_Voice = se::Play("BGM", name, Fade(fade), dly, 1.0f, skip_time);
        Voice* voice = channel.m_Voice.Get<Voice>();
        if (voice != nullptr) {
            voice->SetFlags(VOICE_FLAG_MUSIC);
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

/** Sets the volume of every track. */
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

/** Kills every piece of music but the top one. */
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

/** Plays the timer's music over the present music. */
void BGM::PlayTimer(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    Entry entry = {};
    Channel& channel = entry.m_Channels[0];
    strcpy(channel.m_FlagName, flag_name);
    channel.m_Voice = se::Play("BGM", flag_name, Fade(fade), dly, 1.0f, skip_time);
    Voice* voice = channel.m_Voice.Get<Voice>();
    if (voice != nullptr) {
        voice->SetVolume(vol, Fade(0.0f));
        voice->SetFlags(VOICE_FLAG_MUSIC);
        channel.m_LpfBase = voice->GetLpf();
        channel.m_Volume = vol;
        channel.m_TrackVolume = 1.0f;
        channel.m_VolumeEx = 1.0f;
        OnPlay(voice, flag_name);
    }
    m_Stack.push_back(entry);
}

namespace bgm {

/** Whether the timer's music plays. */
bool IsActiveTimer() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return false;
    }
    return bgm->m_Stack.back().m_IsTimer;
}

/** Puts `bgm` in the place of the library's music player. */
void SetInstance(BGM* bgm) {
    s_Instance = bgm;
}

/** Makes the library's music player. */
BGM* Create() {
    s_Instance = new BGM;
    return s_Instance;
}

/** Deletes the library's background music object. */
void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

/** The music player. */
BGM* GetInstance() {
    return s_Instance;
}

/**
 * Asks for part `no` of the controlled music that plays. It changes on the next fitting beat, through a bridge sound
 * unless `noBridge` is set. Music whose parts all play at once is not changed.
 */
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
    bgm->m_ChangeState = BGM::CHANGE_WAIT_BEAT;
}

/** Whether the change ChangeCtrlBGM started is over. */
bool IsDoneChangeCtrlBGM() {
    return s_Instance->m_ChangeState == BGM::CHANGE_DONE;
}

/** Starts the music that Prepare has loaded. */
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

/** Whether the music plays. Under the timer's music it looks at the music below. */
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

/** Whether track `ch` of the music plays. Under the timer's music it looks at the music below. */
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

/** Sets the extra volume of track `ch`. */
void SetVolumeEx(s32 ch, f32 vol, f32 fade) {
    s_Instance->SetVolumeEx(ch, vol, fade);
}

/** The volume of track `ch`, 0 when it plays nothing. */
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

/** The half beat the controlled music has reached, as a whole number. */
s32 GetHalfBeatCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0;
    }
    return bgm->m_Stack.back().m_HalfBeat;
}

/** The beat the controlled music has reached, as a whole number. */
s32 GetBeatCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0;
    }
    return bgm->m_Stack.back().m_Beat;
}

/** The measure the controlled music has reached, as a whole number. */
s32 GetMeasureCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0;
    }
    return bgm->m_Stack.back().m_Measure;
}

/** The half beat the controlled music has reached, with its fraction. */
f32 GetHalfBeatExCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    return bgm->m_Stack.back().m_HalfBeatEx;
}

/** The beat the controlled music has reached, with its fraction. */
f32 GetBeatExCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    return bgm->m_Stack.back().m_BeatEx;
}

/** The measure the controlled music has reached, with its fraction. */
f32 GetMeasureExCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 0.0f;
    }
    return bgm->m_Stack.back().m_MeasureEx;
}

/** The beats in a measure of the music, 4 without music. */
s32 GetTimeCtrlBGM() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return 4;
    }
    return bgm->m_Stack.back().m_Time;
}

/** Turns the music of the train on, which fades with the distance to it. */
void EnableTrain() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    bgm->m_Stack.back().m_IsTrain = true;
}

/** Turns the music of the train off. */
void DisableTrain() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0 || bgm->m_Stack.back().m_IsTimer) {
        return;
    }
    bgm->m_Stack.back().m_IsTrain = false;
}

/** Plays the controlled music `bgm_id`, starting with part `no`. */
void PlayOrderCtrlBGM(const char* bgm_id, s32 no, s32 skip_time) {
    s_Instance->PlayCtrlBGM(bgm_id, false, no, skip_time);
}

/** Plays the controlled music `bgm_id` with all its parts at once. */
void PlaySyncCtrlBGM(const char* bgm_id, s32 skip_time) {
    s_Instance->PlayCtrlBGM(bgm_id, true, 0, skip_time);
}

/** Loads the music `flag_name` for a later Start. Not while the timer's music plays. */
void Prepare(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer()) {
        return;
    }
    NameList list;
    list.Add(flag_name);
    s_Instance->Prepare(list, fade, dly, vol, skip_time, -1);
}

/** Loads several tracks of music for a later Start. */
void Prepare(NameList list, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->Prepare(list, fade, dly, vol, skip_time, -1);
}

/** Whether the loaded music is ready to start. */
bool IsPrepared() {
    return s_Instance->IsPrepared();
}

/** Plays the music `flag_name`, `skip_time` into it. Not while the timer's music plays. */
void Play(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer() || flag_name == nullptr) {
        return;
    }
    NameList list;
    list.Add(flag_name);
    s_Instance->Play(list, fade, dly, vol, skip_time, 0);
}

/**
 * Plays the music `flag_name`, or goes on with it if it is muted or paused. Not while the timer's
 * music plays.
 */
void PlayOrResume(const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    if (IsActiveTimer() || flag_name == nullptr) {
        return;
    }
    NameList list;
    list.Add(flag_name);
    s_Instance->Play(list, fade, dly, vol, skip_time, 1);
}

/** Plays several tracks of music together. */
void Play(NameList list, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->Play(list, fade, dly, vol, skip_time, 0);
}

/** Adds the music `flag_name` as track `ch` to what is playing. */
void PlayAdd(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->PlayAdd(ch, flag_name, fade, dly, vol, skip_time);
}

/** Plays the music `flag_name` from the time the present music has reached. */
void PlaySync(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    if (IsActiveTimer()) {
        return;
    }
    NameList list;
    list.Add(flag_name);
    s_Instance->PlaySync(list, fade, dly, vol);
}

/** Adds the music `flag_name` as track `ch`, in time with what is playing. */
void PlayAddSync(s32 ch, const char* flag_name, f32 fade, f32 dly, f32 vol, s32 skip_time) {
    s_Instance->PlayAddSync(ch, flag_name, fade, dly, vol, skip_time);
}

/** Stops the music over `fade` milliseconds. The timer's music stays. */
void Stop(f32 fade) {
    s_Instance->Stop(fade, false);
}

/**
 * Stops track `ch` over `fade` milliseconds; track 0 stops all of the music. Not while the timer's
 * music plays.
 */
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

/** Mutes the music over `fade` milliseconds. */
void _Mute(f32 fade) {
    s_Instance->Mute(fade);
}

/** Takes the mute back. */
void _ResumeMute(f32 fade) {
    s_Instance->ResumeMute(fade);
}

/** Pauses the music over `fade` milliseconds. */
void Pause(f32 fade) {
    s_Instance->Pause(fade);
}

/** Pauses track `ch` alone. The music as a whole then counts as paused. */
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

/** Goes on with paused music. */
void ResumePause(f32 fade) {
    s_Instance->ResumePause(fade);
}

/** Goes on with track `ch` alone. The music as a whole then no longer counts as paused. */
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

/** The second pause (BGM::Pause2). */
void Pause2(f32 fade) {
    s_Instance->Pause2(fade);
}

/** Takes the second pause back. */
void ResumePause2(f32 fade) {
    s_Instance->ResumePause2(fade);
}

/** Sets the volume of every track. */
void SetVolume(f32 vol, f32 fade) {
    s_Instance->SetVolume(vol, fade);
}

/** Sets the extra volume of every track. */
void SetVolumeEx(f32 vol, f32 fade) {
    s_Instance->SetVolumeEx(vol, fade);
}

/** The volume of the music, 0 without music. */
f32 GetVolume() {
    return s_Instance->GetVolume();
}

/** Sets the volume of track `ch`. */
void SetVolume(s32 ch, f32 vol, f32 fade) {
    s_Instance->SetVolume(ch, vol, fade);
}

/** Moves the music between left and right. */
void SetPan(f32 pan, f32 fade) {
    s_Instance->SetPan(pan, fade);
}

/** Moves track `ch` between left and right. */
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

/** Moves the music between front and rear. */
void SetSurroundPan(f32 pan, f32 fade) {
    s_Instance->SetSurroundPan(pan, fade);
}

/** Moves track `ch` between front and rear. */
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

/** Changes the music's pitch. */
void SetPitch(f32 pitch, f32 fade) {
    s_Instance->SetPitch(pitch, fade);
}

/** Changes the pitch of track `ch`. */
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

/** The pitch of the music, 0 without music. */
f32 GetPitch() {
    return s_Instance->GetPitch();
}

/** The pitch of track `ch`, 0 when it plays nothing. */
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

/** Sets the music's low-pass filter. */
void SetLPF(f32 lpf, f32 fade) {
    s_Instance->SetLPF(lpf, fade);
}

/** Sets the low-pass filter of track `ch`. */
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

/** Sets the second low-pass setting of the music, which is added to the first. */
void SetLPFEx(f32 lpf, f32 fade) {
    s_Instance->SetLPFEx(lpf, fade);
}

/** Turns the music down to `rate` of its volume. */
void Silent(f32 rate, f32 fade) {
    s_Instance->Silent(rate, fade);
}

/** How long the music's first track has been playing, 0 when it does not play. */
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

/** How long track `ch` has been playing, 0 when it does not play. */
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

/** Stops the timer's music. */
void StopTimer(f32 fade) {
    s_Instance->StopTimer(fade);
}

/** Sets the volume of the timer's music. */
void SetVolumeTimer(f32 vol, f32 fade) {
    s_Instance->SetVolumeTimer(vol, fade);
}

/** The volume of the timer's music. */
f32 GetVolumeTimer() {
    return s_Instance->GetVolumeTimer();
}

/** Loads the beat music `flag_name`. The delay and the volume passed in are not used. */
void PrepareBeat(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->PrepareBeat(flag_name, fade, 0.0f, 1.0f, 0);
}

/** Plays the beat music `flag_name`. The delay and the volume passed in are not used. */
void PlayBeat(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->PlayBeat(flag_name, fade, 0.0f, 1.0f, 0);
}

/** Ends every piece of music but the top one. */
void CleanStack() {
    s_Instance->CleanStack();
}

/** Whether the music on top is paused. */
bool IsPaused() {
    BGM* bgm = s_Instance;
    if (bgm->m_Stack.size() == 0) {
        return false;
    }
    return bgm->m_Stack.back().m_IsPaused;
}

/** Turns track `ch` down to `rate` of its volume. */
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

/** Sets the volume stage that muting uses, for all music. */
void SetMuteVolume(f32 vol, f32 fade) {
    s_Instance->SetMuteVolume(vol, fade);
}

/**
 * Plays the timer's music `flag_name` over the present music. Music that is not muted or paused is
 * stopped first; if it is the same piece nothing changes. The delay and the volume passed in are
 * not used.
 */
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

/** Sets the extra volume of the timer's music. */
void SetVolumeExTimer(f32 vol, f32 fade) {
    s_Instance->SetVolumeExTimer(vol, fade);
}

/** The flag name of the music playing, or null. */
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
