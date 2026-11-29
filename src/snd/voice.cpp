#include "snd/voice.h"

#include <stdlib.h>

#include "snd/actor.h"
#include "snd/effect_signal.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/seq_voice.h"
#include "snd/slot.h"
#include "snd/sound_signal.h"
#include "snd/stream_cache.h"
#include "snd/target/base.h"
#include "snd/target/base_nx.h"

namespace snd {

// The voice and actor a handle names, or null.
static inline Voice* GetVoice(Handle& handle) { return handle.Get<Voice>(); }

// 0x710005ab60
Voice::~Voice() {
    if (SoundSignal* signal = m_Signal.Get<SoundSignal>()) {
        SoundSignal::Destroy(signal);
    }
    // Gives the event flag its data names back the value the voice added to it.
    Handle flagHandle = evt::Manager::GetInstance()->GetFlag(m_Data->m_SignalName);
    if (evt::EventFlag* flag = flagHandle.Get<evt::EventFlag>()) {
        switch (m_Data->m_SignalOffsetMode) {
        case 1:
            flag->m_Value -= m_Data->m_SignalOffset;
            break;
        case 2:
            flag->m_Value += m_Data->m_SignalOffset;
            break;
        }
    }
    if (m_Sound != nullptr && m_Sound->IsAttached()) {
        m_Sound->Stop(0);
        m_Sound->Detach();
    }
    if (m_StartInfo != nullptr) {
        target::g_Target->DestroyStartInfo(m_StartInfo);
        m_StartInfo = nullptr;
    }
    if (m_StreamCache != nullptr) {
        m_StreamCache->m_Release = true;
        m_StreamCache = nullptr;
    }
    if (m_OwnsActor && m_Actor.isValid()) {
        m_Owner->ReleaseActor(m_Actor, false);
        m_Actor.clear();
    }
    if (m_Data != nullptr) {
        m_Owner->m_VoiceBuffers.Free(m_Data);
        m_Data = nullptr;
    }
    if (m_Sound != nullptr) {
        target::g_Target->DestroySoundHandle(m_Sound);
        m_Sound = nullptr;
    }
    if (m_EffectSignal.isValid()) {
        m_Owner->m_TriggerManager->DestroyTriggerSet(m_EffectSignal);
        m_EffectSignal.clear();
    }
    if (m_Event.isValid()) {
        m_Owner->m_ActionManager->DestroyActionSet(m_Event);
        m_Event.clear();
    }
}

// 0x710005ae00: the deleting destructor of Voice, from the one above.

// 0x710005ae74
void Voice::Release() { m_Slot.Get<Slot>()->RemoveVoice(this); }

// 0x710005aea8
void Voice::Update() { UpdateVoice(false); }

// 0x710005aeb8
void Voice::ReleaseIfStopped() {
    if (m_Stopped) {
        Release();
    }
}

// 0x710005aed0
void Voice::UpdateParam(f32 frames) {
    if (m_Stopped || m_State == VOICE_STATE_CREATED || m_WaitStart || !m_Prepared) {
        return;
    }
    if (!IsEnvelopeRelease() && !IsEnvelopeStopped() && !IsEnvelopeDone() &&
        m_Data->m_MaxTime >= 0.0f) {
        f32 played = GetPlayFrames();
        f32 limit = m_Data->m_MaxTime / g_Proxy->GetFrameMilliSeconds();
        if (played >= limit) {
            m_TimeOver = true;
            StopRelease(0.0f, false);
            return;
        }
    }
    UpdateAfterDelay(frames);
    if (m_Sound != nullptr) {
        m_Sound->Update();
    }
    m_EventVolume.Update(frames);
}

// 0x710005b000
void Voice::StopRelease(f32 time, bool force) {
    if (m_State <= VOICE_STATE_PREPARED) {
        if (m_Stopped) {
            return;
        }
        m_Parent.clear();
        m_Link.clear();
        m_Stopped = true;
        m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_DONE;
        if (m_Sound != nullptr && m_Sound->IsAttached()) {
            m_Sound->Stop(0.0f / g_Proxy->GetFrameMilliSeconds());
        }
        return;
    }
    if (m_Stopped || IsEnvelopeRelease() || IsEnvelopeStopped() || IsEnvelopeDone()) {
        return;
    }
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_RELEASE;
    if (!force) {
        f32 frames = time / g_Proxy->GetFrameMilliSeconds();
        f32 release = m_Data->m_ReleaseTime / g_Proxy->GetFrameMilliSeconds();
        if (frames <= release) {
            return;
        }
    }
    m_Envelope.SetRelease(time);
}

// 0x710005b174
void Voice::RequestUpdate() {
    if (m_Stopped) {
        return;
    }
    if (m_Prepared) {
        target::g_Target->UpdateVoice(this);
    }
}

// 0x710005b1a4
bool Voice::UpdateVoice(bool start) {
    if (m_Owner == nullptr || m_Stopped) {
        return false;
    }
    if (m_Invalid || (m_HasParent && !m_Parent.isValid())) {
        StopNow();
        return false;
    }
    m_UpdateRequested = false;

    // Follows the actor: its position, or its velocity path.
    Actor* actor = m_Actor.Get<Actor>();
    if (!m_UseVelocity) {
        if (!m_Data->IsOption(data::VoiceBuffer::OPTION_FIXED_POSITION)) {
            if (actor != nullptr) {
                if (!m_OwnsActor || m_ForcePosition || actor->m_Following) {
                    SetPos(actor->GetPos());
                } else {
                    actor->GetPosTo(&m_Pos);
                }
            }
        } else {
            if (actor != nullptr && (!m_OwnsActor || actor->m_Following)) {
                SetPos(actor->GetPos());
            }
            m_Owner->UpdateFixedPosition();
        }
    } else {
        if (actor == nullptr) {
            SetVelocity(GetPos());
        } else {
            if (!m_OwnsActor || actor->m_Following) {
                SetPos(actor->GetPos());
            }
            SetVelocity(actor->GetVelocity());
        }
        m_Owner->UpdateVelocity(this);
    }
    if (EffectSignal* signal = m_EffectSignal.Get<EffectSignal>()) {
        signal->SetPos(GetPos());
    }
    evt::Event* event = m_Event.Get<evt::Event>();
    if (event != nullptr) {
        event->SetPos(GetPos());
    }

    if (start && GetDelay() <= 0.0f) {
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_AUTO_STOP) && AutoStopOutOfRange()) {
            return false;
        }
        if (!IsSlotActive()) {
            StopNow();
            return false;
        }
    }

    // Steps through the play states as far as they go this frame.
    switch (m_State) {
    case VOICE_STATE_CREATED:
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_STREAM_CACHE) &&
            target::g_Target->IsLoaded(m_SoundId, m_ArchiveId)) {
            m_StreamCache = m_Owner->m_FileStreamManager->OpenStream(m_Label);
            m_Caching = true;
        }
        m_State = VOICE_STATE_LOADING;
        // fall through
    case VOICE_STATE_LOADING:
        if (m_StreamCache != nullptr && !m_Cached) {
            if (!m_Owner->m_FileStreamManager->IsStreamReady(m_StreamCache)) {
                break;
            }
            m_Caching = false;
            m_Cached = true;
        }
        m_State = VOICE_STATE_STARTING;
        // fall through
    case VOICE_STATE_STARTING:
        StartSound();
        m_State = VOICE_STATE_STARTED;
        // fall through
    case VOICE_STATE_STARTED:
        if (m_Caching) {
            break;
        }
        if (!m_Prepared) {
            if (m_Sound == nullptr) {
                break;
            }
            if (!m_Sound->IsAttached() || m_Sound->IsPrepared()) {
                m_Preparing = false;
                m_Prepared = true;
            } else if (!m_Prepared) {
                break;
            }
        }
        if (m_WaitStart) {
            break;
        }
        m_State = VOICE_STATE_PREPARED;
        // fall through
    case VOICE_STATE_PREPARED:
        if (GetDelay() > 0.0f) {
            break;
        }
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_AUTO_STOP) && AutoStopOutOfRange()) {
            return false;
        }
        if (!IsSlotActive()) {
            StopNow();
            return false;
        }
        if (!m_Data->IsOption(data::VoiceBuffer::OPTION_NO_PLAY_LIST)) {
            m_Owner->OnVoiceStart(m_SubLabel, 0, 0, m_Invalid);
        }
        g_Proxy->OnVoiceStart(this);
        if (!m_UpdateRequested) {
            target::g_Target->UpdateVoice(this);
        }
        ApplyLevels();
        if (m_Sound != nullptr) {
            m_Sound->StartTimer();
        }
        m_State = VOICE_STATE_PLAYING;
        break;
    }
    if (start) {
        return true;
    }

    if (m_State == VOICE_STATE_PLAYING) {
        // Stops once the sound and the envelope are done.
        bool done = false;
        if (m_Data->m_MaxTime < 0.0f || IsEnvelopeFinishing()) {
            if ((m_Data->m_NoSound == 0 || m_Data->m_Loop == 0 || IsEnvelopeFinishing()) &&
                (IsEnvelopeDone() || !m_Sound->IsAttached())) {
                done = true;
            }
        } else if (m_TimeOver) {
            done = true;
        }
        if (done) {
            StopNow();
            return false;
        }
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_AUTO_STOP) && !IsEnvelopeFinishing() &&
            AutoStopOutOfRange()) {
            return false;
        }
        if (m_Data->m_PositionVolume != 1.0f && actor != nullptr) {
            UpdatePositionVolume(actor);
        }
        if (m_LinkActive && !m_Link.isValid()) {
            m_LinkActive = false;
            Stop(Fade(0.0f), false);
            return false;
        }
    }

    // Hands the event's four channels their volume, filter and send.
    if (event != nullptr) {
        for (s32 channel = 0; channel < evt::Event::CHANNEL_COUNT; channel++) {
            s32 index = event->GetChannelVoice(channel);
            if (index < 0) {
                continue;
            }
            Handle handle = GetChildHandle(index);
            if (Voice* child = handle.Get<Voice>()) {
                child->SetVolume(event->GetChannelVolume(channel), Fade(0.0f));
                child->SetLpf(event->GetChannelLpf(channel), 0.0f);
                child->SetSendAuxA(event->GetChannelSendAuxA(channel), 0.0f);
            }
        }
    }
    return true;
}

// 0x710005bafc
void Voice::StopNow() {
    if (m_Stopped) {
        return;
    }
    m_Parent.clear();
    m_Link.clear();
    m_Stopped = true;
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_DONE;
    if (m_Sound != nullptr && m_Sound->IsAttached()) {
        m_Sound->Stop(0.0f / g_Proxy->GetFrameMilliSeconds());
    }
}

// 0x710005bb9c
bool Voice::IsFixedPosition() {
    return m_Data->IsOption(data::VoiceBuffer::OPTION_FIXED_POSITION);
}

// 0x710005bbb0
bool Voice::IsAutoStop() { return m_Data->IsOption(data::VoiceBuffer::OPTION_AUTO_STOP); }

// 0x710005bbc4
bool Voice::AutoStopOutOfRange() {
    Actor* actor = m_Actor.Get<Actor>();
    if (actor == nullptr) {
        return false;
    }
    f32 x, y, z;
    actor->GetPos(x, y, z);
    Handle listenerHandle = m_Owner->GetListenerHandle(actor->m_Target->m_ListenerIndex);
    Listener* listener = listenerHandle.Get<Listener>();
    f32 lx, ly, lz;
    listener->GetPos(lx, ly, lz);
    f32 distance = fnd::CalcDistance(x, y, z, lx, ly, lz);
    if (distance <= CalcDistance()) {
        return false;
    }
    g_Proxy->Print("#SoundLibrary warning : Voice AutoStop Out of range : %s\n", m_Label);
    StopNow();
    return true;
}

// 0x710005bd4c
void Voice::StartSound() {
    if (m_Data->m_NoSound == 0) {
        m_StartInfo->SetPriority(0);
        if (m_Data->m_StartOffset > 0.0f) {
            g_Proxy->Print("#SoundLibrary warning : Play voice with startOffset...%d : %s\n",
                             static_cast<s32>(m_Data->m_StartOffset), m_Label);
            m_StartInfo->AddFlags(target::START_FLAG_START_OFFSET);
            m_StartInfo->SetActorPlayerId(static_cast<s32>(m_Data->m_StartOffset));
        }
        if (m_Data->m_RandomOffset > 0.0f) {
            g_Proxy->Print("#SoundLibrary warning : Play voice with randamOffset...%d : %s\n",
                             static_cast<s32>(m_Data->m_RandomOffset), m_Label);
            m_StartInfo->AddFlags(target::START_FLAG_START_OFFSET);
            s32 offset = m_StartInfo->GetActorPlayerId();
            f32 range = m_Data->m_RandomOffset - static_cast<f32>(m_StartInfo->GetActorPlayerId());
            m_StartInfo->SetActorPlayerId(
                offset + static_cast<s32>(rand() * 4.656613e-10f * (static_cast<s32>(range) + 0.9f)));
        }
        if (m_SkipTime > 0) {
            g_Proxy->Print("#SoundLibrary warning : Play voice with skiptime...%d : %s\n",
                             m_SkipTime, m_Label);
            m_StartInfo->AddFlags(target::START_FLAG_START_OFFSET);
            m_StartInfo->SetActorPlayerId(m_SkipTime + m_StartInfo->GetActorPlayerId());
        }
        if (m_Data->m_ItemName[0] != '\0') {
            m_StartInfo->AddFlags(target::START_FLAG_SOUND_ID);
            m_StartInfo->SetSoundId(m_Data->m_ItemName);
        }
        if (m_Actor.isValid()) {
            m_StartInfo->AddFlags(target::START_FLAG_DELAY);
            m_StartInfo->SetDelayTime(0);
        }
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_OUTPUT_LINE) &&
            g_Proxy->GetOutputLineCount() > 0) {
            m_StartInfo->AddFlags(target::START_FLAG_SOUND_NAME);
            m_StartInfo->SetSoundName(m_SoundId, m_ArchiveId,
                                      static_cast<const char*>(m_ArchiveData), true);
        }
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_USER_CALLBACK)) {
            m_StartInfo->AddFlags(target::START_FLAG_CALLBACK);
            m_StartInfo->SetUserCallback(this);
        }
        if (m_StreamCache != nullptr) {
            m_StartInfo->AddFlags(target::START_FLAG_CALLBACK);
            m_StartInfo->SetSoundInfo(this);
        }
        if (g_Proxy->IsAuxBusEnabled()) {
            m_StartInfo->AddFlags(target::START_FLAG_LISTENER);
            m_StartInfo->SetListener(m_UserId);
        }
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_FRONT_BYPASS)) {
            m_StartInfo->AddFlags(target::START_FLAG_FADE);
            m_StartInfo->ResetFade();
        }
        m_StartInfo->SetParams(this);
        if (m_SoundId != -1) {
            Actor* actor = m_Actor.Get<Actor>();
            if (!m_UseVelocity && !m_Data->IsOption(data::VoiceBuffer::OPTION_FIXED_POSITION) &&
                actor != nullptr) {
                m_StartResult = actor->m_Sound3DActor->StartSound(m_Sound, m_StartInfo, this);
            } else {
                // FIXME: slot 51 (PrepareSound) is passed the sound and m_StartInfo here; Base
                // declares it with the sound alone.
                m_StartResult = target::g_Target->PrepareSound(static_cast<target::SoundHandleNX*>(m_Sound));
            }
            if (m_StartResult != 0) {
                PrintStartError(m_StartResult, m_Label);
                if (m_StartResult != 0) {
                    m_Invalid = true;
                }
            }
        }
        m_Sound->ApplyPriority(GetPriority());
        if (m_MutePending) {
            m_Sound->Mute(true, 0);
        } else if (m_PausePending) {
            m_Sound->Pause(true, 0);
        }
        m_MutePending = false;
        m_PausePending = false;
    }
    UpdateAfterDelay(0.0f);
    if (m_Sound != nullptr && m_Sound->IsAttached()) {
        target::g_Target->UpdateVoice(this);
        m_UpdateRequested = true;
    }
    m_Preparing = true;
}

// 0x710005c260
bool Voice::IsPrepared() {
    if (m_Caching) {
        return false;
    }
    if (m_Prepared) {
        return true;
    }
    if (m_Sound == nullptr) {
        return false;
    }
    if (m_Sound->IsAttached() && !m_Sound->IsPrepared()) {
        return m_Prepared;
    }
    m_Preparing = false;
    m_Prepared = true;
    return true;
}

// 0x710005c2fc
bool Voice::IsWaitStart() { return m_WaitStart; }

// 0x710005c304
bool Voice::IsNoPlayList() { return m_Data->IsOption(data::VoiceBuffer::OPTION_NO_PLAY_LIST); }

// 0x710005c318
void Voice::ApplyLevels() {
    if (m_Caching) {
        return;
    }
    if (!m_Prepared) {
        if (m_Sound == nullptr) {
            return;
        }
        if (!m_Sound->IsAttached() || m_Sound->IsPrepared()) {
            m_Preparing = false;
            m_Prepared = true;
        } else if (!m_Prepared) {
            return;
        }
    }
    if (m_Sound != nullptr && m_Sound->IsAttached()) {
        m_Sound->StartPrepared();
        for (s32 i = 0; i < LEVEL_COUNT; i++) {
            m_Sound->SetTrackVolume(m_Levels[i], 1 << i, 0);
        }
    }
}

// 0x710005c3ec
bool Voice::IsPositionVolume() { return m_Data->m_PositionVolume != 1.0f; }

// 0x710005c404
void Voice::UpdatePositionVolume(Actor* actor) {
    if (!g_Proxy->IsPositionVolumeEnabled()) {
        return;
    }
    f32 x, y, z;
    actor->GetScreenPos(x, y, z);
    f32 volume;
    if (!g_Proxy->ProjectToScreen(&x, &y, &z)) {
        volume = 0.0f;
    } else {
        x = __builtin_fabsf(x);
        y = __builtin_fabsf(y);
        f32 edge = x <= y ? y : x;
        if (edge > 1.0f) {
            f32 range = g_Proxy->GetPositionVolumeRange();
            f32 left = range - (edge - 1.0f);
            if (left <= 0.0f) {
                left = 0.0f;
            }
            f32 floor = m_Data->m_PositionVolume;
            volume = floor + (1.0f - floor) * (left / range);
        } else {
            volume = 1.0f;
        }
    }
    SetUserVolume(volume, 0.0f);
}

// 0x710005c524
void Voice::SetStopped() {
    m_Parent.clear();
    m_Link.clear();
    m_Stopped = true;
}

// 0x710005c544
bool Voice::IsStopped() { return m_Stopped; }

// 0x710005c54c
void Voice::WaitStart() { m_WaitStart = true; }

// 0x710005c558
void Voice::Start() { m_WaitStart = false; }

// 0x710005c560
bool Voice::IsPlaying() { return GetDelay() > 0.0f || m_State == VOICE_STATE_PREPARED; }

// 0x710005c5a4
bool Voice::IsStopping() {
    return static_cast<u32>(m_State - VOICE_STATE_PLAYING) <= VOICE_STATE_STOPPED - VOICE_STATE_PLAYING;
}

// 0x710005c5b8
void Voice::StopFrom(const Fade& fade, Actor* actor, bool force) {
    if (m_Actor.Get<Actor>() != actor) {
        return;
    }
    StopFade(fade, force);
}

// 0x710005c620
void Voice::StopFade(const Fade& fade, bool force) {
    if (m_State < VOICE_STATE_PLAYING) {
        StopNow();
        return;
    }
    if (m_Stopped || IsEnvelopeRelease() || IsEnvelopeStopped() || IsEnvelopeDone()) {
        return;
    }
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_RELEASE;
    m_Envelope.SetRelease(Fade(fade), force);
}

// 0x710005c75c
void Voice::Stop(const Fade& fade, bool force) { StopFade(fade, force); }

// 0x710005c764
void Voice::KillFrom(Actor* actor) {
    if (m_Actor.Get<Actor>() == actor) {
        StopNow();
    }
}

// 0x710005c824
void Voice::Kill() { StopNow(); }

// 0x710005c8c4
void Voice::MuteFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Mute(fade, false);
    }
}

// 0x710005c938
void Voice::Mute(f32 fade, bool force) {
    if (m_Stopped || m_Muted) {
        return;
    }
    if (m_Sound->IsAttached()) {
        m_Sound->Mute(true, fade / g_Proxy->GetFrameMilliSeconds());
        m_Muted = true;
        return;
    }
    m_MutePending = true;
    m_Muted = true;
}

// 0x710005c9f4
void Voice::ResumeMuteFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumeMute(fade);
    }
}

// 0x710005ca64
void Voice::ResumeMute(f32 fade) {
    if (m_Stopped || !m_Muted) {
        return;
    }
    m_Muted = false;
    m_MutePending = false;
    m_Sound->Mute(false, fade / g_Proxy->GetFrameMilliSeconds());
}

// 0x710005cae4
void Voice::PauseFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Pause(fade, false);
    }
}

// 0x710005cb58
void Voice::Pause(f32 fade, bool force) {
    if (m_Stopped || m_Paused) {
        return;
    }
    m_Paused = true;
    if (m_Paused2) {
        return;
    }
    if (m_Sound->IsAttached()) {
        m_Sound->Pause(true, fade / g_Proxy->GetFrameMilliSeconds());
        return;
    }
    m_PausePending = true;
}

// 0x710005cc10
void Voice::ResumePauseFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumePause(fade);
    }
}

// 0x710005cc80
void Voice::ResumePause(f32 fade) {
    if (m_Stopped || !m_Paused) {
        return;
    }
    m_Paused = false;
    if (m_Paused2) {
        return;
    }
    m_PausePending = false;
    m_Sound->Pause(false, fade / g_Proxy->GetFrameMilliSeconds());
}

// 0x710005cd08
void Voice::Pause2From(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Pause2(fade);
    }
}

// 0x710005cd7c
void Voice::Pause2(f32 fade) {
    if (m_Stopped || m_Paused2) {
        return;
    }
    m_Paused2 = true;
    if (m_Paused) {
        return;
    }
    if (m_Sound->IsAttached()) {
        m_Sound->Pause(true, fade / g_Proxy->GetFrameMilliSeconds());
        return;
    }
    m_PausePending = true;
}

// 0x710005ce04
void Voice::ResumePause2From(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumePause2(fade);
    }
}

// 0x710005ce74
void Voice::ResumePause2(f32 fade) {
    if (m_Stopped || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    if (m_Paused) {
        return;
    }
    m_PausePending = false;
    m_Sound->Pause(false, fade / g_Proxy->GetFrameMilliSeconds());
}

// 0x710005cef8
void Voice::ApplySilent(f32 rate, const Fade& fade) {
    if (!m_Stopped && !IsEnvelopeRelease() && !IsEnvelopeStopped() && !IsEnvelopeDone()) {
        Silent(rate, Fade(fade));
    }
}

// 0x710005cf98
void Voice::ApplyMuteVolume(f32 vol, f32 fade) {
    if (!m_Stopped && !IsEnvelopeRelease() && !IsEnvelopeStopped() && !IsEnvelopeDone()) {
        SetMuteVolume(vol, fade);
    }
}

// 0x710005d014
void Voice::ApplyPauseVolume(f32 vol, f32 fade) {
    if (!m_Stopped && !IsEnvelopeRelease() && !IsEnvelopeStopped() && !IsEnvelopeDone()) {
        SetPauseVolume(vol, fade);
    }
}

// 0x710005d090
bool Voice::IsActiveFrom(Actor* actor) {
    if (m_Stopped || m_Invalid || m_Actor.Get<Actor>() != actor) {
        return false;
    }
    if (m_Data->m_MaxTime >= 0.0f && !IsEnvelopeRelease() && !IsEnvelopeStopped() &&
        !IsEnvelopeDone()) {
        return !m_TimeOver;
    }
    if (static_cast<u32>(m_State - VOICE_STATE_CREATED) < VOICE_STATE_PLAYING - VOICE_STATE_CREATED) {
        return true;
    }
    if (m_Data->m_NoSound != 0 && m_Data->m_Loop != 0) {
        return true;
    }
    return m_Sound->IsAttached();
}

// 0x710005d198
bool Voice::IsActive() { return IsActiveFrom(m_Actor.Get<Actor>()); }

// 0x710005d1d4
bool Voice::IsMuted() const { return m_Muted; }

// 0x710005d1dc
bool Voice::IsPaused() const { return m_Paused; }

// 0x710005d1e4
void Voice::SetChildVolume(f32 vol, f32 fade, u32 index) {
    if (index != 0) {
        return;
    }
    SetVolume(vol, Fade(fade));
}

// 0x710005d248
f32 Voice::GetChildVolume(u32 index) {
    if (index != 0) {
        return 0.0f;
    }
    return Param::GetVolume();
}

// 0x710005d260
Handle Voice::GetChildHandle(u32 index) {
    if (index != 0) {
        return Handle();
    }
    return Handle(static_cast<HandlePtr*>(this));
}

// 0x710005d28c
f32 Voice::CalcDistance() { return CalcMaxDistance(); }

// 0x710005d290
f32 Voice::GetPlayTime(bool total) {
    if (m_Stopped) {
        return 0.0f;
    }
    if ((m_StreamCache != nullptr && m_Caching) || (!m_Caching && m_Preparing) || m_Caching) {
        return 0.0f;
    }
    if (!m_Prepared) {
        if (m_Sound == nullptr) {
            return 0.0f;
        }
        if (!m_Sound->IsAttached() || m_Sound->IsPrepared()) {
            m_Preparing = false;
            m_Prepared = true;
        } else if (!m_Prepared) {
            return 0.0f;
        }
    }
    if (m_Sound == nullptr || !m_Sound->IsAttached()) {
        return 0.0f;
    }
    return m_Sound->GetPlayPosition(total);
}

// The three below wait as GetPlayTime does before they ask the sound.

// 0x710005d364
bool Voice::IsPlayStarted() {
    if (m_Stopped || (m_StreamCache != nullptr && m_Caching) || (!m_Caching && m_Preparing) ||
        m_Caching) {
        return false;
    }
    if (!m_Prepared) {
        if (m_Sound == nullptr) {
            return false;
        }
        if (!m_Sound->IsAttached() || m_Sound->IsPrepared()) {
            m_Preparing = false;
            m_Prepared = true;
        } else if (!m_Prepared) {
            return false;
        }
    }
    if (m_Sound == nullptr || !m_Sound->IsAttached()) {
        return false;
    }
    return m_Sound->IsDurationKnown();
}

// 0x710005d430
void Voice::UpdatePlayState() {
    if (m_Stopped || (m_StreamCache != nullptr && m_Caching) || (!m_Caching && m_Preparing) ||
        m_Caching) {
        return;
    }
    if (!m_Prepared) {
        if (m_Sound == nullptr) {
            return;
        }
        if (!m_Sound->IsAttached() || m_Sound->IsPrepared()) {
            m_Preparing = false;
            m_Prepared = true;
        } else if (!m_Prepared) {
            return;
        }
    }
    if (m_Sound != nullptr && m_Sound->IsAttached()) {
        m_Sound->ResetDuration();
    }
}

// 0x710005d4f8
bool Voice::IsPlayFinished() {
    if (m_Stopped || (m_StreamCache != nullptr && m_Caching) || (!m_Caching && m_Preparing) ||
        m_Caching) {
        return false;
    }
    if (!m_Prepared) {
        if (m_Sound == nullptr) {
            return false;
        }
        if (!m_Sound->IsAttached() || m_Sound->IsPrepared()) {
            m_Preparing = false;
            m_Prepared = true;
        } else if (!m_Prepared) {
            return false;
        }
    }
    if (m_Sound == nullptr || !m_Sound->IsAttached()) {
        return false;
    }
    return m_Sound->IsLoop();
}

// 0x710005d5c4
f32 Voice::CalcVolume() const {
    if (m_WaitStart) {
        return 0.0f;
    }
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    Actor* actor = self->m_Actor.Get<Actor>();
    if (actor != nullptr && !actor->m_Active) {
        return 0.0f;
    }
    if (m_Invalid) {
        return 0.0f;
    }
    f32 volume = Param::CalcVolume() * m_Data->m_Volume;
    if (!g_Proxy->IsMonoOutput()) {
        s32 mode = g_Proxy->GetOutputMode();
        if (mode == 2) {
            volume *= m_Data->m_ModeVolume[1];
        } else if (mode == 1) {
            volume *= m_Data->m_ModeVolume[0];
        }
    }
    Slot* slot = self->m_Slot.Get<Slot>();
    if (slot != nullptr) {
        volume *= slot->CalcVolume();
    }
    if (Slot* subSlot = self->m_SubSlot.Get<Slot>()) {
        volume *= subSlot->CalcVolume();
    }
    if (Slot* subSlot = self->m_SubSlot2.Get<Slot>()) {
        volume *= subSlot->CalcVolume();
    }
    if (actor != nullptr) {
        volume *= actor->CalcActorVolume();
    }
    Voice* parent = self->m_Parent.Get<Voice>();
    f32 result;
    if (parent == nullptr) {
        result = m_Data->IsOption(data::VoiceBuffer::OPTION_HALF_PARENT_VOLUME) ? volume * 0.5f
                                                                               : volume;
    } else {
        // The parent is a sequence voice.
        result = volume * static_cast<SeqVoice*>(parent)->CalcVolume(slot);
        if (parent->m_Data->IsOption(data::VoiceBuffer::OPTION_HALF_PARENT_VOLUME)) {
            result *= 0.5f;
        }
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        result *= link->CalcVolume();
    }
    // The event's volume, moved there over 500 ms.
    if (evt::Event* event = self->m_Event.Get<evt::Event>()) {
        self->m_EventVolume.Set(event->GetVolume(), 0.0f);
        self->m_EventVolume.Set(1.0f, 500.0f);
    }
    return result * m_EnvVolume.GetValue() * m_EventVolume.GetValue();
}

// 0x710005d83c
bool Voice::IsHalfParentVolume() const {
    return m_Data->IsOption(data::VoiceBuffer::OPTION_HALF_PARENT_VOLUME);
}

// The parents' values add to these through their own Calc functions.

// 0x710005d858
f32 Voice::CalcPan() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 pan = Param::CalcPan() + m_Data->m_Pan;
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        pan += parent->CalcPan();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        pan += link->CalcPan();
    }
    return pan;
}

// 0x710005d9ac
f32 Voice::CalcSpan() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 span = Param::CalcSpan() + m_Data->m_Span;
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        span += parent->CalcSpan();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        span += link->CalcSpan();
    }
    return span;
}

// 0x710005db10
f32 Voice::CalcPitch() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 pitch = Param::CalcPitch() + m_Data->m_Pitch;
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        pitch += slot->CalcPitch();
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        pitch += slot->CalcPitch();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        pitch += slot->CalcPitch();
    }
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        pitch += parent->CalcPitch();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        pitch += link->CalcPitch();
    }
    return pitch;
}

// 0x710005dc4c
f32 Voice::CalcLpf() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 lpf = Param::CalcLpf() + m_Data->m_Lpf;
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        lpf += parent->CalcLpf();
    }
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        lpf += slot->CalcLpf();
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        lpf += slot->CalcLpf();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        lpf += slot->CalcLpf();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        lpf += link->CalcLpf();
    }
    lpf += m_OffsetA.GetValue();
    if (self->m_Event.isValid()) {
        lpf += self->m_Event.Get<evt::Event>()->GetLpf();
    }
    // TODO: the last term reads g_Proxy's slot 65 (0x208) with the voice; not declared yet.
    return lpf;
}

// 0x710005ddf0
f32 Voice::CalcBiquad() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    s32 type = m_Data->m_BiquadType;
    bool slotFilter = type == 2;
    f32 biquad = Param::CalcBiquad() + m_Data->m_Biquad;
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        // A slot with its own filter makes the voice's type 2 until the filter falls to 0.
        bool slotBiquad = slot->IsFilterActive();
        slotFilter = slotBiquad;
        if (slotBiquad) {
            m_Data->m_BiquadType = 2;
        }
        f32 slotValue = slot->CalcBiquad();
        f32 slotFade = 0.0f;
        if (slotBiquad || type == 2) {
            slotFade = slot->CalcBiquadFade();
            slotBiquad = slotBiquad && slotFade == 0.0f;
        }
        if (slotBiquad) {
            m_Data->m_BiquadType = m_BiquadType;
        }
        slotFilter = !slotBiquad && (slotFilter || type == 2);
        biquad += slotValue + slotFade;
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        biquad += slot->CalcBiquad();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        biquad += slot->CalcBiquad();
    }
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        biquad += parent->CalcBiquad();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        biquad += link->CalcBiquad();
    }
    if (self->m_Event.isValid() && slotFilter) {
        biquad += self->m_Event.Get<evt::Event>()->GetBiquad();
    }
    return biquad;
}

// 0x710005e000
f32 Voice::CalcSendAuxA() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 send = Param::CalcSendAuxA() + m_Data->m_SendAuxA;
    if (!m_Data->IsOption(data::VoiceBuffer::OPTION_NO_MASTER_AUX_A)) {
        send += m_Owner->m_Effect->m_MasterSendAuxA;
    }
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        send += slot->CalcSendAuxA();
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        send += slot->CalcSendAuxA();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        send += slot->CalcSendAuxA();
    }
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        send += parent->CalcSendAuxA();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        send += link->CalcSendAuxA();
    }
    if (self->m_Event.isValid()) {
        send += self->m_Event.Get<evt::Event>()->GetSendAuxA();
    }
    return send;
}

// 0x710005e178
f32 Voice::CalcSendAuxB() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 send = Param::CalcSendAuxB() + m_Data->m_SendAuxB;
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        send += slot->CalcSendAuxB();
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        send += slot->CalcSendAuxB();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        send += slot->CalcSendAuxB();
    }
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        send += parent->CalcSendAuxB();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        send += link->CalcSendAuxB();
    }
    return send;
}

// 0x710005e2b0
f32 Voice::CalcSendAuxC() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 send = Param::CalcSendAuxC() + m_Data->m_SendAuxC;
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        send += slot->CalcSendAuxC();
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        send += slot->CalcSendAuxC();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        send += slot->CalcSendAuxC();
    }
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        send += parent->CalcSendAuxC();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        send += link->CalcSendAuxC();
    }
    return send;
}

// 0x710005e3e0
f32 Voice::CalcSubMixSendA() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 send = Param::CalcSubMixSendA() + m_Data->m_SubMixSendA;
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        send += slot->CalcSubMixSendA();
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        send += slot->CalcSubMixSendA();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        send += slot->CalcSubMixSendA();
    }
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        send += parent->CalcSubMixSendA();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        send += link->CalcSubMixSendA();
    }
    return send + m_OffsetB.GetValue();
}

// 0x710005e4f4
f32 Voice::CalcSubMixSendB() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 send = Param::CalcSubMixSendB() + m_Data->m_SubMixSendB;
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        send += slot->CalcSubMixSendB();
    }
    if (Slot* slot = self->m_SubSlot.Get<Slot>()) {
        send += slot->CalcSubMixSendB();
    }
    if (Slot* slot = self->m_SubSlot2.Get<Slot>()) {
        send += slot->CalcSubMixSendB();
    }
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        send += parent->CalcSubMixSendB();
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        send += link->CalcSubMixSendB();
    }
    return send;
}

// 0x710005e600
bool Voice::IsSwitch0() {
    if (Voice* parent = m_Parent.Get<Voice>()) {
        if (parent->IsSwitch0()) {
            return true;
        }
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        if (link->IsSwitch0()) {
            return true;
        }
    }
    return m_Switches[0].m_On;
}

// 0x710005e678
bool Voice::IsSwitch1() {
    if (Voice* parent = m_Parent.Get<Voice>()) {
        if (parent->IsSwitch1()) {
            return true;
        }
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        if (link->IsSwitch1()) {
            return true;
        }
    }
    return m_Switches[1].m_On;
}

// 0x710005e6f0
bool Voice::IsSwitch2() {
    if (Voice* parent = m_Parent.Get<Voice>()) {
        if (parent->IsSwitch2()) {
            return true;
        }
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        if (link->IsSwitch2()) {
            return true;
        }
    }
    return m_Switches[2].m_On;
}

// 0x710005e768
bool Voice::IsSwitch3() {
    if (Voice* parent = m_Parent.Get<Voice>()) {
        if (parent->IsSwitch3()) {
            return true;
        }
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        if (link->IsSwitch3()) {
            return true;
        }
    }
    return m_Switches[3].m_On;
}

// 0x710005e7e0
bool Voice::IsSwitch4() {
    if (Voice* parent = m_Parent.Get<Voice>()) {
        if (parent->IsSwitch4()) {
            return true;
        }
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        if (link->IsSwitch4()) {
            return true;
        }
    }
    return m_Switch4;
}

// 0x710005e858
f32 Voice::CalcLevel() {
    f32 level = m_Levels[0] <= 0.0f ? 0.0f : m_Levels[0];
    for (s32 i = 1; i < LEVEL_COUNT; i++) {
        if (m_Levels[i] > level) {
            level = m_Levels[i];
        }
    }
    return level;
}

// 0x710005e9dc
f32 Voice::CalcOutputVolume0() {
    f32 volume = m_Data->m_OutputVolume[0];
    if (Voice* parent = m_Parent.Get<Voice>()) {
        volume *= parent->CalcOutputVolume0();
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        volume *= link->CalcOutputVolume0();
    }
    return volume;
}

// 0x710005ea3c
f32 Voice::CalcOutputVolume1() {
    f32 volume = m_Data->m_OutputVolume[1];
    if (Voice* parent = m_Parent.Get<Voice>()) {
        volume *= parent->CalcOutputVolume1();
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        volume *= link->CalcOutputVolume1();
    }
    return volume;
}

// 0x710005ea9c
f32 Voice::CalcOutputVolume2() {
    f32 volume = m_Data->m_OutputVolume[2];
    if (Voice* parent = m_Parent.Get<Voice>()) {
        volume *= parent->CalcOutputVolume2();
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        volume *= link->CalcOutputVolume2();
    }
    return volume;
}

// 0x710005eafc
f32 Voice::CalcOutputScale() {
    f32 scale = m_Data->m_OutputScale;
    if (Voice* parent = m_Parent.Get<Voice>()) {
        scale *= parent->CalcOutputScale();
    }
    if (Voice* link = m_Link.Get<Voice>()) {
        scale *= link->CalcOutputScale();
    }
    return scale;
}

// 0x710005eb5c
s32 Voice::GetBiquadType() { return m_Data->m_BiquadType; }

// 0x710005eb68
bool Voice::IsOption(u32 index) { return m_Data->IsOption(index); }

// 0x710005eb80
void Voice::SetOption(u32 index, s32 value) { m_Data->m_Options[index] = value; }

// 0x710005eb90
bool Voice::IsUseSwitch() { return m_Data->m_UseSwitch > 0; }

// 0x710005eba4
bool Voice::IsSlotActive() { return m_Slot.Get<Slot>()->IsPlayable(this); }

// 0x710005ebd8
s32 Voice::GetDataType() const { return m_Info->m_Type; }

// 0x710005ebe4
s32 Voice::GetDataIndex() const { return m_Info->m_Index; }

// 0x710005ebf0: Voice::GetRuntimeTypeInfo, from SND_RUNTIME_TYPEINFO in snd/voice.h.

// 0x710005ec98
f32 Voice::GetDistance() const { return m_Distance; }

}  // namespace snd
