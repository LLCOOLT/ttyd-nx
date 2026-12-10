#include "snd/custom_bgm.h"

#include <math.h>
#include <string.h>

#include "math/interp.h"
#include "pouch/switch.h"
#include "snd/fade.h"
#include "snd/gogo_s.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {

// The listener height of a listener that is switched off.
static const f32 LISTENER_OFF_Y = -100000.0f;

CustomBGM::CustomBGM() {}

// 0x7100849b24
// FAKE: noinline keeps the deleting destructor calling this one, as in the original.
__attribute__((noinline)) CustomBGM::~CustomBGM() {
    while (PendingVoice* voice = m_PendingVoices.front()) {
        delete voice;
        m_PendingVoices.pop_front();
    }
}

// Stops `voice` over `fade`; the fade is passed by value.
static inline void StopVoice(Voice* voice, Fade fade) {
    voice->Stop(fade, false);
}

// 0x7100849c78
void CustomBGM::Update() {
    BGM::Update();
    // Each voice that is heard and has played half a second sets its music's flag, once.
    for (std::list<PendingVoice*>::iterator it = m_PendingVoices.begin();
         it != m_PendingVoices.end(); ++it) {
        Voice* voice = (*it)->m_Voice.Get<Voice>();
        if (voice != nullptr && voice->CalcVolume() > 0.0f && voice->GetPlayTime(0) >= 500.0f) {
            pouch::g_Switch->setGswf((*it)->m_FlagName, true);
            (*it)->m_Voice.Invalidate();
        }
    }
    // Then the first entry whose voice is gone is dropped.
    for (std::list<PendingVoice*>::iterator it = m_PendingVoices.begin();
         it != m_PendingVoices.end(); ++it) {
        PendingVoice* pending = *it;
        if (pending->m_Voice.GetPtr() == nullptr) {
            m_PendingVoices.remove(pending);
            delete pending;
            break;
        }
    }
    if (!m_KeepMusicBox && m_MusicBox.isValid()) {
        Voice* voice = m_MusicBox.Get<Voice>();
        if (voice->IsPlayStarted()) {
            StopVoice(m_MusicBox.Get<Voice>(), Fade(1000.0f));
        }
    }
}

// 0x710084a48c
void CustomBGM::SetTrackVolume(s32 ch, f32 vol, f32 fade) {
    g_GogoS->SetTrackVolume(ch, vol, fade);
}

// 0x710084a038
void CustomBGM::UpdateTrain(Entry& entry) {
    Listener* listener = Manager::s_Instance->GetListener(-1);
    if (listener == nullptr) {
        return;
    }
    fnd::Vec3 pos = listener->GetPos();
    if (pos.y <= LISTENER_OFF_Y) {
        return;
    }
    // FIXME: main subtracts the listener's z from itself, not the train's.
    f32 dz = pos.z - pos.z;
    f32 dx = m_TrainPos.get_x() - pos.x;
    f32 dxx = dx * dx;
    f32 dist = sqrtf(dz * dz + dxx);
    f32 vol;
    f32 lpf;
    if (dist >= m_TrainMaxDist) {
        vol = m_TrainMinVol;
        lpf = m_TrainMaxLPF;
    } else {
        f32 t = dist / m_TrainMaxDist;
        vol = intplGetValue(0, 1.0f, m_TrainMinVol, t, 1.0f);
        lpf = intplGetValue(0, 0.0f, m_TrainMaxLPF, t, 1.0f);
    }
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        if (Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>()) {
            Param* param = voice;
            param->SetVolumeEx(vol, 0.0f);
            param->SetLpfEx(lpf, 0.0f);
        }
    }
}

// Keeps `voice` with `flag_name` for Update.
static inline void PushPendingVoice(std::list<CustomBGM::PendingVoice*>& list, Voice* voice,
                                    const char* flag_name) {
    CustomBGM::PendingVoice* pending = new CustomBGM::PendingVoice;
    Handle handle;
    handle.Invalidate();
    if (voice != nullptr) {
        handle.Set(voice);
    }
    pending->m_Voice = handle;
    strcpy(pending->m_FlagName, flag_name);
    list.push_back(pending);
}

// The same for a voice with a flag name only.
static inline void AddPendingVoice(std::list<CustomBGM::PendingVoice*>& list, Voice* voice,
                                   const char* flag_name) {
    if (flag_name == nullptr || flag_name[0] == '\0') {
        return;
    }
    PushPendingVoice(list, voice, flag_name);
}

// 0x710084a2bc
void CustomBGM::OnPrepare(Voice* voice, const char* flag_name) {
    AddPendingVoice(m_PendingVoices, voice, flag_name);
}

// 0x710084a3a4
void CustomBGM::OnPlay(Voice* voice, const char* flag_name) {
    AddPendingVoice(m_PendingVoices, voice, flag_name);
}

// 0x710084a49c
void CustomBGM::PauseForMusicBox(f32 fade) {
    if (m_Stack.size() == 0) {
        return;
    }
    Entry& entry = m_Stack.back();
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Channel& channel = entry.m_Channels[i];
        if (Voice* voice = channel.m_Voice.Get<Voice>()) {
            Param* param = voice;
            channel.m_VolumeEx = param->GetVolumeExEx();
            channel.m_SavedSilent = param->GetSilent();
            channel.m_SavedMuteVolume = param->GetMuteVolume();
            channel.m_SavedPauseVolume = param->GetPauseVolume();
            voice->Stop(Fade(fade), false);
        }
    }
    entry.m_Keep = true;
}

// 0x710084a8b4
void CustomBGM::ResumeForMusicBox(f32 fade) {
    if (m_Stack.size() == 0) {
        return;
    }
    if (m_MusicBox.isValid()) {
        m_MusicBox.Get<Voice>()->Stop(Fade(fade), false);
    }
    Entry& entry = m_Stack.back();
    // The channels start again where channel 0 stopped.
    f32 playTime = 0.0f;
    for (s32 i = 0; i < CHANNEL_COUNT; i++) {
        Channel& channel = entry.m_Channels[i];
        if (channel.m_FlagName[0] == '\0') {
            continue;
        }
        f32 channelTime = channel.m_PlayTime;
        playTime = i == 0 ? channelTime : playTime;
        channel.m_Voice = se::Prepare("BGM", channel.m_FlagName, Fade(fade), 0.0f, 1.0f,
                                      (s32)playTime, 0x10001, 0);
        Voice* voice = channel.m_Voice.Get<Voice>();
        if (voice == nullptr) {
            continue;
        }
        voice->SetFlags(1);
        Param* param = voice;
        param->SetLpf(channel.m_LpfBase, 0.0f);
        param->SetVolume(channel.m_Volume, Fade(0.0f));
        param->SetVolumeEx(channel.m_TrackVolume, 0.0f);
        param->SetVolumeExEx(channel.m_VolumeEx, 0.0f);
        param->Silent(channel.m_SavedSilent, Fade(0.0f));
        param->SetMuteVolume(channel.m_SavedMuteVolume, 0.0f);
        param->SetPauseVolume(channel.m_SavedPauseVolume, 0.0f);
        PushPendingVoice(m_PendingVoices, voice, channel.m_FlagName);
    }
    if (m_Stack.size() != 0) {
        g_GogoS->MergeChannels(g_GogoS->GetBGM()->m_Stack.front(), fade);
    }
    entry.m_Keep = false;
    entry.m_StartOnPrepared = true;
}

// 0x710084abf0
void CustomBGM::PlayMusicBox(const char* id, f32 fade) {
    if (m_MusicBox.isValid()) {
        StopVoice(m_MusicBox.Get<Voice>(), Fade(0.0f));
    }
    m_MusicBox = se::Play("MusicBox", id, Fade(fade), 0.0f, 1.0f, 0, 0x10001, 0);
    if (Voice* voice = m_MusicBox.Get<Voice>()) {
        voice->SetFlags(1);
    }
}

void CustomBGM::StopMusicBox(f32 fade) {
    if (m_MusicBox.isValid()) {
        m_MusicBox.Get<Voice>()->Stop(Fade(fade), false);
    }
}

}  // namespace snd
