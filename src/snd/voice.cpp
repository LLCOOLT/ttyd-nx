#include "snd/voice.h"

#include <math.h>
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
#include "snd/file_stream_manager.h"
#include "snd/target/base.h"
#include "snd/target/base_nx.h"

namespace snd {

/**
 * Stops the sound and gives back what the voice took: its signal, its change of an event flag, its
 * trigger and action sets and its actor.
 */
Voice::~Voice() {
    if (SoundSignal* signal = m_Signal.Get<SoundSignal>()) {
        SoundSignal::Destroy(signal);
    }
    // Gives the event flag its data names back the value the voice added to it.
    Handle flagHandle = evt::Manager::GetInstance()->GetFlag(m_Data->m_EventFlagName);
    if (evt::EventFlag* flag = flagHandle.Get<evt::EventFlag>()) {
        switch (m_Data->m_EventFlagMode) {
        case data::VoiceBuffer::EVENT_FLAG_ADD:
            flag->m_Value = flag->m_Value - m_Data->m_EventFlagValue;
            break;
        case data::VoiceBuffer::EVENT_FLAG_SUBTRACT:
            flag->m_Value = flag->m_Value + m_Data->m_EventFlagValue;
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
        m_Owner->m_VoiceBuffers.FreeIndexFirst(m_Data);
        m_Data = nullptr;
    }
    if (m_Sound != nullptr) {
        target::g_Target->DestroySoundHandle(m_Sound);
        m_Sound = nullptr;
    }
    if (m_TriggerSet.isValid()) {
        m_Owner->m_TriggerManager->DestroyTriggerSet(m_TriggerSet);
        m_TriggerSet.clear();
    }
    if (m_ActionSet.isValid()) {
        m_Owner->m_ActionManager->DestroyActionSet(m_ActionSet);
        m_ActionSet.clear();
    }
}

/** Gives the voice back to its mixer slot, which destroys it. */
void Voice::Release() {
    m_Slot.Get<Slot>()->RemoveVoice(this);
}

/** Does the voice's work for one frame. */
void Voice::Update() {
    UpdateVoice(false);
}

/** Releases the voice once it has stopped. */
void Voice::ReleaseIfStopped() {
    if (m_Stopped) {
        Release();
    }
}

/** Moves the parameters by `frames`, and stops once it played for the data's m_MaxTime. */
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
    Param::UpdateAfterDelay(frames);
    if (m_Sound != nullptr) {
        m_Sound->Update();
    }
    m_ActionVolume.Update(frames);
}

/**
 * Stops through the envelope's release over `time` ms; once the release is shorter than the
 * data's, only if `force`. Before it plays, stops at once.
 */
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
    // FAKE: empty asms, so that the envelope's address is worked out before the state.
    Fade::CtrlTypeAHDSR* envelope = &m_Envelope;
    FAKE_VALUE_VOLATILE(envelope);
    Fade::CtrlTypeAHDSR::State state = Fade::CtrlTypeAHDSR::STATE_RELEASE;
    FAKE_VALUE_VOLATILE(state);
    m_Envelope.m_State = state;
    if (force || time / g_Proxy->GetFrameMilliSeconds() >
                     m_Data->m_Envelope.m_ReleaseTime / g_Proxy->GetFrameMilliSeconds()) {
        envelope->SetRelease(time);
    }
}

/** Asks the back end to update the voice. */
void Voice::RequestUpdate() {
    if (m_Stopped) {
        return;
    }
    if (m_Prepared) {
        target::g_Target->UpdateVoice(this);
    }
}

/** The voice's work for one frame; false once it has stopped. */
bool Voice::UpdateVoice(bool start) {
    if (m_Owner == nullptr || m_Stopped) {
        return false;
    }
    if (m_Invalid || (m_HasParent && !m_Parent.isValid())) {
        StopNow();
        return false;
    }
    m_UpdateRequested = false;

    // Follows the actor: its position, or also the one it has for the surround sound.
    Actor* actor = m_Actor.Get<Actor>();
    if (!m_UseSurroundPos) {
        if (!m_Data->IsOption(data::VoiceBuffer::OPTION_FIXED_POSITION)) {
            if (actor != nullptr) {
                if (!m_OwnsActor || m_ForcePosition || actor->m_IsMoving) {
                    SetPos(actor->GetPos());
                } else {
                    actor->SetPos(m_Pos);
                }
            }
        } else {
            if (actor != nullptr && (!m_OwnsActor || actor->m_IsMoving)) {
                SetPos(actor->GetPos());
            }
            m_Owner->UpdateFixedPosition(this);
        }
    } else {
        if (actor == nullptr) {
            SetSurroundPos(GetPos());
        } else {
            if (!m_OwnsActor || actor->m_IsMoving) {
                SetPos(actor->GetPos());
                SetSurroundPos(actor->GetSurroundPos());
            } else {
                SetSurroundPos(actor->GetSurroundPos());
            }
        }
        m_Owner->UpdateSurround(this);
    }
    if (evt::TriggerSet* trigger = m_TriggerSet.Get<evt::TriggerSet>()) {
        trigger->SetPos(GetPos());
    }
    evt::ActionSet* event = m_ActionSet.Get<evt::ActionSet>();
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
    if (m_State == VOICE_STATE_CREATED) {
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_STREAM_CACHE) &&
            target::g_Target->IsLoaded(m_SoundId, m_ArchiveId)) {
            m_StreamCache = m_Owner->m_FileStreamManager->OpenStream(m_Label, true);
            m_Caching = true;
        }
        m_State = VOICE_STATE_LOADING;
    }
    if (m_State == VOICE_STATE_LOADING) {
        if (m_StreamCache != nullptr && !m_Cached) {
            if (!m_Owner->m_FileStreamManager->IsStreamReady(m_StreamCache)) {
                goto loading;
            }
            m_Caching = false;
            m_Cached = true;
        }
        m_State = VOICE_STATE_STARTING;
    }
loading:
    if (m_State == VOICE_STATE_STARTING) {
        StartSound();
        m_State = VOICE_STATE_STARTED;
    }
    if (m_State == VOICE_STATE_STARTED && !m_Caching) {
        if (!m_Prepared) {
            if (m_Sound == nullptr) {
                goto started;
            }
            if (!m_Sound->IsAttached() || m_Sound->IsPrepared()) {
                m_Preparing = false;
                m_Prepared = true;
            } else if (!m_Prepared) {
                goto started;
            }
        }
        if (!m_WaitStart) {
            m_State = VOICE_STATE_PREPARED;
        }
    }
started:
    if (m_State == VOICE_STATE_PREPARED && GetDelay() <= 0.0f) {
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_AUTO_STOP) && AutoStopOutOfRange()) {
            return false;
        }
        if (!IsSlotActive()) {
            StopNow();
            return false;
        }
        if (!m_Data->IsOption(data::VoiceBuffer::OPTION_NO_PLAY_LIST)) {
            m_Owner->AddPlayHistory(m_SubLabel, false, false, m_Invalid);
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
    }
    if (start) {
        return true;
    }

    if (m_State == VOICE_STATE_PLAYING) {
        // Stops once the sound and the envelope are done.
        bool done = false;
        if (!(m_Data->m_MaxTime >= 0.0f) || IsEnvelopeEnd()) {
            if ((m_Data->m_NoSound == 0 || m_Data->m_Loop == 0 || IsEnvelopeEnd()) &&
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
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_AUTO_STOP) && !IsEnvelopeEnd() &&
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
            s32 index = event->GetGroupOwner(channel);
            if (index < 0) {
                continue;
            }
            Handle handle = GetChildHandle(index);
            if (Voice* child = handle.Get<Voice>()) {
                child->SetVolume(event->GetVolume(channel), Fade(0.0f));
                child->SetLpf(event->GetLpf(channel), 0.0f);
                child->SetSendAuxA(event->GetSendAuxA(channel), 0.0f);
            }
        }
    }
    return true;
}

/** Stops at once. */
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

/** Whether the voice plays without a position in the world. */
bool Voice::IsFixedPosition() {
    return m_Data->IsOption(data::VoiceBuffer::OPTION_FIXED_POSITION);
}

/** Whether the voice stops by itself out of range. */
bool Voice::IsAutoStop() {
    return m_Data->IsOption(data::VoiceBuffer::OPTION_AUTO_STOP);
}

/** Stops it once the listener is out of the data's range; true if it did. */
bool Voice::AutoStopOutOfRange() {
    Actor* actor = m_Actor.Get<Actor>();
    if (actor != nullptr) {
        f32 x, y, z;
        f32 lx, ly, lz;
        actor->GetSurroundPos(x, y, z);
        Handle listenerHandle = m_Owner->GetListenerHandle(actor->m_Target->m_Index);
        Listener* listener = listenerHandle.Get<Listener>();
        listener->GetPos(lx, ly, lz);
        f32 distance = fnd::Distance(x, y, z, lx, ly, lz);
        if (distance > GetMaxDistance()) {
            g_Proxy->Print("#SoundLibrary warning : Voice AutoStop Out of range : %s\n", m_Label);
            StopNow();
            return true;
        }
    }
    return false;
}

/** Fills in the start info and starts the back end's sound. */
void Voice::StartSound() {
    if (m_Data->m_NoSound == 0) {
        m_StartInfo->SetStartOffsetType(0);
        if (m_Data->m_StartOffset > 0.0f) {
            g_Proxy->Print("#SoundLibrary warning : Play voice with startOffset...%d : %s\n",
                           static_cast<s32>(m_Data->m_StartOffset), m_Label);
            m_StartInfo->AddFlags(target::START_FLAG_START_OFFSET);
            m_StartInfo->SetStartOffset(static_cast<s32>(m_Data->m_StartOffset));
        }
        if (m_Data->m_RandomOffset > 0.0f) {
            g_Proxy->Print("#SoundLibrary warning : Play voice with randamOffset...%d : %s\n",
                           static_cast<s32>(m_Data->m_RandomOffset), m_Label);
            m_StartInfo->AddFlags(target::START_FLAG_START_OFFSET);
            target::StartInfo* info = m_StartInfo;
            s32 offset = info->GetStartOffset();
            f32 range = m_Data->m_RandomOffset - static_cast<f32>(m_StartInfo->GetStartOffset());
            f32 r = rand() * 4.656613e-10f;
            f32 scaled = r * (static_cast<s32>(range) + 0.9f);
            info->SetStartOffset(offset + static_cast<s32>(scaled));
        }
        if (m_SkipTime > 0) {
            g_Proxy->Print("#SoundLibrary warning : Play voice with skiptime...%d : %s\n",
                           m_SkipTime, m_Label);
            m_StartInfo->AddFlags(target::START_FLAG_START_OFFSET);
            m_StartInfo->SetStartOffset(m_StartInfo->GetStartOffset() + m_SkipTime);
        }
        if (m_Data->m_PlayerName[0] != '\0') {
            m_StartInfo->AddFlags(target::START_FLAG_PLAYER);
            m_StartInfo->SetPlayerId(m_Data->m_PlayerName);
        }
        if (m_Actor.isValid()) {
            m_StartInfo->AddFlags(target::START_FLAG_ACTOR_PLAYER);
            m_StartInfo->SetActorPlayerId(0);
        }
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_HARDWARE_OPUS) &&
            g_Proxy->GetHardwareOpusDecoderCount() > 0) {
            m_StartInfo->AddFlags(target::START_FLAG_STREAM_PARAMS);
            m_StartInfo->ReadStreamParams(m_SoundId, m_ArchiveId,
                                          static_cast<const char*>(m_ArchiveData), true);
        }
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_USER_CALLBACK)) {
            m_StartInfo->AddFlags(target::START_FLAG_STREAM_INFO);
            m_StartInfo->SetUserCallback(this);
        }
        if (m_StreamCache != nullptr) {
            m_StartInfo->AddFlags(target::START_FLAG_STREAM_INFO);
            m_StartInfo->SetCachedStream(this);
        }
        if (g_Proxy->IsAuxBusEnabled()) {
            m_StartInfo->AddFlags(target::START_FLAG_LISTENER);
            m_StartInfo->SetListener(m_ListenerIndex);
        }
        if (m_Data->IsOption(data::VoiceBuffer::OPTION_FRONT_BYPASS)) {
            m_StartInfo->AddFlags(target::START_FLAG_FADE);
            m_StartInfo->ResetFade();
        }
        m_StartInfo->SetStreamPath(this);
        if (m_SoundId != -1) {
            if (!m_UseSurroundPos && !m_Data->IsOption(data::VoiceBuffer::OPTION_FIXED_POSITION) &&
                m_Actor.isValid()) {
                m_StartResult = m_Actor.Get<Actor>()->m_Target->StartSound(m_Sound, m_StartInfo, this);
            } else {
                m_StartResult = target::g_Target->PrepareSound(static_cast<target::SoundHandleNX*>(m_Sound),
                                                               m_StartInfo, this);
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

/** Whether a prepared voice has loaded. */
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

/** Whether the voice is prepared and waits for Start. */
bool Voice::IsWaitStart() {
    return m_WaitStart;
}

/** Whether the voice is kept out of the play list. */
bool Voice::IsNoPlayList() {
    return m_Data->IsOption(data::VoiceBuffer::OPTION_NO_PLAY_LIST);
}

/** Starts the prepared sound and sets the volume of each of its tracks. */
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
            m_Sound->SetTrackVolume(1 << i, m_Levels[i], 0);
        }
    }
}

/** Whether the voice gets quieter when its place is off the screen. */
bool Voice::IsPositionVolume() {
    return m_Data->m_PositionVolume != 1.0f;
}

/**
 * Turns the voice down while `actor` is off the screen: the further out, the closer to the lowest
 * volume the data allows. Silent when the place has no screen position.
 */
void Voice::UpdatePositionVolume(Actor* actor) {
    if (!g_Proxy->IsPositionVolumeEnabled()) {
        return;
    }
    f32 x, y, z;
    actor->GetPos(x, y, z);
    if (!g_Proxy->ProjectToScreen(&x, &y, &z)) {
        SetUserVolume(0.0f, 0.0f);
        return;
    }
    x = fabsf(x);
    y = fabsf(y);
    f32 edge = x > y ? x : y;
    if (edge <= 1.0f) {
        SetUserVolume(1.0f, 0.0f);
        return;
    }
    f32 range = g_Proxy->GetPositionVolumeRange();
    f32 left = std::max(range - (edge - 1.0f), 0.0f);
    f32 floor = m_Data->m_PositionVolume;
    SetUserVolume(floor + (1.0f - floor) * (left / range), 0.0f);
}

/** Marks it stopped and forgets its parents. */
void Voice::SetStopped() {
    m_Parent.clear();
    m_Link.clear();
    m_Stopped = true;
}

/** Whether it has stopped. */
bool Voice::IsStopped() {
    return m_Stopped;
}

/** Holds a prepared voice back until Start. */
void Voice::WaitStart() {
    m_WaitStart = true;
}

/** Lets a prepared voice start. */
void Voice::Start() {
    m_WaitStart = false;
}

/** Whether the voice still waits: for its delay to run out, or, being ready, for the next update to start it. */
bool Voice::IsWaiting() {
    return GetDelay() > 0.0f || m_State == VOICE_STATE_PREPARED;
}

/** Whether the voice has begun to play; it stays true to the end. */
bool Voice::HasStarted() {
    return static_cast<u32>(m_State - VOICE_STATE_PLAYING) <= VOICE_STATE_STOPPED - VOICE_STATE_PLAYING;
}

/**
 * Lets the voice fade out the way `fade` says if `actor` plays it. `force` makes the fade's time the release time even
 * if it is shorter.
 */
void Voice::StopFrom(Fade fade, Actor* actor, bool force) {
    if (m_Actor.Get<Actor>() != actor) {
        return;
    }
    StopFade(fade, force);
}

/** Lets the voice fade out; one that has not started ends at once. */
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

/**
 * Lets the voice fade out the way `fade` says. `force` makes the fade's time the release time even
 * if it is shorter.
 */
void Voice::Stop(Fade fade, bool force) {
    StopFade(fade, force);
}

/** Ends the voice at once if `actor` plays it. */
void Voice::KillFrom(Actor* actor) {
    if (m_Actor.Get<Actor>() == actor) {
        StopNow();
    }
}

/** Ends the voice at once. */
void Voice::Kill() {
    StopNow();
}

/** Mutes the voice over `fade` milliseconds if `actor` plays it; it plays on unheard. */
void Voice::MuteFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Mute(fade, false);
    }
}

/** Mutes the voice over `fade` milliseconds; it plays on unheard. */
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

/** Makes the voice heard again over `fade` milliseconds if `actor` plays it. */
void Voice::ResumeMuteFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumeMute(fade);
    }
}

/** Makes the voice heard again over `fade` milliseconds. */
void Voice::ResumeMute(f32 fade) {
    if (m_Stopped || !m_Muted) {
        return;
    }
    m_Muted = false;
    m_MutePending = false;
    m_Sound->Mute(false, fade / g_Proxy->GetFrameMilliSeconds());
}

/** Pauses the voice over `fade` milliseconds if `actor` plays it. */
void Voice::PauseFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Pause(fade, false);
    }
}

/** Pauses the voice over `fade` milliseconds. */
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

/**
 * Lets the voice go on over `fade` milliseconds if `actor` plays it, unless the second pause
 * holds.
 */
void Voice::ResumePauseFrom(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumePause(fade);
    }
}

/** Lets the voice go on over `fade` milliseconds, unless the second pause holds. */
void Voice::ResumePause(f32 fade) {
    if (m_Stopped || !m_Paused) {
        return;
    }
    m_Paused = false;
    m_PausePending = false;
    if (m_Paused2) {
        return;
    }
    m_Sound->Pause(false, fade / g_Proxy->GetFrameMilliSeconds());
}

/**
 * Sets the second pause of the voice if `actor` plays it. The voice goes on only when both pauses
 * have been taken back.
 */
void Voice::Pause2From(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        Pause2(fade, false);
    }
}

/**
 * Sets the second pause of the voice. The voice goes on only when both pauses have been taken
 * back.
 */
void Voice::Pause2(f32 fade, bool force) {
    if (m_Stopped || m_Paused2) {
        return;
    }
    m_Paused2 = true;
    if (m_Paused) {
        return;
    }
    m_Sound->Pause(true, fade / g_Proxy->GetFrameMilliSeconds());
}

/**
 * Takes the second pause back if `actor` plays it. The voice goes on unless the first pause holds.
 */
void Voice::ResumePause2From(f32 fade, Actor* actor) {
    if (!m_Stopped && m_Actor.Get<Actor>() == actor) {
        ResumePause2(fade);
    }
}

/** Takes the second pause back. The voice goes on unless the first pause holds. */
void Voice::ResumePause2(f32 fade) {
    if (m_Stopped || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    if (m_Paused) {
        return;
    }
    m_Sound->Pause(false, fade / g_Proxy->GetFrameMilliSeconds());
}

/** Turns the voice down to `rate` of its volume, unless it already fades out. */
void Voice::ApplySilent(f32 rate, Fade fade) {
    if (!m_Stopped && !IsEnvelopeRelease() && !IsEnvelopeStopped() && !IsEnvelopeDone()) {
        Silent(rate, Fade(fade));
    }
}

/** Moves the volume stage that muting uses, unless the voice already fades out. */
void Voice::ApplyMuteVolume(f32 vol, f32 fade) {
    if (!m_Stopped && !IsEnvelopeRelease() && !IsEnvelopeStopped() && !IsEnvelopeDone()) {
        SetMuteVolume(vol, fade);
    }
}

/** Moves the volume stage that pausing uses, unless the voice already fades out. */
void Voice::ApplyPauseVolume(f32 vol, f32 fade) {
    if (!m_Stopped && !IsEnvelopeRelease() && !IsEnvelopeStopped() && !IsEnvelopeDone()) {
        SetPauseVolume(vol, fade);
    }
}

/** Whether `actor` plays the voice and it has not ended. */
bool Voice::IsActiveFrom(Actor* actor) {
    if (!m_Stopped && !m_Invalid && m_Actor.Get<Actor>() == actor) {
        if (m_Data->m_MaxTime >= 0.0f && !IsEnvelopeRelease() && !IsEnvelopeStopped() &&
            !IsEnvelopeDone()) {
            if (!m_TimeOver) {
                return true;
            }
        } else {
            if (static_cast<u32>(m_State - VOICE_STATE_CREATED) <
                VOICE_STATE_PLAYING - VOICE_STATE_CREATED) {
                return true;
            }
            if (m_Data->m_NoSound != 0 && m_Data->m_Loop != 0) {
                return true;
            }
            if (m_Sound->IsAttached()) {
                return true;
            }
        }
    }
    return false;
}

/** Whether the voice still plays. */
bool Voice::IsActive() {
    return IsActiveFrom(m_Actor.Get<Actor>());
}

/** Whether the voice is muted. */
bool Voice::IsMuted() const {
    return m_Muted;
}

/** Whether the voice is paused. */
bool Voice::IsPaused() const {
    return m_Paused;
}

/** Sets the volume of layer `index`. A plain voice has only layer 0, itself. */
void Voice::SetChildVolume(f32 vol, f32 fade, u32 index) {
    if (index != 0) {
        return;
    }
    SetVolume(vol, Fade(fade));
}

/** The volume of layer `index`; 0 for any but layer 0, the voice itself. */
f32 Voice::GetChildVolume(u32 index) {
    if (index != 0) {
        return 0.0f;
    }
    return GetVolume();
}

/** A handle to layer `index`; empty for any but layer 0, the voice itself. */
Handle Voice::GetChildHandle(u32 index) {
    if (index != 0) {
        return Handle();
    }
    // FAKE: the assume keeps the stores of the two handles in their own branches. The play states are
    // not negative.
    __builtin_assume(m_State >= 0);
    return Handle(this);
}

/** The distance at which the voice falls silent. */
f32 Voice::CalcDistance() {
    return CalcMaxDistance();
}

/** Whether the voice still waits for its stream cache, or prepares without one. */
static bool IsCachingOrPreparing(Voice* voice) {
    bool caching = voice->m_Caching;
    bool preparing = voice->m_Preparing;
    return (voice->m_StreamCache != nullptr && caching) || (!caching && preparing);
}

/** The play position in milliseconds, 0 while the voice still loads. */
f32 Voice::GetPlayTime(s32 offset) {
    if (m_Stopped) {
        return 0.0f;
    }
    if (IsCachingOrPreparing(this)) {
        return 0.0f;
    }
    if (!IsPrepared()) {
        return 0.0f;
    }
    if (m_Sound == nullptr || !m_Sound->IsAttached()) {
        return 0.0f;
    }
    return m_Sound->GetPlayPosition(offset);
}

// The three below wait as GetPlayTime does before they ask the sound.

/** Whether the sound has looped since it started. False while the voice still loads. */
bool Voice::HasLooped() {
    if (m_Stopped) {
        return false;
    }
    if (IsCachingOrPreparing(this)) {
        return false;
    }
    if (!IsPrepared()) {
        return false;
    }
    if (m_Sound == nullptr || !m_Sound->IsAttached()) {
        return false;
    }
    return m_Sound->HasLooped();
}

/** Forgets that the sound has looped. */
void Voice::ResetLooped() {
    if (m_Stopped) {
        return;
    }
    if (IsCachingOrPreparing(this)) {
        return;
    }
    if (!IsPrepared()) {
        return;
    }
    if (m_Sound != nullptr && m_Sound->IsAttached()) {
        m_Sound->ResetLooped();
    }
}

/** Whether the sound's data loops. False while the voice still loads. */
bool Voice::IsLoop() {
    if (m_Stopped) {
        return false;
    }
    if (IsCachingOrPreparing(this)) {
        return false;
    }
    if (!IsPrepared()) {
        return false;
    }
    if (m_Sound == nullptr || !m_Sound->IsAttached()) {
        return false;
    }
    return m_Sound->IsLoop();
}

/**
 * The volume the voice is played at: its own, its data's, its slots', its actor's and those of the
 * voices it belongs to.
 */
f32 Voice::CalcVolume() const {
    if (m_WaitStart) {
        return 0.0f;
    }
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    Actor* actor = self->m_Actor.Get<Actor>();
    if (actor != nullptr && !actor->m_IsActive) {
        return 0.0f;
    }
    if (m_Invalid) {
        return 0.0f;
    }
    f32 volume = Param::CalcVolume() * m_Data->m_Volume;
    if (!g_Proxy->IsPlayModeIgnored()) {
        s32 mode = g_Proxy->GetPlayMode();
        if (mode == PLAY_MODE_FIELD) {
            volume *= m_Data->m_ModeVolume[0];
        } else if (mode == PLAY_MODE_BATTLE) {
            volume *= m_Data->m_ModeVolume[1];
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
        volume *= actor->CalcVolume();
    }
    Voice* parent = self->m_Parent.Get<Voice>();
    f32 result;
    if (parent == nullptr) {
        result = IsHalfParentVolume() ? volume * 0.5f : volume;
    } else {
        // The parent is a sequence voice.
        result = volume * static_cast<SeqVoice*>(parent)->CalcVolume(slot);
        if (IsHalfParentVolume() && !parent->IsHalfParentVolume()) {
            result *= 0.5f;
        }
    }
    if (Voice* link = self->m_Link.Get<Voice>()) {
        result *= link->CalcVolume();
    }
    result *= m_EnvVolume.GetValue();
    // The event's volume, moved there over 500 ms.
    if (evt::ActionSet* event = self->m_ActionSet.Get<evt::ActionSet>()) {
        f32 evVol = event->GetVolume();
        self->m_ActionVolume.Set(evVol, 0.0f);
        self->m_ActionVolume.Set(1.0f, 500.0f);
        result *= evVol;
    } else {
        result *= m_ActionVolume.GetValue();
    }
    return result;
}

/** Whether the voice plays at half its volume. */
bool Voice::IsHalfParentVolume() const {
    return m_Data->IsOption(data::VoiceBuffer::OPTION_HALF_PARENT_VOLUME);
}

/** The pan of the voice with its parent and the voice it is linked to. */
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

/** The surround pan of the voice with its parent and the voice it is linked to. */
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

/** The pitch of the voice with its slots, its parent and the voice it is linked to. */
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

/** The low-pass value of the voice with all that adds to it, and what stands in between. */
f32 Voice::CalcLpf() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    f32 lpf = Param::CalcLpf() + m_Data->m_Lpf;
    if (Voice* parent = self->m_Parent.Get<Voice>()) {
        lpf += parent->CalcLpf();
    }
    if (self->m_Slot.Get<Slot>()) {
        lpf += self->m_Slot.Get<Slot>()->CalcLpf();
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
    if (self->m_ActionSet.isValid()) {
        lpf += self->m_ActionSet.Get<evt::ActionSet>()->GetLpf();
    }
    lpf += g_Proxy->GetVoiceOcclusion(self);
    return lpf;
}

/** The biquad filter value of the voice with all that adds to it. */
f32 Voice::CalcBiquad() const {
    Voice* self = const_cast<Voice*>(this);
    fnd::ScopedLock lock(self->m_Mutex);
    s32 type = m_Data->m_BiquadType;
    bool slotFilter = type == data::VoiceBuffer::BIQUAD_TYPE_HPF;
    f32 biquad = Param::CalcBiquad() + m_Data->m_Biquad;
    if (Slot* slot = self->m_Slot.Get<Slot>()) {
        // A slot with a high-pass filter of its own makes the voice's filter one until the slot's falls to 0.
        bool slotBiquad = slot->IsFilterActive();
        s32 isHpf = (type == data::VoiceBuffer::BIQUAD_TYPE_HPF);
        if (slotBiquad) {
            m_Data->m_BiquadType = data::VoiceBuffer::BIQUAD_TYPE_HPF;
            isHpf = 1;
        }
        f32 slotValue = slot->CalcBiquad();
        f32 slotFade;
        if (isHpf) {
            slotFade = slot->CalcHpf();
        } else {
            slotFade = 0.0f;
        }
        biquad += slotValue;
        if (slotBiquad && slotFade == 0.0f) {
            m_Data->m_BiquadType = m_BiquadType;
            isHpf = 0;
        }
        biquad += slotFade;
        slotFilter = isHpf != 0;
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
    if (self->m_ActionSet.isValid() && slotFilter) {
        biquad += self->m_ActionSet.Get<evt::ActionSet>()->GetBiquad();
    }
    return biquad;
}

/** What the voice sends to the first effect bus, with all that adds to it. */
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
    if (self->m_ActionSet.isValid()) {
        send += self->m_ActionSet.Get<evt::ActionSet>()->GetSendAuxA();
    }
    return send;
}

/** What the voice sends to the second effect bus, with all that adds to it. */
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

/** What the voice sends to the third effect bus, with all that adds to it. */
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

/** What the voice sends to the first sub mix. */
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
    return send * m_OffsetB.GetValue();
}

/** What the voice sends to the second sub mix. */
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

/** Whether the voice or one it belongs to is sent to the first effect bus alone. */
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

/** Whether the voice or one it belongs to is sent to the second effect bus alone. */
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

/** Whether the voice or one it belongs to is sent to the third effect bus alone. */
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

/** Whether the voice or one it belongs to is sent to the first sub mix bus alone. */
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

/** Whether the voice or one it belongs to is sent to the second sub mix bus alone. */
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
    return m_Switches[4].m_On;
}

/** The volume of the loudest track of the sound. */
f32 Voice::CalcLevel() {
    f32 level = fmaxf(m_Levels[0], 0.0f);
    for (s32 i = 1; i < LEVEL_COUNT; i++) {
        if (m_Levels[i] > level) {
            level = m_Levels[i];
        }
    }
    return level;
}

/** The volume of the voice on the television, times those of its parent and linked voice. */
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

/** The volume of the voice in handheld mode, times those of its parent and linked voice. */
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

/** The volume of the voice through headphones, times those of its parent and linked voice. */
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

/** The output scale of the voice, times those of its parent and linked voice. */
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

/** The kind of extra filter the data asks for. */
s32 Voice::GetBiquadType() {
    return m_Data->m_BiquadType;
}

/** Whether option `index` (data::VoiceBuffer::Option) of the data is on. */
bool Voice::IsOption(u32 index) {
    return m_Data->IsOption(index);
}

/** Sets option `index` (data::VoiceBuffer::Option) of the data. */
void Voice::SetOption(u32 index, s32 value) {
    m_Data->m_Options[index] = value;
}

/** Whether the back end's bus switches apply to the voice. */
bool Voice::IsUseSwitch() {
    return m_Data->m_UseSwitch > 0;
}

/** Whether the slot plays the voice. */
bool Voice::IsSlotActive() {
    return m_Slot.Get<Slot>()->IsPlayable(this);
}

/** The number of the voice's data. */
s32 Voice::GetDataNumber() const {
    return m_Info->m_Index;
}

/** The number of the data whose limits the voice shares. */
s32 Voice::GetDataGroupIndex() const {
    return m_Info->m_GroupIndex;
}

/** How far from the listener it can be heard. */
f32 Voice::GetMaxDistance() const {
    return m_MaxDistance;
}

}  // namespace snd
