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
#include "snd/fnd/math.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/sound_signal_target.h"
#include "snd/target/base.h"
#include "snd/voice.h"

namespace snd {

namespace {

// The fade, in frames, of the sounds an anime's end stops.
const f32 ANIME_STOP_FADE = 33.0f;

// The output mode (IProxy) at which a channel plays its surround sounds.
const s32 OUTPUT_MODE_SURROUND = 2;

// FAKE: always_inline: main inlines it into StopLightAnime, StopEffectAnime and StopVoiceAnime
// (StopAnime has the body written out).
// Stops channel `index` of `channels` and forgets its data: its own voice (if it stops with the
// anime, or if `kill`), its trigger and action sets, its entries' voices and effect emitters. Clears
// the channel's bit in `mask`; the signal goes idle once no channel of any kind plays.
__attribute__((always_inline)) inline void StopChannel(SoundSignal* signal,
                                                       fnd::UniquePtr<SoundSignal::Channel>& channels, s32 index,
                                                       u32& mask, bool kill, f32 fade, const char* stopWarning,
                                                       const char* killWarning) {
    // The entries are reached through the array read again (main reloads it after the sets are destroyed).
    {
        SoundSignal::Channel& channel = channels.get()[index];
        if (channel.stopOnDestroy || kill) {
            Voice* voice = channel.voice.Get<Voice>();
            if (voice != nullptr && voice->IsActive()) {
                if (!kill) {
                    // TODO: IProxy slot 62 (0x1f0) prints the warning; declare it.
                    g_Proxy->Print(stopWarning, voice->m_Label);
                    voice->Stop(Fade(fade), false);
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
    }
    SoundSignal::Channel& channel = channels.get()[index];
    // The data pointer's address is taken here, before the loops: main keeps the channel's address
    // live (spilled) across them and clears `data` through it at the end, while the other fields are
    // addressed afresh (StopAnime, StopLightAnime, StopEffectAnime and StopVoiceAnime alike).
    const data::SoundSignalData*& channelData = channel.data;
    for (s32 i = 0; i < channel.entryCount; i++) {
        SoundSignal::Entry& entry = channel.entries[i];
        if (entry.data == nullptr || (!kill && !entry.data->stopWithAnime)) {
            continue;
        }
        Voice* voice = entry.voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            g_Proxy->Print(stopWarning, voice->m_Label);
            if (!kill) {
                voice->Stop(Fade(fade), false);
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
    channelData = nullptr;
    channel.frame = -1.0f;
    channel.voice.Invalidate();
    channel.stopOnDestroy = false;
    channel.entryCount = 0;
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
        signal->GetOwner()->ActivateSoundSignal(signal);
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
    : Obj(owner, name),
      m_Node(),
      m_Target(nullptr),
      m_Started(false),
      m_AnimeChannelCount(animeChannelCount),
      m_LightChannelCount(lightChannelCount) {
    m_LastFrame = 0;
    std::memset(m_LastLabel, 0, sizeof(m_LastLabel));
    std::memset(m_LastName, 0, sizeof(m_LastName));
    std::memset(m_AddName, 0, sizeof(m_AddName));
    m_Paused = false;
    m_Destroyed = false;
    m_KeepAlive = false;
    s32 ac = animeChannelCount;
    s32 chSize = sizeof(Channel);
    // FAKE: an empty asm hides `ac` and `chSize` from the optimiser and counts as a write to memory.
    asm volatile("" : "+r"(ac), "+r"(chSize) :: "memory");
    m_AnimeMask = 0;
    m_EffectAnimeMask = 0;
    m_VoiceAnimeMask = 0;
    m_LightAnimeMask = 0;
    m_CtrlNameCount = 0;
    for (s32 i = 0; i < CTRL_NAME_COUNT; i++) {
        m_CtrlNames[i] = 0;
    }
    m_State = 0;
    m_AnimeChannels.reset(static_cast<Channel*>(snd::Alloc(ac * static_cast<s64>(chSize), ALLOC_ALIGNMENT)));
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
        m_Owner->DestroyStoppedSoundSignal(this);
    }
}

// 0x7100050dec
void SoundSignal::Update() {
    Voice* voice = m_Voice.Get<Voice>();
    if (m_Destroyed && m_Target == nullptr && voice == nullptr) {
        // A destroyed signal stays until the sounds it leaves playing have ended.
        bool finished = true;
        for (s32 i = 0; i < m_AnimeChannelCount; i++) {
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
            m_Owner->StopSoundSignal(this);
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
        actor->SetPos(m_Target->getPosition());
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
                channel.voice.Invalidate();
            }
        }
        if (actor == nullptr || m_Paused || m_KeepAlive || !channel.stopOnDestroy) {
            continue;
        }
        f32 ax, ay, az;
        actor->GetPos(ax, ay, az);
        f32 lx, ly, lz;
        m_Owner->GetListenerHandle().Get<Listener>()->GetPos(lx, ly, lz);
        f32 distance = fnd::Distance(lx, ly, lz, ax, ay, az);
        if (distance > channel.range + 5.0f && voice != nullptr) {
            g_Proxy->Print("#SoundLibrary warning : SoundSignal AutoStop Out of range : %s\n", voice->m_Label);
            voice->Stop(Fade(0.0f), false);
            voice = nullptr;
            channel.voice.Invalidate();
        }
        if (distance < channel.range && voice == nullptr) {
            const char* name = m_Owner->MakeSoundSignalName(m_Target->getAnimeName(), channel.name, -1);
            u32 id = m_Owner->FindData(name);
            if ((id & Manager::ID_SIGNAL_DATA) == 0) {
                channel.voice =
                    m_Owner->PlayVoiceIndex(Handle(), m_Target->getName(), id, nullptr, m_Actor, PlayParam());
                if (Voice* played = channel.voice.Get<Voice>()) {
                    played->SetHold(true);
                    m_Target->notifyVoice(channel.voice, m_Actor);
                }
            }
        }
    }
}

// 0x7100051480
void SoundSignal::UpdateAnime() {
    Voice* signalVoice = m_Voice.Get<Voice>();
    bool isDisp = (signalVoice != nullptr) ? true : m_Target->isEnd();
    Actor* signalActor = m_Actor.Get<Actor>();
    if (m_Started) {
        signalActor->SetPos((signalVoice != nullptr) ? signalVoice->GetPos() : m_Target->getPosition());
    }

    for (s32 i = 0; i < m_AnimeChannelCount; i++) {
        Channel& channel = m_AnimeChannels[i];
        if (channel.data == nullptr) {
            continue;
        }

        if (!isDisp) {
            bool anyKeepOnHide = false;
            for (s32 j = 0; j < channel.entryCount; j++) {
                Entry& entry = channel.entries[j];
                bool keepOnHide = channel.data->m_Entries[j].keepOnHide;
                if (keepOnHide) {
                    anyKeepOnHide = true;
                }
                if (entry.data != nullptr && !entry.data->keepOnHide) {
                    if (Voice* entryVoice = entry.voice.Get<Voice>()) {
                        g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by hide : %s\n",
                                       entryVoice->m_Label);
                        entryVoice->Stop(Fade(0.0f), false);
                    }
                    if (!entry.data->keepData) {
                        entry.data = nullptr;
                    }
                    entry.voice.clear();
                }
            }
            if (m_EffectAnimeMask != 0) {
                bool anyFromActor = false;
                const data::SoundSignalEntryData* entryData = channel.data->m_Entries;
                for (s32 j = 0; j < channel.entryCount; j++, entryData++) {
                    if (entryData->fromActor) {
                        channel.entries[j].played = false;
                        anyFromActor = true;
                    }
                }
                if (anyFromActor) {
                    channel.frame = -1.0f;
                }
            }
            if (!anyKeepOnHide) {
                continue;
            }
        }

        for (s32 j = 0; j < channel.entryCount; j++) {
            Entry& entry = channel.entries[j];
            if (entry.data == nullptr) {
                continue;
            }
            Voice* entryVoice = entry.voice.Get<Voice>();
            if (entryVoice != nullptr && entryVoice->IsActive()) {
                continue;
            }
            if (!entry.data->keepData || m_KeepAlive) {
                entry.data = nullptr;
            }
            entry.voice.clear();
        }

        f32 curFrame;
        f32 prevFrame = channel.frame;
        f32 nextFrame;
        if (signalVoice != nullptr) {
            if (!signalVoice->IsStopping() || !signalVoice->IsActive() || signalVoice->IsEnvelopeRelease() ||
                signalVoice->IsEnvelopeStopped() || signalVoice->IsEnvelopeDone()) {
                continue;
            }
            // Milliseconds to frames.
            nextFrame = signalVoice->GetPlayTime(0) / 16.6666f;
            curFrame = nextFrame;
        } else if (m_Target->isEffect()) {
            nextFrame = prevFrame + g_Target->GetFrameCount();
            curFrame = nextFrame;
        } else {
            curFrame = m_Target->getAnimeFrame(i);
            nextFrame = m_Target->getAnimeSpeed(i);  // the end frame (sound_signal_target.h)
            if (curFrame > nextFrame) {
                curFrame = nextFrame;
            }
        }
        channel.frame = curFrame;

        if (m_Paused) {
            continue;
        }

        s32 prevI = static_cast<s32>(prevFrame);
        s32 curI = static_cast<s32>(curFrame);
        if (prevI != curI) {
            for (s32 j = 0; j < channel.entryCount; j++) {
                Entry& entry = channel.entries[j];
                if (entry.data == nullptr || entry.data->endFrame == 0 || entry.data->isRecordOnly) {
                    continue;
                }
                if (entry.data->endFrame > prevI && entry.data->endFrame <= curI) {
                    if (Voice* entryVoice = entry.voice.Get<Voice>()) {
                        g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by stop frame : %s\n",
                                       entryVoice->m_Label);
                        entryVoice->Stop(Fade(0.0f), false);
                    }
                    entry.data = nullptr;
                    entry.voice.Invalidate();
                    entry.played = false;
                    entry.looped = false;
                }
            }

            const data::SoundSignalData* data = channel.data;
            s32 entryCount = data->m_EntryCount;
            const data::SoundSignalEntryData* entryData = data->m_Entries;
            s32 nextI = static_cast<s32>(nextFrame);
            for (s32 j = 0; j < entryCount; j++) {
                // An entry without a voice leaves `entryData` where it is, as in main.
                if (entryData->voiceName == nullptr) {
                    continue;
                }
                do {
                    if (entryData->kind != 0) {
                        break;
                    }
                    Entry& entry = channel.entries[j];
                    bool due;
                    if (m_EffectAnimeMask != 0 && entryData->fromBone) {
                        if (entry.emitter == nullptr) {
                            entry.emitter = m_Target->createEffectEmitter(entryData->boneName);
                            entry.particleCount = 0;
                        }
                        if (entry.emitter == nullptr) {
                            due = false;
                        } else {
                            if (entryData->atOffset) {
                                due = entry.emitter->getChildParticleCount() > entry.particleCount;
                                entry.particleCount = entry.emitter->getChildParticleCount();
                            } else {
                                due = entry.emitter->getParticleCount() > entry.particleCount;
                                entry.particleCount = entry.emitter->getParticleCount();
                            }
                        }
                    } else {
                        if (!entry.played && entryData->frame == 0 && channel.active) {
                            due = true;
                        } else if (prevI > curI) {
                            due = (entryData->frame > prevI && entryData->frame <= nextI) ||
                                  (entryData->frame >= 0 && entryData->frame <= curI);
                        } else {
                            due = entryData->frame > prevI && entryData->frame <= curI;
                        }
                    }

                    if (!g_Proxy->IsMonoOutput()) {
                        if (entryData->console == 1) {
                            if (g_Proxy->GetOutputMode() == 2) {
                                due = false;
                            }
                        } else if (entryData->console == 2) {
                            if (g_Proxy->GetOutputMode() == 1) {
                                due = false;
                            }
                        }
                    }
                    bool blocked = false;
                    for (s32 k = 0; k < m_CtrlNameCount; k++) {
                        if (m_CtrlNames[k] == entryData->ctrlHash) {
                            blocked = true;
                            break;
                        }
                    }
                    if (blocked || !due) {
                        break;
                    }
                    if (entryData->isRecordOnly) {
                        char buf[0x40];
                        Sprintf(buf, sizeof(buf), "%s%s", entryData->voiceName, m_AddName);
                        m_LastFrame = 1;
                        std::strcpy(m_LastLabel, buf);
                        std::strcpy(m_LastName, entryData->voiceName);
                        break;
                    }
                    bool fromActor = entryData->fromActor;
                    bool played = entry.played;
                    if (fromActor) {
                        if (played) {
                            break;
                        }
                        entry.data = entryData;
                    } else {
                        entry.data = entryData;
                        if (played && !entryData->keepsPlaying) {
                            if (Voice* entryVoice = entry.voice.Get<Voice>()) {
                                if (entryVoice->IsActive()) {
                                    g_Proxy->Print(
                                        "#SoundLibrary warning : SoundSignal Stop by same playing : %s\n",
                                        entryVoice->m_Label);
                                    entryVoice->Stop(Fade(0.0f), false);
                                    entry.voice.Invalidate();
                                }
                            }
                        }
                    }
                    if (isDisp || entry.data->keepOnHide) {
                        PlayEntry(&channel, &entry, entryData);
                        if (entryData->eventFlagName != nullptr) {
                            if (!entry.effect.isValid()) {
                                entry.effect = evt::Manager::GetInstance()->GetFlag(entryData->eventFlagName);
                            }
                            if (evt::EventFlag* flag = entry.effect.Get<evt::EventFlag>()) {
                                flag->m_Value = entryData->eventFlagValue;
                            }
                        }
                    }
                    entry.played = true;
                } while (false);
                entryData++;
            }
            channel.active = false;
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
            const data::SoundSignalEntryData* entryData = entry.data;
            if (entryData->isDisabled || entryData->isRecordOnly) {
                continue;
            }
            if (entryData->fromBone) {
                if (signalVoice != nullptr) {
                    continue;
                }
                if (m_EffectAnimeMask != 0) {
                    if (entry.emitter == nullptr) {
                        continue;
                    }
                    if (entryData->atOffset) {
                        fnd::Vec3 pos = entry.emitter->getChildPosition();
                        entryVoice->SetPos(pos);
                    } else {
                        fnd::Vec3 pos = entry.emitter->getPosition();
                        entryVoice->SetPos(pos);
                    }
                } else {
                    fnd::Vec3 pos = m_Target->getBonePosition(entryData->boneName);
                    entryVoice->SetPos(pos);
                }
            } else if (!entryData->atOffset &&
                       (entryData->offsetX != 0.0f || entryData->offsetY != 0.0f || entryData->offsetZ != 0.0f)) {
                f32 x = 0.0f;
                f32 y = 0.0f;
                f32 z = 0.0f;
                if (signalActor != nullptr) {
                    signalActor->GetPos(x, y, z);
                }
                x += entryData->offsetX;
                y += entryData->offsetY;
                z += entryData->offsetZ;
                entryVoice->SetPos(x, y, z);
            }
        }

        if (!isDisp || m_KeepAlive) {
            continue;
        }
        bool surround = channel.surround;
        s32 mode = g_Proxy->GetOutputMode();
        if (surround ? (mode == 1) : (mode == 2)) {
            continue;
        }
        Listener* listener = m_Owner->GetListenerHandle(-1).Get<Listener>();
        // Declared outside the loop, as in UpdateLightAnime.
        f32 lx, ly, lz;
        for (s32 j = 0; j < channel.entryCount; j++) {
            Entry& entry = channel.entries[j];
            const data::SoundSignalEntryData* entryData = entry.data;
            if (entryData == nullptr) {
                continue;
            }
            if (!channel.stopOnDestroy && m_EffectAnimeMask == 0) {
                continue;
            }
            if (entryData->isDisabled || entryData->isRecordOnly || !entryData->keepData) {
                continue;
            }
            Voice* entryVoice = entry.voice.Get<Voice>();
            if (signalActor == nullptr) {
                continue;
            }
            if (entryVoice != nullptr) {
                entry.range = entryVoice->GetDistance();
            }
            f32 vx, vy, vz;
            signalActor->GetVelocity(vx, vy, vz);
            if (entry.looped) {
                Manager::ListenerParam param = m_Owner->GetListenerScale();
                lx = param.scale;
                ly = param.offsetY;
                lz = param.offsetZ;
            } else {
                listener->GetPos(lx, ly, lz);
            }
            f32 dist = fnd::Distance(lx, ly, lz, vx, vy, vz);
            if (dist > entry.range + 5.0f && entryVoice != nullptr) {
                g_Proxy->Print("#SoundLibrary warning : SoundSignal AutoStop Out of range : %s\n",
                               entryVoice->m_Label);
                entryVoice->Stop(Fade(0.0f), false);
                entryVoice = nullptr;
                entry.voice.Invalidate();
            }
            if (dist < entry.range && entryVoice == nullptr && entryData->fromActor) {
                PlayEntry(&channel, &entry, entryData);
                entry.played = true;
            }
        }
    }
}

// 0x7100052220
void SoundSignal::UpdateLightAnime() {
    bool isDisp = m_Target->isEnd();
    Actor* actor = m_Actor.Get<Actor>();
    if (m_Started) {
        actor->SetPos(m_Target->getPosition());
    }
    if (m_LightChannelCount < 1) {
        return;
    }
    if (!isDisp) {
        for (s32 i = 0; i < m_LightChannelCount; i++) {
            Channel& channel = m_LightChannels[i];
            if (channel.data == nullptr) {
                continue;
            }
            for (s32 j = 0; j < channel.entryCount; j++) {
                Entry& entry = channel.entries[j];
                if (entry.data == nullptr || entry.data->keepOnHide) {
                    continue;
                }
                if (Voice* voice = entry.voice.Get<Voice>()) {
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by light anime hide : %s\n",
                                   voice->m_Label);
                    voice->Stop(Fade(0.0f), false);
                }
                if (!entry.data->keepData) {
                    entry.data = nullptr;
                }
                entry.voice.Invalidate();
            }
        }
        return;
    }

    for (s32 i = 0; i < m_LightChannelCount; i++) {
        Channel& channel = m_LightChannels[i];
        if (channel.data == nullptr) {
            continue;
        }
        for (s32 j = 0; j < channel.entryCount; j++) {
            Entry& entry = channel.entries[j];
            if (entry.data == nullptr) {
                continue;
            }
            Voice* voice = entry.voice.Get<Voice>();
            if (voice != nullptr && voice->IsActive()) {
                continue;
            }
            if (!entry.data->keepData || m_KeepAlive) {
                entry.data = nullptr;
            }
            entry.voice.clear();
        }

        f32 curFrame;
        f32 prevFrame = channel.frame;
        f32 nextFrame;
        if (m_Target->isEffect()) {
            nextFrame = prevFrame + g_Target->GetFrameCount();
            curFrame = nextFrame;
        } else {
            curFrame = m_Target->getAnimeStartFrame(i);
            nextFrame = m_Target->getAnimeEndFrame(i);
            if (curFrame > nextFrame) {
                curFrame = nextFrame;
            }
        }
        channel.frame = curFrame;

        if (m_Paused) {
            continue;
        }

        s32 prevI = static_cast<s32>(prevFrame);
        s32 curI = static_cast<s32>(curFrame);
        if (prevI != curI) {
            for (s32 j = 0; j < channel.entryCount; j++) {
                Entry& entry = channel.entries[j];
                if (entry.data == nullptr || entry.data->endFrame == 0 || entry.data->isRecordOnly) {
                    continue;
                }
                if (entry.data->endFrame > prevI && entry.data->endFrame <= curI) {
                    if (Voice* voice = entry.voice.Get<Voice>()) {
                        g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by light anime stop frame : %s\n",
                                       voice->m_Label);
                        voice->Stop(Fade(0.0f), false);
                    }
                    entry.data = nullptr;
                    entry.voice.Invalidate();
                    entry.played = false;
                    entry.looped = false;
                }
            }

            const data::SoundSignalData* data = channel.data;
            s32 entryCount = data->m_EntryCount;
            const data::SoundSignalEntryData* entryData = data->m_Entries;
            s32 nextI = static_cast<s32>(nextFrame);
            for (s32 j = 0; j < entryCount; j++, entryData++) {
                if (entryData->kind != 0) {
                    continue;
                }
                Entry& entry = channel.entries[j];
                bool due;
                if (!entry.played && entryData->frame == 0 && channel.active) {
                    due = true;
                } else if (prevI > curI) {
                    due = (entryData->frame > prevI && entryData->frame <= nextI) ||
                          (entryData->frame >= 0 && entryData->frame <= curI);
                } else {
                    due = entryData->frame > prevI && entryData->frame <= curI;
                }

                if (!g_Proxy->IsMonoOutput()) {
                    s32 console = entryData->console;
                    if (console == 2) {
                        if (g_Proxy->GetOutputMode() == 1) {
                            due = false;
                        }
                    } else if (console == 1) {
                        if (g_Proxy->GetOutputMode() == 2) {
                            due = false;
                        }
                    }
                }
                // FAKE: the control names are checked out of line, after the playing code: main tests the
                // count against 0 (`cmp #0; b.le`), so the loop's blocks do not follow the test directly.
                // UpdateAnime has the plain loop.
                if (m_CtrlNameCount > 0) {
                    goto checkCtrlNames;
                }
            play: {
                if (!due) {
                    continue;
                }
                if (entryData->isRecordOnly) {
                    char buf[0x40];
                    Sprintf(buf, sizeof(buf), "%s%s", entryData->voiceName, m_AddName);
                    m_LastFrame = 1;
                    std::strcpy(m_LastLabel, buf);
                    std::strcpy(m_LastName, entryData->voiceName);
                    continue;
                }
                bool fromActor = entryData->fromActor;
                bool played = entry.played;
                if (fromActor) {
                    if (played) {
                        continue;
                    }
                    entry.data = entryData;
                } else {
                    entry.data = entryData;
                    if (played && !entryData->keepsPlaying) {
                        if (Voice* voice = entry.voice.Get<Voice>()) {
                            if (voice->IsActive()) {
                                g_Proxy->Print(
                                    "#SoundLibrary warning : SoundSignal Stop by light anime same playing : %s\n",
                                    voice->m_Label);
                                voice->Stop(Fade(0.0f), false);
                                entry.voice.Invalidate();
                            }
                        }
                    }
                }
                PlayEntry(&channel, &entry, entryData);
                entry.played = true;
            }
                continue;

            checkCtrlNames: {
                u32 ctrlHash = entryData->ctrlHash;
                for (s32 k = 0; k < m_CtrlNameCount; k++) {
                    if (m_CtrlNames[k] == ctrlHash) {
                        due = false;
                        break;
                    }
                }
                goto play;
            }
            }
            channel.active = false;
        }

        for (s32 j = 0; j < channel.entryCount; j++) {
            Entry& entry = channel.entries[j];
            if (entry.data == nullptr) {
                continue;
            }
            Voice* voice = entry.voice.Get<Voice>();
            if (voice == nullptr) {
                continue;
            }
            const data::SoundSignalEntryData* entryData = entry.data;
            if (entryData->isDisabled || entryData->isRecordOnly) {
                continue;
            }
            if (entryData->fromBone) {
                voice->SetPos(m_Target->getBonePosition(entryData->boneName));
            } else if (!entryData->atOffset &&
                       (entryData->offsetX != 0.0f || entryData->offsetY != 0.0f || entryData->offsetZ != 0.0f)) {
                f32 x = 0.0f;
                f32 y = 0.0f;
                f32 z = 0.0f;
                if (actor != nullptr) {
                    actor->GetPos(x, y, z);
                }
                x += entryData->offsetX;
                y += entryData->offsetY;
                z += entryData->offsetZ;
                voice->SetPos(x, y, z);
            }
        }

        bool surround = channel.surround;
        s32 mode = g_Proxy->GetOutputMode();
        if ((surround ? (mode == 1) : (mode == 2)) || m_KeepAlive) {
            continue;
        }

        Listener* listener = m_Owner->GetListenerHandle(-1).Get<Listener>();
        // Declared outside the loop: main has a block of its own on the way out of it.
        f32 lx, ly, lz;
        for (s32 j = 0; j < channel.entryCount; j++) {
            Entry& entry = channel.entries[j];
            const data::SoundSignalEntryData* entryData = entry.data;
            if (entryData == nullptr || !channel.stopOnDestroy) {
                continue;
            }
            if (entryData->isDisabled || entryData->isRecordOnly || !entryData->keepData) {
                continue;
            }
            Voice* voice = entry.voice.Get<Voice>();
            if (actor == nullptr) {
                continue;
            }
            if (voice != nullptr) {
                entry.range = voice->GetDistance();
            }
            f32 ax, ay, az;
            actor->GetVelocity(ax, ay, az);
            if (entry.looped) {
                Manager::ListenerParam param = m_Owner->GetListenerScale();
                lx = param.scale;
                ly = param.offsetY;
                lz = param.offsetZ;
            } else {
                listener->GetPos(lx, ly, lz);
            }
            f32 dist = fnd::Distance(lx, ly, lz, ax, ay, az);
            if (dist > entry.range + 5.0f && voice != nullptr) {
                g_Proxy->Print("#SoundLibrary warning : SoundSignal AutoStop Out of range : %s\n", voice->m_Label);
                voice->Stop(Fade(0.0f), false);
                voice = nullptr;
                entry.voice.Invalidate();
            }
            if (dist < entry.range && voice == nullptr && entryData->fromActor) {
                PlayEntry(&channel, &entry, entryData);
            }
        }
    }
}

// 0x7100052c88
void SoundSignal::StopAnimeAll(SoundSignal* signal, f32 fade, bool kill) {
    if (signal->m_AnimeMask != 0) {
        for (s32 i = 0; i < signal->m_AnimeChannelCount; i++) {
            StopAnime(signal, i, kill, fade);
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
            Entry& entry = channel.entries[j];
            if (entry.emitter != nullptr && m_Target != nullptr) {
                m_Target->destroyEffectEmitter(entry.emitter);
                entry.emitter = nullptr;
            }
        }
    }
    for (s32 i = 0; i < m_LightChannelCount; i++) {
        Channel& channel = m_LightChannels[i];
        if (channel.entries == nullptr) {
            continue;
        }
        for (s32 j = 0; j < channel.entryCount; j++) {
            Entry& entry = channel.entries[j];
            if (entry.emitter != nullptr && m_Target != nullptr) {
                m_Target->destroyEffectEmitter(entry.emitter);
                entry.emitter = nullptr;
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
    if (name == nullptr) {
        name = "";
    }
    std::strcpy(signal->m_AddName, name);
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
    Channel* channels = signal->m_AnimeChannels.get();
    Channel& channel = channels[index];
    // FAKE: as in StartLightAnime, main takes the address of channel.data before the stop call.
    const data::SoundSignalData*& channelData = channel.data;
    StopAnime(signal, index, false, ANIME_STOP_FADE);
    signal->m_Target = target;
    if (signal->m_Started) {
        signal->m_Actor.Get<Actor>()->SetPos(signal->m_Target->getPosition());
    }
    channelData = nullptr;
    const char* signalName = signal->m_Owner->MakeSoundSignalName(signal->m_Target->getAnimeName(), name, -1);
    u32 id = signal->m_Owner->FindSoundSignalData(signalName);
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
            channel.voice = signal->m_Owner->PlayVoiceIndex(Handle(), signal->m_Target->getAnimeName(), id, nullptr,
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
    channel.stopOnDestroy = signal->m_Target->isVisible(index);
    channel.active = true;
    signal->m_AnimeMask |= 1u << (index & 0x1f);
    signal->m_Owner->ReleaseSoundSignal(signal);
}

// 0x71000533f4
void SoundSignal::StopAnime(SoundSignal* signal, s32 index, bool kill, f32 fade) {
    if (index >= signal->m_AnimeChannelCount || signal->m_AnimeMask == 0) {
        return;
    }
    // StopChannel written out: main optimises this body within StopAnime only once (the emitter loop
    // reloads the entries in its latch; through the helper they are reloaded after the call), and
    // clears entryCount first. The entries are reached through the array read again (main reloads it
    // after the sets are destroyed).
    {
        SoundSignal::Channel& channel = signal->m_AnimeChannels.get()[index];
        if (channel.stopOnDestroy || kill) {
            Voice* voice = channel.voice.Get<Voice>();
            if (voice != nullptr && voice->IsActive()) {
                if (!kill) {
                    // TODO: IProxy slot 62 (0x1f0) prints the warning; declare it.
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by destory anime : %s\n",
                                   voice->m_Label);
                    voice->Stop(Fade(fade), false);
                } else {
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Kill by destory anime : %s\n",
                                   voice->m_Label);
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
    }
    SoundSignal::Channel& channel = signal->m_AnimeChannels.get()[index];
    // The data pointer's address is taken here, before the loops: main keeps the channel's address
    // live (spilled) across them and clears `data` through it at the end, while the other fields are
    // addressed afresh (StopAnime, StopLightAnime, StopEffectAnime and StopVoiceAnime alike).
    const data::SoundSignalData*& channelData = channel.data;
    for (s32 i = 0; i < channel.entryCount; i++) {
        SoundSignal::Entry& entry = channel.entries[i];
        if (entry.data == nullptr || (!kill && !entry.data->stopWithAnime)) {
            continue;
        }
        Voice* voice = entry.voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by destory anime : %s\n", voice->m_Label);
            if (!kill) {
                voice->Stop(Fade(fade), false);
            } else {
                voice->Kill();
            }
            entry.voice.clear();
        }
    }
    if (channel.entries != nullptr) {
        for (s32 i = 0; i < channel.entryCount; i++) {
            if (channel.entries[i].emitter != nullptr && signal->m_Target != nullptr) {
                signal->m_Target->destroyEffectEmitter(channel.entries[i].emitter);
            }
        }
        SoundSignal::Entry* entries = channel.entries;
        channel.entries = nullptr;
        if (entries != nullptr) {
            snd::Free(entries);
        }
    }
    channel.entryCount = 0;
    channelData = nullptr;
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
    signal->m_AnimeMask &= ~(1u << (index & 0x1f));
    if (signal->m_AnimeMask == 0 && signal->m_EffectAnimeMask == 0 && signal->m_LightAnimeMask == 0 &&
        signal->m_VoiceAnimeMask == 0) {
        signal->GetOwner()->ActivateSoundSignal(signal);
    }
    signal->m_Paused = false;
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
    Channel* channels = signal->m_LightChannels.get();
    Channel& channel = channels[index];
    // FAKE: main takes the address of channel.data before the stop call, so the channel's address
    // is computed there; through `channel.data` later the address is rebuilt after the if.
    const data::SoundSignalData*& channelData = channel.data;
    StopLightAnime(signal, index, false);
    signal->m_Target = target;
    if (signal->m_Started) {
        signal->m_Actor.Get<Actor>()->SetPos(signal->m_Target->getPosition());
    }
    channelData = nullptr;
    const char* signalName = signal->m_Owner->MakeSoundSignalLoopName(signal->m_Target->getAnimeName(), name, -1);
    u32 id = signal->m_Owner->FindSoundSignalData(signalName);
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
            channel.voice = signal->m_Owner->PlayVoiceIndex(Handle(), signal->m_Target->getAnimeName(), id, nullptr,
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
    channel.stopOnDestroy = signal->m_Target->isVisible(index);
    channel.active = true;
    signal->m_LightAnimeMask |= 1u << (index & 0x1f);
    signal->m_Owner->ReleaseSoundSignal(signal);
}

// 0x7100053d1c
void SoundSignal::StopLightAnime(SoundSignal* signal, s32 index, bool kill) {
    if (index >= signal->m_LightChannelCount || signal->m_LightAnimeMask == 0) {
        return;
    }
    // StopChannel written out as in StopAnime (the emitter loop reloads the entries in its latch,
    // entryCount is cleared first).
    {
        SoundSignal::Channel& channel = signal->m_LightChannels.get()[index];
        if (channel.stopOnDestroy || kill) {
            Voice* voice = channel.voice.Get<Voice>();
            if (voice != nullptr && voice->IsActive()) {
                if (!kill) {
                    // TODO: IProxy slot 62 (0x1f0) prints the warning; declare it.
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by destory light anime : %s\n",
                                   voice->m_Label);
                    voice->Stop(Fade(ANIME_STOP_FADE), false);
                } else {
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Kill by destory light anime : %s\n",
                                   voice->m_Label);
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
    }
    SoundSignal::Channel& channel = signal->m_LightChannels.get()[index];
    // The data pointer's address is taken here, before the loops: main keeps the channel's address
    // live (spilled) across them and clears `data` through it at the end, while the other fields are
    // addressed afresh (StopAnime, StopLightAnime, StopEffectAnime and StopVoiceAnime alike).
    const data::SoundSignalData*& channelData = channel.data;
    for (s32 i = 0; i < channel.entryCount; i++) {
        SoundSignal::Entry& entry = channel.entries[i];
        if (entry.data == nullptr || (!kill && !entry.data->stopWithAnime)) {
            continue;
        }
        Voice* voice = entry.voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by destory light anime : %s\n", voice->m_Label);
            if (!kill) {
                voice->Stop(Fade(ANIME_STOP_FADE), false);
            } else {
                voice->Kill();
            }
            entry.voice.clear();
        }
    }
    if (channel.entries != nullptr) {
        for (s32 i = 0; i < channel.entryCount; i++) {
            if (channel.entries[i].emitter != nullptr && signal->m_Target != nullptr) {
                signal->m_Target->destroyEffectEmitter(channel.entries[i].emitter);
            }
        }
        SoundSignal::Entry* entries = channel.entries;
        channel.entries = nullptr;
        if (entries != nullptr) {
            snd::Free(entries);
        }
    }
    channel.entryCount = 0;
    channelData = nullptr;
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
    signal->m_LightAnimeMask &= ~(1u << (index & 0x1f));
    if (signal->m_AnimeMask == 0 && signal->m_EffectAnimeMask == 0 && signal->m_LightAnimeMask == 0 &&
        signal->m_VoiceAnimeMask == 0) {
        signal->GetOwner()->ActivateSoundSignal(signal);
    }
    signal->m_Paused = false;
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
    const char* label = signal->m_Owner->MakeSoundSignalName(name);
    u32 id = signal->m_Owner->FindSoundSignalData(label);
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
            channel.voice = signal->m_Owner->PlayVoiceIndex(Handle(), name, id, nullptr, signal->m_Actor,
                                                            PlayParam());
            if (Voice* voice = channel.voice.Get<Voice>()) {
                voice->SetHold(true);
            }
        }
    }
    // Kept (possibly original): branch hint: main places the release block after the return and repeats the
    // isValid test after the data and voice paths.
    if (__builtin_expect(!channel.voice.isValid() && channel.data == nullptr, 0)) {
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
    // StopChannel written out as in StopAnime (the emitter loop reloads the entries in its latch,
    // entryCount is cleared first).
    {
        SoundSignal::Channel& channel = signal->m_AnimeChannels.get()[index];
        if (channel.stopOnDestroy || kill) {
            Voice* voice = channel.voice.Get<Voice>();
            if (voice != nullptr && voice->IsActive()) {
                if (!kill) {
                    // TODO: IProxy slot 62 (0x1f0) prints the warning; declare it.
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by destory effect anime : %s\n",
                                   voice->m_Label);
                    voice->Stop(Fade(ANIME_STOP_FADE), false);
                } else {
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Kill by destory effect anime : %s\n",
                                   voice->m_Label);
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
    }
    SoundSignal::Channel& channel = signal->m_AnimeChannels.get()[index];
    // The data pointer's address is taken here, before the loops: main keeps the channel's address
    // live (spilled) across them and clears `data` through it at the end, while the other fields are
    // addressed afresh (StopAnime, StopLightAnime, StopEffectAnime and StopVoiceAnime alike).
    const data::SoundSignalData*& channelData = channel.data;
    for (s32 i = 0; i < channel.entryCount; i++) {
        SoundSignal::Entry& entry = channel.entries[i];
        if (entry.data == nullptr || (!kill && !entry.data->stopWithAnime)) {
            continue;
        }
        Voice* voice = entry.voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by destory effect anime : %s\n", voice->m_Label);
            if (!kill) {
                voice->Stop(Fade(ANIME_STOP_FADE), false);
            } else {
                voice->Kill();
            }
            entry.voice.clear();
        }
    }
    if (channel.entries != nullptr) {
        for (s32 i = 0; i < channel.entryCount; i++) {
            if (channel.entries[i].emitter != nullptr && signal->m_Target != nullptr) {
                signal->m_Target->destroyEffectEmitter(channel.entries[i].emitter);
            }
        }
        SoundSignal::Entry* entries = channel.entries;
        channel.entries = nullptr;
        if (entries != nullptr) {
            snd::Free(entries);
        }
    }
    channel.entryCount = 0;
    channelData = nullptr;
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
    signal->m_EffectAnimeMask &= ~(1u << (index & 0x1f));
    if (signal->m_AnimeMask == 0 && signal->m_EffectAnimeMask == 0 && signal->m_LightAnimeMask == 0 &&
        signal->m_VoiceAnimeMask == 0) {
        signal->GetOwner()->ActivateSoundSignal(signal);
    }
    signal->m_Paused = false;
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
    if (signal->m_Started) {
        signal->m_Actor.Get<Actor>()->SetPos(voice->GetPos());
    }
    channel.data = nullptr;
    const char* effectName = signal->m_Owner->MakeEffectSignalName(name);
    u32 id = signal->m_Owner->FindSoundSignalData(effectName);
    if (id != ~0u && (id & Manager::DATA_SIGNAL) != 0) {
        const data::SoundSignalData* data = data::GetSoundSignalData(id, false);
        channel.data = data;
        signal->SetVoiceAnimeData(voice, data);
        channel.frame = -1.0f;
        signal->m_LastFrame = 0;
        signal->m_LastLabel[0] = '\0';
        signal->m_LastName[0] = '\0';
    }
    if (channel.data == nullptr) {
        if (signal->m_VoiceAnimeMask != 0) {
            for (s32 i = 0; i < signal->m_AnimeChannelCount; i++) {
                StopVoiceAnime(signal, i, false);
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
    channel.stopOnDestroy = false;
    channel.active = true;
    channel.SetData(channel.data);
    signal->m_Voice = Handle(voice);
    signal->m_VoiceAnimeMask |= 1;
    signal->m_Owner->ReleaseSoundSignal(signal);
}

// 0x7100054ee8
void SoundSignal::StopVoiceAnime(SoundSignal* signal, s32 index, bool kill) {
    if (index >= signal->m_AnimeChannelCount || signal->m_VoiceAnimeMask == 0) {
        return;
    }
// StopChannel written out as in StopAnime (the emitter loop reloads the entries in its latch,
    // entryCount is cleared first).
    {
        SoundSignal::Channel& channel = signal->m_AnimeChannels.get()[index];
        if (channel.stopOnDestroy || kill) {
            Voice* voice = channel.voice.Get<Voice>();
            if (voice != nullptr && voice->IsActive()) {
                if (!kill) {
                    // TODO: IProxy slot 62 (0x1f0) prints the warning; declare it.
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by destory voice anime : %s\n",
                                   voice->m_Label);
                    voice->Stop(Fade(ANIME_STOP_FADE), false);
                } else {
                    g_Proxy->Print("#SoundLibrary warning : SoundSignal Kill by destory voice anime : %s\n",
                                   voice->m_Label);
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
    }
    SoundSignal::Channel& channel = signal->m_AnimeChannels.get()[index];
    // The data pointer's address is taken here, before the loops: main keeps the channel's address
    // live (spilled) across them and clears `data` through it at the end, while the other fields are
    // addressed afresh (StopAnime, StopLightAnime, StopEffectAnime and StopVoiceAnime alike).
    const data::SoundSignalData*& channelData = channel.data;
    for (s32 i = 0; i < channel.entryCount; i++) {
        SoundSignal::Entry& entry = channel.entries[i];
        if (entry.data == nullptr || (!kill && !entry.data->stopWithAnime)) {
            continue;
        }
        Voice* voice = entry.voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by destory voice anime : %s\n", voice->m_Label);
            if (!kill) {
                voice->Stop(Fade(ANIME_STOP_FADE), false);
            } else {
                voice->Kill();
            }
            entry.voice.clear();
        }
    }
    if (channel.entries != nullptr) {
        for (s32 i = 0; i < channel.entryCount; i++) {
            if (channel.entries[i].emitter != nullptr && signal->m_Target != nullptr) {
                signal->m_Target->destroyEffectEmitter(channel.entries[i].emitter);
            }
        }
        SoundSignal::Entry* entries = channel.entries;
        channel.entries = nullptr;
        if (entries != nullptr) {
            snd::Free(entries);
        }
    }
    channel.entryCount = 0;
    channelData = nullptr;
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
    signal->m_VoiceAnimeMask &= ~(1u << (index & 0x1f));
    if (signal->m_AnimeMask == 0 && signal->m_EffectAnimeMask == 0 && signal->m_LightAnimeMask == 0 &&
        signal->m_VoiceAnimeMask == 0) {
        signal->GetOwner()->ActivateSoundSignal(signal);
    }
    signal->m_Paused = false;
}

// 0x710005537c
void SoundSignal::SetAnimeFrame(SoundSignal* signal, s32 index, f32 frame) {
    if (index >= signal->m_AnimeChannelCount) {
        return;
    }
    Channel* channels = signal->m_AnimeChannels.get();
    Channel& channel = channels[index];
    if (frame != 0.0f || channel.frame != -1.0f) {
        channel.frame = frame;
    }
    if (frame < 0.0f && channel.data != nullptr) {
        // Going back: the entries play again. The test reads the first entry's kind for every
        // entry, as the original does.
        s32 count = channel.data->m_EntryCount;
        const data::SoundSignalEntryData* first = channel.data->m_Entries;
        for (s32 i = 0; i < count; i++) {
            if (first->kind != 0) {
                continue;
            }
            Entry& entry = channel.entries[i];
            entry.played = false;
            if (entry.voice.isValid()) {
                entry.voice.Get<Voice>()->Kill();
                entry.voice.Invalidate();
            }
        }
        channel.active = true;
    }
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
        Channel* channels = signal->m_AnimeChannels.get();
        Voice* voice = channels[i].voice.Get<Voice>();
        if (voice != nullptr && voice->IsActive()) {
            g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by stop : %s\n", voice->m_Label);
            voice->Stop(Fade(fade), false);
            channels[i].voice.clear();
        }
        Channel& channel = signal->m_AnimeChannels.get()[i];
        for (s32 j = 0; j < channel.entryCount; j++) {

            Entry& entry = channel.entries[j];
            if (entry.data == nullptr) {
                continue;
            }
            Voice* entryVoice = entry.voice.Get<Voice>();
            if (entryVoice != nullptr && entryVoice->IsActive()) {
                g_Proxy->Print("#SoundLibrary warning : SoundSignal Stop by stop : %s\n", entryVoice->m_Label);
                entryVoice->Stop(Fade(fade), false);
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
    if (on) {
        if (signal->m_CtrlNameCount < CTRL_NAME_COUNT) {
            signal->m_CtrlNames[signal->m_CtrlNameCount] = hash;
            signal->m_CtrlNameCount++;
        }
        return;
    }
    s32 count = signal->m_CtrlNameCount;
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
}

// 0x71000557c4
void SoundSignal::PlayEntry(Channel* channel, Entry* entry, const data::SoundSignalEntryData* data) {
    const char* name = data->voiceName;
    if (name != nullptr) {
        u32 hash = data->voiceHash;
        char buffer[0x40];
        if (m_AddName[0] != '\0') {
            // The voice with the added name, if there is one.
            Sprintf(buffer, sizeof(buffer), "%s%s", name, m_AddName);
            if (m_Owner->FindData(buffer) != ~0u) {
                name = buffer;
                hash = fnd::CalcCrc32(buffer, 0);
            }
        }
        // Names starting with "__" are not played.
        if (name[0] != '_' || name[1] != '_') {
            Actor* actor = m_Actor.Get<Actor>();
            if (data->isDisabled) {
                PlayParam param(0.0f, 0.0f, 1.0f, false, 0, 0x10001, 0);
                entry->voice = m_Owner->PlayVoice(Handle(), channel->name, name, hash, nullptr, Handle(), param, Handle());
            } else if (data->fromBone) {
                f32 x = 0.0f;
                f32 y = 0.0f;
                f32 z = 0.0f;
                // FAKE: branch weight: main lays the bone arm out after the offset arm.
                if (m_VoiceAnimeMask == 0 && __builtin_expect_with_probability(m_EffectAnimeMask == 0, 1, 0.2) &&
                    m_Target != nullptr) {
                    fnd::Vec3 pos = m_Target->getBonePosition(data->boneName);
                    x = pos.x;
                    y = pos.y;
                    z = pos.z;
                    m_Target->update();
                } else if (actor != nullptr) {
                    actor->GetPos(x, y, z);
                }
                PlayParam param(0.0f, 0.0f, 1.0f, false, 0, 0x10001, 0);
                entry->voice = m_Owner->PlayVoicePos(Handle(), channel->name, name, hash, x, y, z, nullptr, param);
            } else if (__builtin_expect_with_probability(data->atOffset, 1, 0.757)) {
                // FAKE: branch weight: main lays the shared PlayVoicePos call out after this arm.
                PlayParam param(0.0f, 0.0f, 1.0f, false, 0, 0x10001, 0);
                entry->voice = m_Owner->PlayVoicePos(Handle(), channel->name, name, hash,
                                                     data->offsetX, data->offsetY, data->offsetZ, nullptr, param);
            } else if (data->offsetX == 0.0f && data->offsetY == 0.0f && data->offsetZ == 0.0f) {
                PlayParam param(0.0f, 0.0f, 1.0f, false, 0, 0x10001, 0);
                entry->voice = m_Owner->PlayVoice(Handle(), channel->name, name, hash, nullptr, m_Actor, param, Handle());
            } else {
                f32 x = 0.0f;
                f32 y = 0.0f;
                f32 z = 0.0f;
                if (actor != nullptr) {
                    actor->GetPos(x, y, z);
                }
                x += data->offsetX;
                y += data->offsetY;
                z += data->offsetZ;
                PlayParam param(0.0f, 0.0f, 1.0f, false, 0, 0x10001, 0);
                entry->voice = m_Owner->PlayVoicePos(Handle(), channel->name, name, hash, x, y, z, nullptr, param);
            }
        }
        if (Voice* played = entry->voice.Get<Voice>()) {
            entry->range = played->GetDistance();
            entry->looped = played->m_SetUp;
            played->SetHold(true);
            if (m_Target != nullptr) {
                m_Target->notifyVoice(entry->voice, m_Actor);
            }
        } else {
            entry->range = m_Owner->m_DefaultLength;
        }
    }
    if (!channel->triggerSet.isValid() && data->triggerSetName != nullptr) {
        channel->triggerSet = m_Owner->m_TriggerManager->CreateTriggerSet(data->triggerSetName, nullptr);
    }
    if (!channel->actionSet.isValid() && data->actionSetName != nullptr) {
        channel->actionSet = m_Owner->m_ActionManager->CreateActionSet(data->actionSetName, nullptr);
    }
}

}  // namespace snd
