#include "snd/sound_signal.h"

#include <cstdio>
#include <cstring>
#include <new>

#include "script/game.h"
#include "snd/actor.h"
#include "snd/data/data.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/fnd/crc32.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/sound_signal_target.h"
#include "snd/voice.h"

namespace snd {

namespace {

// The fade, in frames, of the sounds an anime's end stops.
const f32 ANIME_STOP_FADE = 33.0f;

// The output mode (IProxy) at which a channel plays its surround sounds.
const s32 OUTPUT_MODE_SURROUND = 2;

// FAKE: by-value Fade gives each Stop call's temporary its own stack slot.
inline void StopVoice(Voice* voice, Fade fade) { voice->Stop(fade, false); }

// FAKE: always_inline (docs/FAKES.md): main inlines it into StopAnime, StopLightAnime, StopEffectAnime,
// and StopVoiceAnime.
// Stops channel `index` of `channels` and forgets its data: its own voice (if it stops with the
// anime, or if `kill`), its trigger and action sets, its entries' voices and effect emitters. Clears
// the channel's bit in `mask`; the signal goes idle once no channel of any kind plays.
__attribute__((always_inline)) inline void StopChannel(SoundSignal* signal, SoundSignal::Channel* channels, s32 index,
                                                       u32& mask, bool kill, f32 fade, const char* stopWarning,
                                                       const char* killWarning) {
    SoundSignal::Channel& channel = channels[index];
    if (channel.stopOnDestroy || kill) {
        Voice* voice = channel.voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            if (!kill) {
                // TODO: IProxy slot 62 (0x1f0) prints the warning; declare it.
                g_Proxy->Print(stopWarning, voice->m_Label);
                StopVoice(voice, Fade(fade));
            } else {
                g_Proxy->Print(killWarning, voice->m_Label);
                voice->Kill();
            }
        }
    }
    channel.voice.Invalidate();
    if (channel.triggerSet.isValid()) {
        signal->GetOwner()->m_TriggerManager->DestroyTriggerSet(channel.triggerSet);
        channel.triggerSet.clear();
    }
    if (channel.actionSet.isValid()) {
        signal->GetOwner()->m_ActionManager->DestroyActionSet(channel.actionSet);
        channel.actionSet.clear();
    }
    for (s32 i = 0; i < channel.entryCount; i++) {
        SoundSignal::Entry& entry = channel.entries[i];
        if (entry.data == nullptr || (!kill && !entry.data->stopWithAnime)) {
            continue;
        }
        Voice* voice = entry.voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            g_Proxy->Print(stopWarning, voice->m_Label);
            if (!kill) {
                StopVoice(voice, Fade(fade));
            } else {
                voice->Kill();
            }
            entry.voice.clear();
        }
    }
    if (channel.entries != nullptr) {
        SoundSignal::Entry* entries = channel.entries;
        for (s32 i = 0; i < channel.entryCount; i++) {
            if (entries[i].emitter != nullptr && signal->m_Target != nullptr) {
                signal->m_Target->destroyEffectEmitter(entries[i].emitter);
            }
            entries = channel.entries;
        }
        channel.entries = nullptr;
        if (entries != nullptr) {
            snd::Free(entries);
        }
    }
    channel.entryCount = 0;
    channel.data = nullptr;
    channel.frame = -1.0f;
    channel.voice.Invalidate();
    channel.stopOnDestroy = false;
    channel.range = 0.0f;
    channel.name[0] = '\0';
    channel.active = false;
    channel.surround = false;
    if (channel.triggerSet.isValid()) {
        signal->GetOwner()->m_TriggerManager->DestroyTriggerSet(channel.triggerSet);
        channel.triggerSet.clear();
    }
    if (channel.actionSet.isValid()) {
        signal->GetOwner()->m_ActionManager->DestroyActionSet(channel.actionSet);
        channel.actionSet.clear();
    }
    mask &= ~(1u << (index & 0x1f));
    if (signal->m_AnimeMask == 0 && signal->m_EffectAnimeMask == 0 && signal->m_LightAnimeMask == 0 &&
        signal->m_VoiceAnimeMask == 0) {
        signal->GetOwner()->DeactivateSoundSignal(signal);
    }
    signal->m_Paused = false;
}

// The parameters of the voices a signal plays without data: no fade, full volume.
inline PlayParam MakeRangeVoiceParam() {
    PlayParam param(Fade(0.0f), 0.0f, 1.0f, 0, 0x10001, 0);
    return param;
}

}  // namespace

void SoundSignal::Channel::SetData(const data::SoundSignalData* data) {
    if (data == nullptr || data->m_EntryCount <= 0) {
        return;
    }
    s32 count = data->m_EntryCount;
    entryCount = count;
    Entry* newEntries = static_cast<Entry*>(snd::Alloc(count * sizeof(Entry), ALLOC_ALIGNMENT));
    Entry* old = entries;
    entries = newEntries;
    if (old != nullptr) {
        snd::Free(old);
    }
    for (s32 i = 0; i < count; i++) {
        new (&entries[i]) Entry();
    }
}

// 0x71000508b8
SoundSignal::SoundSignal(Manager* owner, const char* name, s32 animeChannelCount, s32 lightChannelCount)
    : Obj(owner, name), m_Node(), m_Target(nullptr), m_Started(false) {
    m_AnimeChannelCount = animeChannelCount;
    m_LightChannelCount = lightChannelCount;
    m_LastFrame = 0;
    std::memset(m_LastLabel, 0, sizeof(m_LastLabel));
    std::memset(m_LastName, 0, sizeof(m_LastName));
    std::memset(m_AddName, 0, sizeof(m_AddName));
    m_Paused = false;
    m_Destroyed = false;
    m_KeepAlive = false;
    m_AnimeMask = 0;
    m_EffectAnimeMask = 0;
    m_VoiceAnimeMask = 0;
    m_LightAnimeMask = 0;
    m_CtrlNameCount = 0;
    for (s32 i = 0; i < CTRL_NAME_COUNT; i++) {
        m_CtrlNames[i] = 0;
    }
    m_AnimeChannels.reset(static_cast<Channel*>(snd::Alloc(animeChannelCount * sizeof(Channel), ALLOC_ALIGNMENT)));
    for (s32 i = 0; i < m_AnimeChannelCount; i++) {
        new (&m_AnimeChannels[i]) Channel();
    }
    if (lightChannelCount > 0) {
        m_LightChannels.reset(static_cast<Channel*>(snd::Alloc(m_LightChannelCount * sizeof(Channel), ALLOC_ALIGNMENT)));
        for (s32 i = 0; i < m_LightChannelCount; i++) {
            new (&m_LightChannels[i]) Channel();
        }
    }
    m_LastLabel[0] = '\0';
    m_LastName[0] = '\0';
    m_AddName[0] = '\0';
    m_CtrlNameCount = 0;
    for (s32 i = 0; i < CTRL_NAME_COUNT; i++) {
        m_CtrlNames[i] = 0;
    }
}

// 0x7100050b14
SoundSignal::~SoundSignal() {
    Clear();
    m_AnimeChannels.reset();
    m_LightChannels.reset();
}

// 0x7100050c00
void SoundSignal::Clear() {
    if (m_AnimeMask != 0) {
        for (s32 i = 0; i < m_AnimeChannelCount; i++) {
            StopAnime(this, i, false, ANIME_STOP_FADE);
        }
    }
    if (m_LightAnimeMask != 0) {
        for (s32 i = 0; i < m_LightChannelCount; i++) {
            StopLightAnime(this, i, false);
        }
    }
    if (m_EffectAnimeMask != 0) {
        for (s32 i = 0; i < m_AnimeChannelCount; i++) {
            StopEffectAnime(this, i, false);
        }
    }
    if (m_VoiceAnimeMask != 0) {
        for (s32 i = 0; i < m_AnimeChannelCount; i++) {
            StopVoiceAnime(this, i, false);
        }
    }
    if (m_Started) {
        if (m_Actor.isValid()) {
            m_Owner->ReleaseActor(m_Actor, false);
        }
        m_Actor.clear();
    }
    m_Started = false;
    Stop();
    m_AnimeMask = 0;
    m_EffectAnimeMask = 0;
    m_VoiceAnimeMask = 0;
    m_LightAnimeMask = 0;
}

// 0x7100050dd8
void SoundSignal::Release() {
    if (m_Owner != nullptr) {
        m_Owner->DeleteSoundSignal(this);
    }
}

// 0x7100050dec
void SoundSignal::Update() {
    Voice* voice = m_Voice.Get<Voice>();
    if (m_Destroyed && m_Target == nullptr && voice == nullptr) {
        // A destroyed signal stays until the sounds it leaves playing have ended.
        bool finished = true;
        for (s32 i = 0; i < m_AnimeChannelCount && finished; i++) {
            Channel& channel = m_AnimeChannels[i];
            if (channel.voice.GetPtr() != nullptr) {
                finished = false;
                break;
            }
            if (channel.data == nullptr) {
                continue;
            }
            for (s32 j = 0; j < channel.entryCount; j++) {
                Entry& entry = channel.entries[j];
                if (entry.data == nullptr) {
                    continue;
                }
                Voice* entryVoice = entry.voice.Get<Voice>();
                if (entryVoice == nullptr) {
                    continue;
                }
                if (!entry.data->stopWithAnime) {
                    finished = false;
                    break;
                }
                g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by autostop : %s\n", entryVoice->m_Label);
                entryVoice->Stop(Fade(ANIME_STOP_FADE), false);
                entry.voice.clear();
            }
        }
        if (finished) {
            m_Owner->FreeSoundSignal(this);
            return;
        }
    }
    if ((m_AnimeMask != 0 || m_EffectAnimeMask != 0 || m_LightAnimeMask != 0) && m_Target != nullptr) {
        UpdateRangeVoices();
    }
    if ((m_AnimeMask != 0 || m_EffectAnimeMask != 0 || m_VoiceAnimeMask != 0) &&
        (m_Target != nullptr || voice != nullptr)) {
        UpdateAnime();
    }
    if (m_LightAnimeMask != 0 && m_Target != nullptr) {
        UpdateLightAnime();
    }
}

// For each anime channel without data, plays its range voice while the listener is within the
// voice's range of the actor, and stops it 5 units beyond.
// 0x710005101c
void SoundSignal::UpdateRangeVoices() {
    Actor* actor = m_Actor.Get<Actor>();
    if (m_Started) {
        // TODO: the actor's primary-vtable slot 9 takes the target's position
        // (SoundSignalTarget::getPosition).
    }
    for (s32 i = 0; i < m_AnimeChannelCount; i++) {
        Channel& channel = m_AnimeChannels[i];
        if (channel.data != nullptr) {
            continue;
        }
        Voice* voice = channel.voice.Get<Voice>();
        if (voice != nullptr) {
            channel.range = voice->GetDistance();
            if (!voice->IsActive()) {
                voice = nullptr;
                channel.voice.clear();
            }
        }
        if (actor == nullptr || m_Paused || m_KeepAlive || !channel.stopOnDestroy) {
            continue;
        }
        // TODO: the distance from the actor's position (its primary-vtable slot 10) to the default
        // listener's (Manager 0x7100031c14, slot 8 of the listener), by 0x7100097180.
        f32 distance = 0.0f;
        if (channel.range + 5.0f < distance && voice != nullptr) {
            g_Proxy->Print("#SoundLibrary warning : SoundSignal AutoStop Out of range : %s\n", voice->m_Label);
            voice->Stop(Fade(0.0f), false);
            voice = nullptr;
            channel.voice.clear();
        }
        if (distance < channel.range && voice == nullptr) {
            u32 id = m_Owner->FindVoiceId(m_Owner->MakeAnimeSignalName(m_Target->getAnimeName(), channel.name, i));
            if ((id & Manager::ID_SIGNAL_DATA) == 0) {
                channel.voice = m_Owner->PlayVoice(Handle(), m_Target->getName(), id, nullptr, m_Actor,
                                                   MakeRangeVoiceParam());
                if (Voice* played = channel.voice.Get<Voice>()) {
                    played->SetHold(true);
                    // TODO: SoundSignalTarget slot 18 (0x90) is told the voice and the actor.
                }
            }
        }
    }
}

// 0x7100051480
void SoundSignal::UpdateAnime() {
    // TODO: (3488 bytes) for each anime channel with data: stops the entries' voices while the
    // target is hidden ("Stop by hide"), forgets the ended ones, moves the channel's frame
    // (SoundSignalTarget::getAnimeFrame and getAnimeSpeed, or the proxy's frame time), stops the
    // entries whose stop frame was crossed ("Stop by stop frame"), and plays (PlayEntry) the
    // entries whose frame was crossed or whose effect emitter has new particles, skipping those
    // whose control name is on (m_CtrlNames), those of the other output mode, and repeating ones
    // ("Stop by same playing"); entries of kind 1 record the label and name (m_LastLabel,
    // m_LastName); an entry with an action name starts the action set (0x710008df54,
    // 0x710008e820). The effect and voice animes take their frame from the voice (m_Voice).
}

// 0x7100052220
void SoundSignal::UpdateLightAnime() {
    // TODO: (2664 bytes) the same as UpdateAnime for the light anime channels (m_LightChannels).
}

// 0x7100052c88
void SoundSignal::StopAnimeAll(f32 fade, bool kill) {
    if (m_AnimeMask != 0) {
        for (s32 i = 0; i < m_AnimeChannelCount; i++) {
            StopAnime(this, i, kill, fade);
        }
    }
}

// 0x7100052cf8
void SoundSignal::Stop() {
    for (s32 i = 0; i < m_AnimeChannelCount; i++) {
        Channel& channel = m_AnimeChannels[i];
        if (channel.entries == nullptr) {
            continue;
        }
        for (s32 j = 0; j < channel.entryCount; j++) {
            if (channel.entries[j].emitter != nullptr && m_Target != nullptr) {
                m_Target->destroyEffectEmitter(channel.entries[j].emitter);
                channel.entries[j].emitter = nullptr;
            }
        }
    }
    for (s32 i = 0; i < m_LightChannelCount; i++) {
        Channel& channel = m_LightChannels[i];
        if (channel.entries == nullptr) {
            continue;
        }
        for (s32 j = 0; j < channel.entryCount; j++) {
            if (channel.entries[j].emitter != nullptr && m_Target != nullptr) {
                m_Target->destroyEffectEmitter(channel.entries[j].emitter);
                channel.entries[j].emitter = nullptr;
            }
        }
    }
    m_Target = nullptr;
    m_Voice.clear();
}

void SoundSignal::Destroy(SoundSignal* signal) {
    signal->Stop();
    signal->m_Destroyed = true;
    signal->m_Owner->ReleaseSoundSignal(signal);
}

void SoundSignal::Start(SoundSignal* signal) {
    if (signal->m_Started) {
        return;
    }
    signal->m_Actor = signal->m_Owner->GetActorHandle(nullptr, 0, -1);
    signal->m_Started = true;
}

// 0x7100052f00
void SoundSignal::SetActor(const Handle& actor) {
    if (m_Started) {
        if (m_Actor.isValid()) {
            m_Owner->ReleaseActor(m_Actor, false);
        }
        m_Actor.clear();
    }
    m_Actor = actor;
    m_Started = false;
}

// 0x7100052f70
void SoundSignal::SetAddName(SoundSignal* signal, const char* name) {
    std::strcpy(signal->m_AddName, name != nullptr ? name : "");
}

// 0x7100052f88
void SoundSignal::SetAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data, s32 index) {
    if (index >= m_AnimeChannelCount) {
        return;
    }
    m_Target = target;
    Channel& channel = m_AnimeChannels[index];
    channel.data = data;
    // TODO: IProxy slot 49 (0x188) is the output mode; declare it.
    channel.surround = g_Proxy->GetOutputMode() == OUTPUT_MODE_SURROUND;
    channel.stopOnDestroy = m_Target->isVisible(index);
    channel.SetData(channel.data);
    m_AnimeMask |= 1u << (index & 0x1f);
    m_Owner->ReleaseSoundSignal(this);
}

// 0x71000530e0
void SoundSignal::StartAnime(SoundSignal* signal, SoundSignalTarget* target, const char* name, s32 index) {
    if (index >= signal->m_AnimeChannelCount) {
        return;
    }
    Channel& channel = signal->m_AnimeChannels[index];
    StopAnime(signal, index, false, ANIME_STOP_FADE);
    signal->m_Target = target;
    if (signal->m_Started) {
        signal->m_Actor.Get<Actor>()->SetPos(signal->m_Target->getPosition());
    }
    channel.data = nullptr;
    u32 id = signal->m_Owner->FindDataId(
        signal->m_Owner->MakeAnimeSignalName(signal->m_Target->getAnimeName(), name, index));
    if (id != ~0u) {
        if ((id & Manager::ID_SIGNAL_DATA) != 0) {
            const data::SoundSignalData* data = data::GetSoundSignalData(id, 0);
            channel.data = data;
            signal->SetAnimeData(signal->m_Target, data, index);
            channel.frame = -1.0f;
            signal->m_LastFrame = 0;
            signal->m_LastLabel[0] = '\0';
            signal->m_LastName[0] = '\0';
        } else {
            channel.voice = signal->m_Owner->PlayVoice(Handle(), signal->m_Target->getAnimeName(), id, nullptr,
                                                       signal->m_Actor, PlayParam());
            if (Voice* voice = channel.voice.Get<Voice>()) {
                voice->SetHold(true);
            }
        }
    }
    if (!channel.voice.isValid() && channel.data == nullptr) {
        StopAnime(signal, index, false, ANIME_STOP_FADE);
        return;
    }
    std::strcpy(channel.name, name);
    channel.surround = g_Proxy->GetOutputMode() == OUTPUT_MODE_SURROUND;
    channel.stopOnDestroy = signal->m_Target->isVisible(0);
    channel.active = true;
    signal->m_AnimeMask |= 1u << (index & 0x1f);
    signal->m_Owner->ReleaseSoundSignal(signal);
}

// 0x71000533f4
void SoundSignal::StopAnime(SoundSignal* signal, s32 index, bool kill, f32 fade) {
    if (index >= signal->m_AnimeChannelCount || signal->m_AnimeMask == 0) {
        return;
    }
    StopChannel(signal, signal->m_AnimeChannels.get(), index, signal->m_AnimeMask, kill, fade,
                "#SoundLibrary warning : SoundSignal Stop by destory anime : %s\n",
                "#SoundLibrary warning : SoundSignal Kill by destory anime : %s\n");
}

// 0x71000538c0
void SoundSignal::SetLightAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data, s32 index) {
    if (index >= m_LightChannelCount) {
        return;
    }
    m_Target = target;
    Channel& channel = m_LightChannels[index];
    channel.data = data;
    channel.surround = g_Proxy->GetOutputMode() == OUTPUT_MODE_SURROUND;
    channel.stopOnDestroy = m_Target->isVisible(index);
    channel.SetData(channel.data);
    m_LightAnimeMask |= 1u << (index & 0x1f);
    m_Owner->ReleaseSoundSignal(this);
}

// 0x7100053a18
void SoundSignal::StartLightAnime(SoundSignal* signal, SoundSignalTarget* target, const char* name, s32 index) {
    if (index >= signal->m_LightChannelCount) {
        return;
    }
    Channel& channel = signal->m_LightChannels[index];
    StopLightAnime(signal, index, false);
    signal->m_Target = target;
    if (signal->m_Started) {
        signal->m_Actor.Get<Actor>()->SetPos(signal->m_Target->getPosition());
    }
    channel.data = nullptr;
    u32 id = signal->m_Owner->FindDataId(
        signal->m_Owner->MakeLightSignalName(signal->m_Target->getAnimeName(), name, index));
    if (id != ~0u) {
        if ((id & Manager::ID_SIGNAL_DATA) != 0) {
            const data::SoundSignalData* data = data::GetSoundSignalData(id, 0);
            channel.data = data;
            signal->SetLightAnimeData(signal->m_Target, data, index);
            channel.frame = -1.0f;
            signal->m_LastFrame = 0;
            signal->m_LastLabel[0] = '\0';
            signal->m_LastName[0] = '\0';
        } else {
            channel.voice = signal->m_Owner->PlayVoice(Handle(), signal->m_Target->getAnimeName(), id, nullptr,
                                                       signal->m_Actor, PlayParam());
            if (Voice* voice = channel.voice.Get<Voice>()) {
                voice->SetHold(true);
            }
        }
    }
    if (!channel.voice.isValid() && channel.data == nullptr) {
        StopLightAnime(signal, index, false);
        return;
    }
    std::strcpy(channel.name, name);
    channel.surround = g_Proxy->GetOutputMode() == OUTPUT_MODE_SURROUND;
    channel.stopOnDestroy = signal->m_Target->isVisible(0);
    channel.active = true;
    signal->m_LightAnimeMask |= 1u << (index & 0x1f);
    signal->m_Owner->ReleaseSoundSignal(signal);
}

// 0x7100053d1c
void SoundSignal::StopLightAnime(SoundSignal* signal, s32 index, bool kill) {
    if (index >= signal->m_LightChannelCount || signal->m_LightAnimeMask == 0) {
        return;
    }
    StopChannel(signal, signal->m_LightChannels.get(), index, signal->m_LightAnimeMask, kill, ANIME_STOP_FADE,
                "#SoundLibrary warning : SoundSignal Stop by destory light anime : %s\n",
                "#SoundLibrary warning : SoundSignal Kill by destory light anime : %s\n");
}

// 0x71000541b0
void SoundSignal::SetEffectAnimeData(SoundSignalTarget* target, const data::SoundSignalData* data) {
    Channel& channel = m_AnimeChannels[0];
    m_Target = target;
    channel.data = data;
    channel.surround = g_Proxy->GetOutputMode() == OUTPUT_MODE_SURROUND;
    channel.stopOnDestroy = m_Target->isVisible(0);
    channel.SetData(channel.data);
    m_EffectAnimeMask |= 1;
    m_Owner->ReleaseSoundSignal(this);
}

// 0x71000542c0
void SoundSignal::SetTarget(SoundSignal* signal, SoundSignalTarget* target, const char* name) {
    if (signal->m_AnimeChannelCount < 1) {
        return;
    }
    Channel& channel = signal->m_AnimeChannels[0];
    if (signal->m_EffectAnimeMask != 0) {
        for (s32 i = 0; i < signal->m_AnimeChannelCount; i++) {
            StopEffectAnime(signal, i, false);
        }
    }
    signal->m_Target = target;
    if (signal->m_Started) {
        signal->m_Actor.Get<Actor>()->SetPos(signal->m_Target->getPosition());
    }
    channel.data = nullptr;
    u32 id = signal->m_Owner->FindDataId(signal->m_Owner->MakeEffectSignalName(name));
    if (id != ~0u) {
        if ((id & Manager::ID_SIGNAL_DATA) != 0) {
            const data::SoundSignalData* data = data::GetSoundSignalData(id, 0);
            channel.data = data;
            signal->SetEffectAnimeData(signal->m_Target, data);
            channel.frame = -1.0f;
            signal->m_LastFrame = 0;
            signal->m_LastLabel[0] = '\0';
            signal->m_LastName[0] = '\0';
        } else {
            channel.voice = signal->m_Owner->PlayVoice(Handle(), name, id, nullptr, signal->m_Actor,
                                                       PlayParam());
            if (Voice* voice = channel.voice.Get<Voice>()) {
                voice->SetHold(true);
            }
        }
    }
    if (!channel.voice.isValid() && channel.data == nullptr) {
        // Nothing to follow: let go of the target and the actor.
        if (signal->m_EffectAnimeMask != 0) {
            for (s32 i = 0; i < signal->m_AnimeChannelCount; i++) {
                StopEffectAnime(signal, i, false);
            }
        }
        if (signal->m_Started && signal->m_Actor.isValid()) {
            signal->m_Owner->ReleaseActor(signal->m_Actor, false);
        }
        signal->m_Actor.clear();
        signal->m_Started = false;
        return;
    }
    std::strcpy(channel.name, name);
    channel.surround = g_Proxy->GetOutputMode() == OUTPUT_MODE_SURROUND;
    channel.stopOnDestroy = signal->m_Target->isVisible(0);
    channel.active = true;
    channel.SetData(channel.data);
    signal->m_EffectAnimeMask |= 1;
    signal->m_Owner->ReleaseSoundSignal(signal);
}

// 0x710005465c
void SoundSignal::StopEffectAnime(SoundSignal* signal, s32 index, bool kill) {
    if (index >= signal->m_AnimeChannelCount || signal->m_EffectAnimeMask == 0) {
        return;
    }
    StopChannel(signal, signal->m_AnimeChannels.get(), index, signal->m_EffectAnimeMask, kill, ANIME_STOP_FADE,
                "#SoundLibrary warning : SoundSignal Stop by destory effect anime : %s\n",
                "#SoundLibrary warning : SoundSignal Kill by destory effect anime : %s\n");
}

// 0x7100054af0
void SoundSignal::SetVoiceAnimeData(Voice* voice, const data::SoundSignalData* data) {
    Channel& channel = m_AnimeChannels[0];
    channel.data = data;
    channel.surround = g_Proxy->GetOutputMode() == OUTPUT_MODE_SURROUND;
    channel.stopOnDestroy = false;
    channel.SetData(channel.data);
    m_Voice = Handle(voice);
    m_VoiceAnimeMask |= 1;
    m_Owner->ReleaseSoundSignal(this);
}

// 0x7100054c30
void SoundSignal::SetVoiceAnime(SoundSignal* signal, Voice* voice, const char* name) {
    if (signal->m_AnimeChannelCount < 1) {
        return;
    }
    Channel& channel = signal->m_AnimeChannels[0];
    if (signal->m_VoiceAnimeMask != 0) {
        for (s32 i = 0; i < signal->m_AnimeChannelCount; i++) {
            StopVoiceAnime(signal, i, false);
        }
    }
    // TODO: (from here, 696 bytes) the voice's position goes to the actor as in StartAnime.
    channel.data = nullptr;
    u32 id = signal->m_Owner->FindDataId(signal->m_Owner->MakeVoiceSignalName(name));
    if (id != ~0u && (id & Manager::ID_SIGNAL_DATA) != 0) {
        const data::SoundSignalData* data = data::GetSoundSignalData(id, 0);
        channel.data = data;
        signal->SetVoiceAnimeData(voice, data);
        channel.frame = -1.0f;
        signal->m_LastFrame = 0;
        signal->m_LastLabel[0] = '\0';
        signal->m_LastName[0] = '\0';
    }
    if (channel.data == nullptr) {
        return;
    }
    std::strcpy(channel.name, name);
    channel.active = true;
}

// 0x7100054ee8
void SoundSignal::StopVoiceAnime(SoundSignal* signal, s32 index, bool kill) {
    if (index >= signal->m_AnimeChannelCount || signal->m_VoiceAnimeMask == 0) {
        return;
    }
    StopChannel(signal, signal->m_AnimeChannels.get(), index, signal->m_VoiceAnimeMask, kill, ANIME_STOP_FADE,
                "#SoundLibrary warning : SoundSignal Stop by destory voice anime : %s\n",
                "#SoundLibrary warning : SoundSignal Kill by destory voice anime : %s\n");
}

// 0x710005537c
void SoundSignal::SetAnimeFrame(SoundSignal* signal, s32 index, f32 frame) {
    if (index >= signal->m_AnimeChannelCount) {
        return;
    }
    Channel& channel = signal->m_AnimeChannels[index];
    if (frame != 0.0f || channel.frame != -1.0f) {
        channel.frame = frame;
    }
    if (frame >= 0.0f || channel.data == nullptr) {
        return;
    }
    // Going back: the entries play again. FAKE?: the test reads the first entry's kind for every
    // entry, as the original does.
    s32 count = channel.data->m_EntryCount;
    if (count > 0 && channel.data->m_Entries->kind == 0) {
        for (s32 i = 0; i < count; i++) {
            Entry& entry = channel.entries[i];
            entry.played = false;
            if (entry.voice.isValid()) {
                entry.voice.Get<Voice>()->Kill();
                entry.voice.Invalidate();
            }
        }
    }
    channel.active = true;
}

// 0x71000554b0
void SoundSignal::Pause(SoundSignal* signal) { signal->m_Paused = true; }

// 0x71000554bc
void SoundSignal::Resume(SoundSignal* signal) { signal->m_Paused = false; }

// 0x71000554c4
void SoundSignal::ClearPause() { m_Paused = false; }

// 0x71000554cc
void SoundSignal::Stop(SoundSignal* signal, f32 fade) {
    signal->m_Paused = false;
    if (signal->m_AnimeMask == 0) {
        return;
    }
    for (s32 i = 0; i < signal->m_AnimeChannelCount; i++) {
        Channel& channel = signal->m_AnimeChannels[i];
        Voice* voice = channel.voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by stop : %s\n", voice->m_Label);
            StopVoice(voice, Fade(fade));
            channel.voice.clear();
        }
        for (s32 j = 0; j < channel.entryCount; j++) {
            Entry& entry = channel.entries[j];
            if (entry.data == nullptr) {
                continue;
            }
            Voice* entryVoice = entry.voice.Get<Voice>();
            if (entryVoice != nullptr && entryVoice->IsActive()) {
                g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by stop : %s\n", entryVoice->m_Label);
                StopVoice(entryVoice, Fade(fade));
                entry.voice.clear();
            }
        }
    }
}

// 0x71000556c4
void SoundSignal::KeepAlive(SoundSignal* signal) { signal->m_KeepAlive = true; }

// 0x71000556d0
void SoundSignal::SetCtrlNameNoPlay(SoundSignal* signal, const char* name, bool on) {
    u32 hash = fnd::CalcCrc32(name, 0);
    s32 count = signal->m_CtrlNameCount;
    if (!on) {
        for (s32 i = 0; i < count; i++) {
            if (signal->m_CtrlNames[i] == hash) {
                count--;
                signal->m_CtrlNames[i] = 0;
                for (s32 j = i; j < count; j++) {
                    signal->m_CtrlNames[j] = signal->m_CtrlNames[j + 1];
                }
                signal->m_CtrlNameCount = count;
                signal->m_CtrlNames[count] = 0;
                return;
            }
        }
    } else if (count < CTRL_NAME_COUNT) {
        signal->m_CtrlNames[count] = hash;
        signal->m_CtrlNameCount++;
    }
}

// 0x71000557c4
void SoundSignal::PlayEntry(Channel* channel, Entry* entry, const data::SoundSignalEntryData* data) {
    const char* name = data->voiceName;
    if (name == nullptr) {
        return;
    }
    u32 hash = data->voiceHash;
    char buffer[0x40];
    if (m_AddName[0] != '\0') {
        // The voice with the added name, if there is one.
        // TODO: the format's arguments (0x71003bf170 is the library's snprintf).
        std::snprintf(buffer, sizeof(buffer), "%s%s", name, m_AddName);
        if (m_Owner->FindVoiceId(buffer) != ~0u) {
            name = buffer;
            hash = fnd::CalcCrc32(buffer, 0);
        }
    }
    // Names starting with "__" are not played.
    if (name[0] == '_' && name[1] == '_') {
        return;
    }
    // TODO: (1508 bytes) plays `name` (PlayVoice, 0x710003350c or 0x710003582c) at the actor's
    // position, at the target's bone `data->boneName` (SoundSignalTarget::getBonePosition and
    // updateBones), or at the actor's position plus the data's offset, keeps the voice in
    // entry->voice and holds it.
    (void)channel;
    (void)entry;
    (void)hash;
}

// 0x7100055da8
PlayParam::PlayParam(f32 fade, f32 delay, f32 volume, bool restart, s32 mode, u32 flags, s32 id)
    : m_Fade(0.0f), m_Delay(0.0f), m_Volume(1.0f), m_Restart(false), m_Mode(0), m_Flags(0x10001), m_Id(0),
      m_NoSlot(false), m_NoActor(false), m_Prepare(false), m_Count(0) {
    m_Fade = Fade(fade);
    m_Delay = delay;
    m_Volume = volume;
    m_Restart = restart;
    m_Mode = mode;
    m_Flags = flags;
    m_Id = id;
}

// FAKE: the original guards the initialisation of the null pointer (__cxa_guard_acquire).
// 0x7100055e70
const data::SoundSignalData* const* SoundSignal::GetDefaultData() {
    static const data::SoundSignalData* s_DefaultData = nullptr;
    return &s_DefaultData;
}

}  // namespace snd
