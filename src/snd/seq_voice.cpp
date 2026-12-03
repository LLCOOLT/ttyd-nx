#include "snd/seq_voice.h"

#include <stdlib.h>
#include <string.h>

#include <new>

#include "nn/util/util_MathEst.h"

#include "snd/actor.h"
#include "snd/effect_signal.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/slot.h"
#include "snd/target/base.h"
#include "snd/target/sound_handle.h"
#include "snd/actor.h"

namespace snd {

namespace {

// The child a handle names, or null.
inline Voice* GetChild(Handle& handle) { return handle.Get<Voice>(); }

// A random index up to `max`.
inline s32 RandomIndex(s32 max) {
    f32 r = static_cast<f32>(rand()) * (1.0f / 2147483648.0f);
    return static_cast<s32>((static_cast<f32>(max) + 0.9f) * r);
}

}  // namespace

// 0x71000432a8: Param::IsEnvelopeEnd, inline in snd/param.h, is emitted here.

template <typename F>
void SeqVoice::ForEachChild(F func) {
    switch (m_Buffer->m_Type) {
    case data::SeqVoiceBuffer::TYPE_RANDOM:
        if (Voice* child = GetChild(m_Children->m_Random)) {
            func(child);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SHUFFLE:
        if (Voice* child = GetChild(m_Children->m_Shuffle)) {
            func(child);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_CYCLE:
        if (Voice* child = GetChild(m_Children->m_Cycle)) {
            func(child);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_PARALLEL:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                func(child);
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SELECT:
        if (Voice* child = GetChild(m_Children->m_Select)) {
            func(child);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SEQUENCE:
        if (Voice* child = GetChild(m_Children->m_Sequence)) {
            func(child);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_DISTANCE:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                func(child);
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_BLEND:
        if (Voice* child = GetChild(m_Children->m_Blend)) {
            func(child);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_LAYER:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                func(child);
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_EVENT:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Event[i])) {
                func(child);
            }
        }
        break;
    }
}

// 0x7100041f5c
SeqVoice::SeqVoice(Manager* owner, Slot* slot, const char* name, const data::SeqVoiceData* data,
                   data::SeqVoiceInfo* info, const data::VoiceBuffer* sub, Actor* actor, const PlayParam& param,
                   Listener* listener)
    : Voice(owner, name, param, listener), m_Buffer(nullptr), m_Info(info), m_Children(nullptr), m_Starting(true),
      m_ParentVolume(1.0f), m_Prepared(false) {
    m_Buffer = new (owner->m_SeqVoiceBufferAlloc.Alloc()) data::SeqVoiceBuffer();
    m_Buffer->Set(data, sub);
    memcpy(m_Data, &m_Buffer->m_Voice, sizeof(data::VoiceBuffer));
    m_Slot = Handle(slot);
    SetName(name);
    m_DataName = m_Buffer->m_Name;
    m_Label = m_Buffer->m_Name;
    m_Actor = Handle(reinterpret_cast<HandlePtr*>(actor));  // TODO: the actor's HandlePtr base (+0x890)
    m_Mode = param.m_Mode;
    Initialize(param);
}

// 0x7100042760
SeqVoice::SeqVoice(Manager* owner, Slot* slot, const char* name, const data::SeqVoiceData* data,
                   data::SeqVoiceInfo* info, const data::VoiceBuffer* sub, f32 x, f32 y, f32 z, const PlayParam& param,
                   Listener* listener)
    : Voice(owner, name, param, listener), m_Buffer(nullptr), m_Info(info), m_Children(nullptr), m_Starting(true),
      m_ParentVolume(1.0f), m_Prepared(false) {
    m_Buffer = new (owner->m_SeqVoiceBufferAlloc.Alloc()) data::SeqVoiceBuffer();
    m_Buffer->Set(data, sub);
    memcpy(m_Data, &m_Buffer->m_Voice, sizeof(data::VoiceBuffer));
    m_Slot = Handle(slot);
    SetName(name);
    m_DataName = m_Buffer->m_Name;
    m_Label = m_Buffer->m_Name;
    m_Mode = param.m_Mode;
    Initialize(param);
    SetPos(x, y, z);
    // The voice plays at its own position: it makes an actor of its own.
    m_Actor = owner->GetActorHandle(nullptr, 0, -1);
    // TODO: the rest (0x7100042760 + 0x13c): sets the new actor's position and m_OwnsActor.
}

// 0x7100041874
void SeqVoice::Initialize(const PlayParam& param) {
    // TODO: m_Target = g_Target->CreateSoundHandle() (back-end slot 35, 0x118), whose +0x20 is
    // set to this.
    f32 range = g_Proxy->GetOutputMode() == 1 ? m_Data->m_RangeMode1 : m_Data->m_RangeMode2;
    if (range > 0.0f) {
        m_Length = CalcDistance();
    }
    SetRandomVolume(m_Data->m_RandomVolume[0], m_Data->m_RandomVolume[1]);
    SetRandomPan(m_Data->m_RandomPan[0], m_Data->m_RandomPan[1]);
    SetRandomSpan(m_Data->m_RandomSpan[0], m_Data->m_RandomSpan[1]);
    SetRandomPitch(m_Data->m_RandomPitch[0], m_Data->m_RandomPitch[1]);
    SetRandomDelay(m_Data->m_RandomDelay[0], m_Data->m_RandomDelay[1]);
    SetVolumeSwing(m_Data->m_VolumeSwing[0], m_Data->m_VolumeSwing[1], m_Data->m_VolumeSwing[2],
                   m_Data->m_VolumeSwing[3]);
    SetPitchSwing(m_Data->m_PitchSwing[0], m_Data->m_PitchSwing[1], m_Data->m_PitchSwing[2],
                  m_Data->m_PitchSwing[3]);
    SetSpanSwing(m_Data->m_SpanSwing[0], m_Data->m_SpanSwing[1], m_Data->m_SpanSwing[2], m_Data->m_SpanSwing[3]);
    m_Initialized = true;
    SetFadeVolume(0.0f, Fade(0.0f));
    SetBaseVolume(param.m_Volume + m_RandomVolume);
    SetFadeVolume(1.0f, param.m_Fade);
    // TODO: the pan, surround pan and pitch from the random values (Param slots 23, 25, 27).
    SetDelay(param.m_Delay + m_Data->m_Delay + m_RandomDelay);
    SetPriority(m_Data->m_Priority);
    SetEnvelope(m_Data->m_Envelope[0], m_Data->m_Envelope[1], m_Data->m_Envelope[2], m_Data->m_Envelope[3],
                m_Data->m_Envelope[4]);

    Children* children = new (snd::Alloc(sizeof(Children), ALLOC_ALIGNMENT)) Children();
    Children* old = m_Children;
    m_Children = children;
    if (old != nullptr) {
        snd::Free(old);
    }
    memset(m_Children, 0, sizeof(Children));
    // TODO: the sound and effect signals of the data (m_SoundSignalName, m_EffectSignalName) unless
    // the play parameters exclude them (0x7100041b84 on).
}

// 0x7100042278
void data::SeqVoiceBuffer::Set(const SeqVoiceData* data, const VoiceBuffer* sub) {
    if (data->m_Name == nullptr) {
        m_Name[0] = '\0';
    } else {
        strcpy(m_Name, data->m_Name);
    }
    m_Kind = data->m_Kind;
    m_Type = data->m_Type;
    m_Voice.SetLabels(&data->m_Voice);
    if (sub != nullptr) {
        m_Voice.Merge(sub);
    }
    m_ElementCount = data->m_ElementCount;
    if (m_ElementCount == 0) {
        m_Elements = nullptr;
        return;
    }
    m_Elements = static_cast<VoiceBuffer*>(snd::Alloc(m_ElementCount * sizeof(VoiceBuffer), ALLOC_ALIGNMENT));
    memset(m_Elements, 0, m_ElementCount * sizeof(VoiceBuffer));
    for (s32 i = 0; i < m_ElementCount; i++) {
        VoiceBuffer& element = m_Elements[i];
        element.SetLabels(&data->m_Elements[i]);
        // TODO: the sequence's set fields go on to the element: the fields at 0x274, 0x278,
        // 0x2f0 and 0x310-0x33c and 0x4d0-0x51c of the buffer, each copied when above
        // data::UNSET_VALUE.
    }
}

// 0x7100042990 (and the deleting destructor, 0x71000430bc)
SeqVoice::~SeqVoice() {
    StopWithTime(0.0f, true);
    // TODO: undo the element's count on its event flag (m_Data->m_EventFlagName, by
    // m_EventValue as m_EventCountMode says) through the event manager (0x710008df54).
    if (m_Children != nullptr) {
        Children* children = m_Children;
        m_Children = nullptr;
        snd::Free(children);
    }
    if (m_OwnsActor && m_Actor.isValid()) {
        m_Owner->ReleaseActor(m_Actor, false);
        m_Actor.clear();
    }
    if (m_Buffer != nullptr) {
        if (m_Buffer->m_Elements != nullptr) {
            snd::Free(m_Buffer->m_Elements);
            m_Buffer->m_Elements = nullptr;
        }
        m_Owner->m_SeqVoiceBufferAlloc.Free(m_Buffer);
        m_Buffer = nullptr;
    }
    // TODO: release m_SoundSignal and m_EffectSignal to the managers at Manager+0x988 and
    // +0x990 (0x7100095244, 0x710008ad24) and clear them.
}

// 0x7100042bb8
void SeqVoice::StopWithTime(f32 time, bool force) {
    if (m_Stopped || IsEnvelopeRelease() || IsEnvelopeStopped() || IsEnvelopeDone()) {
        return;
    }
    if (m_Data->m_Envelope[4] > data::UNSET_VALUE) {
        m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_RELEASE;
        if (!force && time / g_Proxy->GetFrameMilliSeconds() <=
                          m_Data->m_Envelope[4] / g_Proxy->GetFrameMilliSeconds()) {
            return;
        }
        m_Envelope.SetRelease(time);
        return;
    }
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_STOPPED;
    ForEachChild([time, force](Voice* child) { child->Stop(Fade(time), force); });
}

// 0x7100043130
void SeqVoice::Release() {
    Slot* slot = m_Slot.Get<Slot>();
    slot->RemoveVoice(this);
}

// 0x7100043164
void SeqVoice::Update() { UpdateVoice(false); }

// 0x7100043174
void SeqVoice::ReleaseIfStopped() {
    if (m_Stopped) {
        Release();
    }
}

// 0x710004318c
void SeqVoice::IsPlayable(f32 frames) {
    if (m_Stopped || m_Waiting || m_State == STATE_PREPARE || m_Muted || m_Paused || m_Paused2) {
        return;
    }
    if (!IsEnvelopeEnd() && m_Data->m_AutoStop >= 0.0f &&
        GetPlayFrames() >= m_Data->m_AutoStop / g_Proxy->GetFrameMilliSeconds()) {
        m_KillRequested = true;
        StopWithTime(0.0f, false);
        return;
    }
    Param::UpdateAfterDelay(frames);
    if (m_Target != nullptr) {
        // FIXME: the draft passed `frames`; target::SoundHandle::Update takes nothing.
        m_Target->Update();
    }
}

// 0x71000432ec
bool SeqVoice::UpdateVoice(bool force) {
    if (m_Owner == nullptr) {
        return false;
    }
    if (m_Stopped) {
        return false;
    }
    if (m_KillRequested) {
        KillVoice();
        SetStopped();
        return false;
    }
    if (m_State == STATE_WAIT) {
        if (GetDelay() > 0.0f) {
            return true;
        }
        if (m_Sound != nullptr) {
            m_Sound->StartTimer();
        }
        m_State = STATE_PLAY;
    }
    Actor* actor = m_Actor.Get<Actor>();
    if (m_OwnsActor && actor != nullptr && !actor->m_Following) {
        actor->SetPos(GetPos());
    }
    if (EffectSignal* signal = m_EffectSignal.Get<EffectSignal>()) {
        signal->SetPos(GetPos());
    }
    evt::Event* event = m_Event.Get<evt::Event>();
    if (event != nullptr) {
        event->SetPos(GetPos());
    }
    if (m_Starting) {
        m_Starting = false;
        if ((IsAutoStop() && IsOutOfRange()) || !IsSlotActive()) {
            SetStopped();
            return false;
        }
        if (!IsNoPlayList()) {
            m_Owner->OnVoiceStart(m_Buffer->m_Name, 1, 0, m_Invalid);
        }
        g_Proxy->OnVoiceStart(this);
        Param::Update(0.0f);
    }
    if (IsPositionVolume() && actor != nullptr) {
        UpdatePositionVolume(actor);
    }
    if (m_Data->m_AutoStop < 0.0f || IsEnvelopeEnd()) {
        if (m_Data->m_AutoRelease != 0 && m_Data->m_AutoReleaseWait != 0 && !IsEnvelopeEnd()) {
            return true;
        }
        if (IsEnvelopeRelease() || m_State == STATE_END) {
            KillVoice();
            return false;
        }
    } else if (m_TimeOver) {
        StopNow();
        return false;
    }
    if (m_LinkActive && !m_Link.isValid()) {
        m_LinkActive = false;
        Stop(Fade(0.0f), false);
        return false;
    }
    if (!m_Muted && !m_Paused && !m_Paused2) {
        if (m_State != STATE_NONE && !m_Stopped) {
            switch (m_Buffer->m_Type) {
            case data::SeqVoiceBuffer::TYPE_RANDOM:
                UpdateRandom();
                break;
            case data::SeqVoiceBuffer::TYPE_SHUFFLE:
                UpdateShuffle();
                break;
            case data::SeqVoiceBuffer::TYPE_CYCLE:
                UpdateCycle();
                break;
            case data::SeqVoiceBuffer::TYPE_PARALLEL:
                UpdateParallel();
                break;
            case data::SeqVoiceBuffer::TYPE_SELECT:
                UpdateSelect();
                break;
            case data::SeqVoiceBuffer::TYPE_SEQUENCE:
                UpdateSequence();
                break;
            case data::SeqVoiceBuffer::TYPE_DISTANCE:
                UpdateDistance();
                break;
            case data::SeqVoiceBuffer::TYPE_BLEND:
                UpdateBlend();
                break;
            case data::SeqVoiceBuffer::TYPE_LAYER:
                UpdateLayer();
                break;
            case data::SeqVoiceBuffer::TYPE_EVENT:
                UpdateEvent();
                break;
            }
        }
        if (event != nullptr) {
            for (s32 i = 0; i < 4; i++) {
                s32 ch = event->GetChannelVoice(i);
                if (ch >= 0) {
                    if (Voice* child = GetChildHandle(ch).Get<Voice>()) {
                        child->SetVolume(event->GetChannelVolume(i), Fade(0.0f));
                        child->SetLpf(event->GetChannelLpf(i), 0.0f);
                        child->SetSendAuxA(event->GetChannelSendAuxA(i), 0.0f);
                    }
                }
            }
        }
        return !force || !m_Stopped;
    }
    return true;
}

// 0x7100043994
void SeqVoice::KillVoice() {
    if (m_Stopped) {
        return;
    }
    m_Paused2 = false;
    m_Muted = false;
    m_Paused = false;
    m_Parent.Invalidate();
    m_Link.Invalidate();
    SetStopped();
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_DONE;
    m_State = STATE_NONE;
    ForEachChild([](Voice* child) { child->Kill(); });
}

// 0x7100043c10
bool SeqVoice::IsOutOfRange() {
    f32 range = g_Proxy->GetOutputMode() == 1 ? m_Data->m_RangeMode1 : m_Data->m_RangeMode2;
    if (range > 0.0f) {
        Actor* actor = m_Actor.Get<Actor>();
        if (actor != nullptr) {
            f32 x, y, z;
            actor->GetScreenPos(x, y, z);
            Handle listenerHandle = m_Owner->GetListenerHandle(actor->m_Target->m_Index);
            Listener* listener = listenerHandle.Get<Listener>();
            f32 lx, ly, lz;
            listener->GetPos(lx, ly, lz);
            f32 distance = fnd::CalcDistance(x, y, z, lx, ly, lz);
            if (distance > GetDistance()) {
                g_Proxy->Print("#SoundLibrary warning : SeqVoice AutoStop Out of range : %s\n", m_DataName);
                return true;
            }
        }
    }
    return false;
}

// The end of a single-child play: the release if the data has an auto stop and the envelope is
// still going, else the stop.
#define SEQ_VOICE_END_SINGLE()                                                       \
    do {                                                                             \
        if (m_Data->m_AutoStop >= 0.0f && !IsEnvelopeEnd()) {                        \
            m_State = STATE_END;                                                     \
            return;                                                                  \
        }                                                                            \
        Kill();                                                                      \
    } while (0)

// 0x7100043d58
void SeqVoice::UpdateRandom() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            s32 index = RandomIndex(m_Info->m_Count - 1);
            if (m_Info->m_Count > 2) {
                s32 next = index + 1 < m_Info->m_Count ? index + 1 : 0;
                if (m_Info->m_Index == index) {
                    index = next;
                }
            }
            m_Info->m_Index = index;
            u8 element = m_Info->m_Order[m_Info->m_Index];
            m_Children->m_Random =
                PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &m_Length, false);
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Random);
    if (child != nullptr && child->IsActive()) {
        m_PlayTime = child->GetStopTime();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

// 0x7100043f24
void SeqVoice::UpdateShuffle() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            u8 element = m_Info->m_Order[m_Info->m_Index];
            m_Children->m_Shuffle =
                PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &m_Length, false);
            m_Info->m_Index++;
            if (m_Info->m_Index >= m_Info->m_Count) {
                // Shuffles again, without starting with the element that played last.
                u8 last = m_Info->m_Order[m_Info->m_Count - 1];
                for (s32 i = 0; i < m_Info->m_Count; i++) {
                    m_Info->m_Order[i] = static_cast<u8>(i);
                }
                for (s32 i = 0; i < 1000; i++) {
                    s32 a = RandomIndex(m_Info->m_Count - 1);
                    s32 b = RandomIndex(m_Info->m_Count - 1);
                    u8 swap = m_Info->m_Order[a];
                    m_Info->m_Order[a] = m_Info->m_Order[b];
                    m_Info->m_Order[b] = swap;
                }
                if (m_Info->m_Order[0] == last) {
                    m_Info->m_Order[0] = m_Info->m_Order[1];
                    m_Info->m_Order[1] = last;
                }
                m_Info->m_Index = 0;
            }
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Shuffle);
    if (child != nullptr && child->IsActive()) {
        m_PlayTime = child->GetStopTime();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

// 0x7100044198
void SeqVoice::UpdateCycle() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            u8 element = m_Info->m_Order[m_Info->m_Index];
            m_Children->m_Cycle =
                PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &m_Length, false);
            m_Info->m_Index++;
            if (m_Info->m_Index >= m_Info->m_Count) {
                m_Info->m_Index = 0;
            }
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Cycle);
    if (child != nullptr && child->IsActive()) {
        m_PlayTime = child->GetStopTime();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

// 0x7100044324
void SeqVoice::UpdateParallel() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            m_Length = 0.0f;
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                u8 element = m_Info->m_Order[i];
                f32 length;
                m_Children->m_Parallel[i] =
                    PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &length, false);
                m_Children->m_ParallelLoop[i] = false;
                Voice* child = GetChild(m_Children->m_Parallel[i]);
                if (child != nullptr && child->IsActive()) {
                    m_Children->m_ParallelLoop[i] = child->m_Data->m_Loop != 0;
                }
                m_Children->m_ParallelEnded[i] = false;
                if (m_Length < length) {
                    m_Length = length;
                }
            }
        }
        m_State = STATE_PLAY;
    }
    m_PlayTime = 0.0f;
    // TODO: the rest (0x7100044324 + 0x170): takes the longest play time of the active children,
    // stops the looping ones once every other has ended, and ends the voice when none is active.
}

// 0x71000446f0
void SeqVoice::UpdateSelect() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                u8 element = m_Info->m_Order[i];
                data::VoiceBuffer* data = &m_Buffer->m_Elements[element];
                // The first element whose condition holds, or the last.
                if (!m_Owner->CheckCondition(data->m_Name + 0x44) || i == m_Info->m_Count - 1) {
                    m_Children->m_Select = PlayChild(data, &m_Info->m_Elements[element], &m_Length, false);
                    break;
                }
            }
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Select);
    if (child != nullptr && child->IsActive()) {
        m_PlayTime = child->GetStopTime();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

// 0x71000448c4
void SeqVoice::UpdateSequence() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            u8 element = m_Info->m_Order[m_Children->m_SequenceIndex];
            m_Children->m_Sequence =
                PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &m_Length, false);
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Sequence);
    if (child != nullptr && child->IsActive()) {
        m_PlayTime = child->GetStopTime();
        return;
    }
    m_Children->m_SequenceIndex++;
    if (m_Children->m_SequenceIndex < m_Info->m_Count) {
        m_State = STATE_START;
        UpdateSequence();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

// 0x7100044a78
void SeqVoice::UpdateDistance() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            m_Length = 0.0f;
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                u8 element = m_Info->m_Order[i];
                f32 length;
                m_Children->m_Distance[i] =
                    PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &length, false);
                if (m_Length < length) {
                    m_Length = length;
                }
            }
        }
        m_State = STATE_PLAY;
    }
    if (m_Length > 0.0f) {
        if (Actor* actor = m_Actor.Get<Actor>()) {
            s32 count = m_Info->m_Count;
            if (count > 1) {
                Handle listenerHandle = m_Owner->GetListenerHandle(actor->m_Target->m_ListenerIndex);
                Listener* listener = listenerHandle.Get<Listener>();
                f32 lx, ly, lz;
                listener->GetPos(lx, ly, lz);
                f32 ax, ay, az;
                actor->GetPos(ax, ay, az);
                f32 dist = fnd::CalcDistance(lx, ly, lz, ax, ay, az);
                f32 step = (m_Length / static_cast<f32>(count - 1)) * 0.5f;
                f32 threshold = step;
                for (s32 i = 0; i < count - 1; i++) {
                    if (dist < threshold) {
                        f32 t = (threshold - dist) / step;
                        if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                            child->SetDataVolume(nn::util::SinEst((t * 90.0f * 3.1415927f) / 180.0f));
                        }
                        if (Voice* child = GetChild(m_Children->m_Distance[i + 1])) {
                            child->SetDataVolume(
                                nn::util::SinEst(((1.0f - t) * 90.0f * 3.1415927f) / 180.0f));
                        }
                        for (s32 j = i + 2; j < count; j++) {
                            if (Voice* child = GetChild(m_Children->m_Distance[j])) {
                                child->SetDataVolume(0.0f);
                            }
                        }
                        break;
                    }
                    if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                        child->SetDataVolume(0.0f);
                    }
                    if (i == count - 2) {
                        if (Voice* child = GetChild(m_Children->m_Distance[count - 1])) {
                            child->SetDataVolume(1.0f);
                        }
                    }
                    threshold += step;
                }
            }
        }
    }
    m_PlayTime = 0.0f;
    if (m_Info->m_Count > 0) {
        bool active = false;
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Distance[i]);
            if (child != nullptr && child->IsActive()) {
                if (m_PlayTime < child->GetStopTime()) {
                    m_PlayTime = child->GetStopTime();
                }
                active = true;
            }
        }
        if (active) {
            return;
        }
    }
    SEQ_VOICE_END_SINGLE();
}

// 0x7100045064
void SeqVoice::UpdateBlend() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            u8 element = m_Info->m_Order[0];
            m_Children->m_Blend =
                PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &m_Length, false);
        }
        m_State = STATE_PLAY;
    }
    if (m_Length > 0.0f) {
        if (Actor* actor = m_Actor.Get<Actor>()) {
            if (m_Info->m_Count >= 2) {
                Voice* child = GetChild(m_Children->m_Blend);
                Handle listenerHandle = m_Owner->GetListenerHandle(actor->m_Target->m_Index);
                Listener* listener = listenerHandle.Get<Listener>();
                f32 lx, ly, lz;
                listener->GetPos(lx, ly, lz);
                f32 ax, ay, az;
                actor->GetScreenPos(ax, ay, az);
                f32 dist = fnd::CalcDistance(lx, ly, lz, ax, ay, az);
                s32 segments = m_Info->m_Count - 1;
                f32 step = m_Length / static_cast<f32>(segments);
                f32 half = step * 0.5f;
                f32 cur = half;
                for (s32 i = 0; i < segments; i++) {
                    if (dist < cur) {
                        f32 t = (cur - dist) / half;
                        const data::VoiceBuffer& a = m_Buffer->m_Elements[m_Info->m_Order[i]];
                        const data::VoiceBuffer& b = m_Buffer->m_Elements[m_Info->m_Order[i + 1]];
                        child->m_Data->m_Volume = Interpolate(0, a.m_Volume, b.m_Volume, t, 1.0f);
                        child->m_Data->m_Pitch = Interpolate(0, a.m_Pitch, b.m_Pitch, t, 1.0f);
                        child->m_Data->m_Lpf = Interpolate(0, a.m_Lpf, b.m_Lpf, t, 1.0f);
                        child->m_Data->m_Biquad = Interpolate(0, a.m_Biquad, b.m_Biquad, t, 1.0f);
                        child->m_Data->m_SendAuxA = Interpolate(0, a.m_SendAuxA, b.m_SendAuxA, t, 1.0f);
                        break;
                    }
                    if (i == segments - 1) {
                        const data::VoiceBuffer& last = m_Buffer->m_Elements[m_Info->m_Order[segments]];
                        child->m_Data->m_Volume = last.m_Volume;
                        child->m_Data->m_Pitch = last.m_Pitch;
                        child->m_Data->m_Lpf = last.m_Lpf;
                        child->m_Data->m_Biquad = last.m_Biquad;
                        child->m_Data->m_SendAuxA = last.m_SendAuxA;
                    }
                    cur += step;
                }
            }
        }
    }
    Voice* child = GetChild(m_Children->m_Blend);
    if (child != nullptr && child->IsActive()) {
        m_PlayTime = child->GetPlayTime(false);
    } else {
        SEQ_VOICE_END_SINGLE();
    }
}

// 0x7100045404
void SeqVoice::UpdateLayer() {
    switch (m_State) {
    case STATE_START:
        if (!IsEnvelopeEnd()) {
            m_Length = 0.0f;
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                u8 element = m_Info->m_Order[i];
                f32 length;
                m_Children->m_Layer[i] =
                    PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &length, true);
                Voice* child = GetChild(m_Children->m_Layer[i]);
                if (child != nullptr && child->IsActive()) {
                    child->SetVolume(1.0f, Fade(0.0f));
                }
                if (length > m_Length) {
                    m_Length = length;
                }
            }
        }
        m_State = STATE_STARTED;
        // fallthrough
    case STATE_STARTED:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Layer[i]);
            if (child != nullptr && child->IsActive() && !child->IsPrepared()) {
                return;
            }
        }
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Layer[i]);
            if (child != nullptr && child->IsActive()) {
                child->Start();
            }
        }
        m_State = STATE_PLAY;
        break;
    case STATE_PLAY:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Layer[i]);
            if (child != nullptr && child->IsActive()) {
                return;
            }
        }
        SEQ_VOICE_END_SINGLE();
        break;
    }
}

// 0x7100045738
void SeqVoice::UpdateEvent() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                u8 element = m_Info->m_Order[i];
                const data::VoiceBuffer* data = &m_Buffer->m_Elements[element];
                m_Children->m_EventFlag[i] = evt::Manager::GetInstance()->GetFlag(data->m_EventFlagName);
                m_Children->m_EventStarted[i] = false;
            }
        }
        m_State = STATE_PLAY;
    }
    if (IsEnvelopeEnd()) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Layer[i]);
            if (child != nullptr && child->IsActive()) {
                return;
            }
        }
        SEQ_VOICE_END_SINGLE();
    } else {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            u8 element = m_Info->m_Order[i];
            const data::VoiceBuffer* data = &m_Buffer->m_Elements[element];
            if (evt::EventFlag* flag = m_Children->m_EventFlag[i].Get<evt::EventFlag>()) {
                if (m_Children->m_EventStarted[i]) {
                    if (flag->m_Value != data->m_EventValue) {
                        m_Children->m_EventStarted[i] = false;
                    }
                } else if (flag->m_Value == data->m_EventValue) {
                    m_Children->m_EventStarted[i] = true;
                    if (!m_Children->m_Event[i].isValid()) {
                        m_Children->m_Event[i] =
                            PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                      &m_Info->m_Elements[m_Info->m_Order[i]], &m_Length, false);
                    }
                }
            }
        }
        if (m_Data->m_AutoStop >= 0.0f) {
            SEQ_VOICE_END_SINGLE();
        }
    }
}

#undef SEQ_VOICE_END_SINGLE

// 0x7100045a24
bool SeqVoice::IsSlotActive() {
    Slot* slot = m_Slot.Get<Slot>();
    return slot->IsPlayable(this);
}

// 0x7100045a58
f32 SeqVoice::GetDistance() const {
    if (const_cast<SeqVoice*>(this)->IsPlaying()) {
        return 9999.0f;
    }
    return m_Length;
}

// 0x7100045a90
void SeqVoice::StopFrom(const Fade& fade, Actor* actor, bool force) {
    if (m_Actor.Get<Actor>() != actor) {
        return;
    }
    StopWithFade(fade, force);
}

// 0x7100045af8
void SeqVoice::StopWithFade(const Fade& fade, bool force) {
    if (m_Stopped || IsEnvelopeRelease() || IsEnvelopeStopped() || IsEnvelopeDone()) {
        return;
    }
    m_Paused2 = false;
    m_Muted = false;
    m_Paused = false;
    if (m_Data->m_Envelope[4] > data::UNSET_VALUE) {
        m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_RELEASE;
        m_Envelope.SetRelease(Fade(fade), force);
        return;
    }
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_STOPPED;
    ForEachChild([&fade, force](Voice* child) { child->Stop(Fade(fade), force); });
}

// 0x7100045f68
void SeqVoice::Stop(const Fade& fade, bool force) { StopWithFade(fade, force); }

// 0x7100045f70
void SeqVoice::KillFrom(Actor* actor) {
    if (m_Actor.Get<Actor>() != actor) {
        return;
    }
    KillVoice();
}

// 0x7100045fbc
void SeqVoice::Kill() { KillVoice(); }

// 0x7100045fc0
void SeqVoice::MuteFrom(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || m_Muted) {
        return;
    }
    m_Muted = true;
    ForEachChild([fade, actor](Voice* child) { child->MuteFrom(fade, actor); });
}

// 0x7100046264
void SeqVoice::Mute(f32 fade, bool force) {
    if (m_Stopped || m_State == STATE_NONE || m_Muted) {
        return;
    }
    m_Muted = true;
    ForEachChild([fade, force](Voice* child) { child->Mute(fade, force); });
}

// 0x7100046508
void SeqVoice::ResumeMuteFrom(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || !m_Muted) {
        return;
    }
    m_Muted = false;
    ForEachChild([fade, actor](Voice* child) { child->ResumeMuteFrom(fade, actor); });
}

// 0x71000467a8
void SeqVoice::ResumeMute(f32 fade) {
    if (m_Stopped || m_State == STATE_NONE || !m_Muted) {
        return;
    }
    m_Muted = false;
    ForEachChild([fade](Voice* child) { child->ResumeMute(fade); });
}

// 0x7100046a30
void SeqVoice::PauseFrom(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused) {
        return;
    }
    m_Paused = true;
    ForEachChild([fade, actor](Voice* child) { child->PauseFrom(fade, actor); });
}

// 0x7100046cd4
void SeqVoice::Pause(f32 fade, bool force) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused) {
        return;
    }
    m_Paused = true;
    ForEachChild([fade, force](Voice* child) { child->Pause(fade, force); });
}

// 0x7100046f78
void SeqVoice::ResumePauseFrom(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused) {
        return;
    }
    m_Paused = false;
    ForEachChild([fade, actor](Voice* child) { child->ResumePauseFrom(fade, actor); });
}

// 0x7100047218
void SeqVoice::ResumePause(f32 fade) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused) {
        return;
    }
    m_Paused = false;
    ForEachChild([fade](Voice* child) { child->ResumePause(fade); });
}

// 0x71000474a0
void SeqVoice::Pause2From(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused2) {
        return;
    }
    m_Paused2 = true;
    ForEachChild([fade, actor](Voice* child) { child->Pause2From(fade, actor); });
}

// 0x7100047744
void SeqVoice::Pause2(f32 fade) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused2) {
        return;
    }
    m_Paused2 = true;
    ForEachChild([fade](Voice* child) { child->Pause2(fade); });
}

// 0x71000479e8
void SeqVoice::ResumePause2From(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    ForEachChild([fade, actor](Voice* child) { child->ResumePause2From(fade, actor); });
}

// 0x7100047c9c
void SeqVoice::ResumePause2(f32 fade) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    ForEachChild([fade](Voice* child) { child->ResumePause2(fade); });
}

template <typename ChildCheck>
static inline bool IsSeqVoiceActiveImpl(SeqVoice* voice, ChildCheck&& checkChild) {
    if (voice->m_Data->m_AutoStop >= 0.0f && !voice->IsEnvelopeEnd()) {
        if (voice->m_KillRequested) {
            return false;
        }
        return true;
    }
    if (voice->IsWaitStart() || voice->IsPlaying()) {
        return true;
    }
    if (voice->m_Data->m_AutoRelease != 0 && voice->m_Data->m_AutoReleaseWait != 0) {
        return true;
    }
    switch (voice->m_Buffer->m_Type) {
    case data::SeqVoiceBuffer::TYPE_RANDOM:
        if (Voice* child = GetChild(voice->m_Children->m_Random)) {
            if (checkChild(child)) {
                return true;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SHUFFLE:
        if (Voice* child = GetChild(voice->m_Children->m_Shuffle)) {
            if (checkChild(child)) {
                return true;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_CYCLE:
        if (Voice* child = GetChild(voice->m_Children->m_Cycle)) {
            if (checkChild(child)) {
                return true;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_PARALLEL:
        for (s32 i = 0; i < voice->m_Info->m_Count; i++) {
            if (Voice* child = GetChild(voice->m_Children->m_Parallel[i])) {
                if (checkChild(child)) {
                    return true;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SELECT:
        if (Voice* child = GetChild(voice->m_Children->m_Select)) {
            if (checkChild(child)) {
                return true;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SEQUENCE:
        if (voice->m_Children->m_SequenceIndex < voice->m_Info->m_Count) {
            return true;
        }
        if (Voice* child = GetChild(voice->m_Children->m_Sequence)) {
            if (checkChild(child)) {
                return true;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_DISTANCE:
        for (s32 i = 0; i < voice->m_Info->m_Count; i++) {
            if (Voice* child = GetChild(voice->m_Children->m_Distance[i])) {
                if (checkChild(child)) {
                    return true;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_BLEND:
        if (voice->m_Children->m_SequenceIndex < voice->m_Info->m_Count) {
            return true;
        }
        if (Voice* child = GetChild(voice->m_Children->m_Blend)) {
            if (checkChild(child)) {
                return true;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_LAYER:
        for (s32 i = 0; i < voice->m_Info->m_Count; i++) {
            if (Voice* child = GetChild(voice->m_Children->m_Layer[i])) {
                if (checkChild(child)) {
                    return true;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_EVENT:
        for (s32 i = 0; i < voice->m_Info->m_Count; i++) {
            if (Voice* child = GetChild(voice->m_Children->m_Event[i])) {
                if (checkChild(child)) {
                    return true;
                }
            }
        }
        break;
    }
    return false;
}

// 0x7100047f24
bool SeqVoice::IsActiveFrom(Actor* actor) {
    if (m_Stopped || m_Actor.Get<Actor>() != actor || m_State == STATE_NONE) {
        return false;
    }
    return IsSeqVoiceActiveImpl(this, [actor](Voice* child) { return child->IsActiveFrom(actor); });
}

// 0x7100048404
bool SeqVoice::IsActive() {
    if (m_Stopped || m_State == STATE_NONE) {
        return false;
    }
    return IsSeqVoiceActiveImpl(this, [](Voice* child) { return child->IsActive(); });
}

// 0x71000488ec
bool SeqVoice::IsMuted() const { return m_Muted; }

// 0x71000488f4
bool SeqVoice::IsPaused() const { return m_Paused; }

// 0x71000488fc
u32 SeqVoice::CountLabel(const char* label) {
    u32 count = 0;
    ForEachChild([label, &count](Voice* child) {
        count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
    });
    return count;
}

// 0x7100048b94
f32 SeqVoice::CalcVolume() { return CalcVolume(nullptr); }

// 0x7100048b9c
f32 SeqVoice::CalcVolume(Slot* skip) {
    m_Mutex.Lock();
    f32 volume = 0.0f;
    Actor* actor = m_Actor.Get<Actor>();
    if ((actor == nullptr || actor->m_IsActive) && !m_Silent) {
        volume = Param::CalcVolume() * m_Data->m_Volume;
        if (!g_Proxy->IsMonoOutput()) {
            s32 mode = g_Proxy->GetOutputMode();
            if (mode == 1) {
                volume *= m_Data->m_VolumeMode1;
            } else if (mode == 2) {
                volume *= m_Data->m_VolumeMode2;
            }
        }
        Slot* slot = m_Slot.Get<Slot>();
        if (slot != nullptr && slot != skip) {
            volume *= slot->CalcVolume();
        }
        if (Slot* subSlot = m_SubSlot.Get<Slot>()) {
            volume *= subSlot->CalcVolume();
        }
        if (Slot* subSlot2 = m_SubSlot2.Get<Slot>()) {
            volume *= subSlot2->CalcVolume();
        }
        SeqVoice* parent = m_Parent.Get<SeqVoice>();
        if (parent != nullptr) {
            m_ParentVolume = parent->CalcVolume(slot);
        }
        volume *= m_ParentVolume;
        if (IsHalfParentVolume()) {
            volume *= 0.5f;
        }
        Voice* link = m_Link.Get<Voice>();
        if (link != nullptr) {
            volume *= link->CalcVolume();
        }
        if (evt::ActionSet* event = m_Event.Get<evt::ActionSet>()) {
            volume *= event->GetVolume();
        }
    }
    m_Mutex.Unlock();
    return volume;
}

// 0x7100048d94
f32 SeqVoice::CalcVibrationVolume(Slot* skip) {
    m_Mutex.Lock();
    f32 volume = 0.0f;
    Actor* actor = m_Actor.Get<Actor>();
    if ((actor == nullptr || actor->m_IsActive) && !m_Silent) {
        volume = Param::CalcVolume() * m_Data->m_Volume;
        if (!g_Proxy->IsMonoOutput()) {
            s32 mode = g_Proxy->GetOutputMode();
            if (mode == 1) {
                volume *= m_Data->m_VolumeMode1;
            } else if (mode == 2) {
                volume *= m_Data->m_VolumeMode2;
            }
        }
        Slot* slot = m_Slot.Get<Slot>();
        if (slot != nullptr && slot != skip) {
            volume *= slot->CalcVolume();
        }
        if (Slot* subSlot = m_SubSlot.Get<Slot>()) {
            volume *= subSlot->CalcVolume();
        }
        if (Slot* subSlot2 = m_SubSlot2.Get<Slot>()) {
            volume *= subSlot2->CalcVolume();
        }
        SeqVoice* parent = m_Parent.Get<SeqVoice>();
        if (parent != nullptr) {
            volume *= parent->CalcVibrationVolume(slot);
        }
    }
    m_Mutex.Unlock();
    return volume;
}

// 0x7100048f18
f32 SeqVoice::CalcTotalPan() {
    m_Mutex.Lock();
    f32 pan = Param::CalcPan();
    SeqVoice* parent = m_Parent.Get<SeqVoice>();
    if (parent != nullptr) {
        pan += parent->CalcTotalPan();
    }
    m_Mutex.Unlock();
    return pan;
}

// 0x7100048f70
f32 SeqVoice::CalcTotalPitch() {
    m_Mutex.Lock();
    f32 pitch = Param::CalcPitch();
    SeqVoice* parent = m_Parent.Get<SeqVoice>();
    if (parent != nullptr) {
        pitch += parent->CalcTotalPitch();
    }
    m_Mutex.Unlock();
    return pitch;
}

// 0x7100048fd4
void SeqVoice::SetFlags(u32 flags) {
    m_Flags = flags;
    ForEachChild([flags](Voice* child) { child->SetFlags(flags); });
}

// 0x710004925c
void SeqVoice::OnFlags(u32 flags) {
    m_Flags |= flags;
    ForEachChild([flags](Voice* child) { child->OnFlags(flags); });
}

// 0x71000494ec
void SeqVoice::OffFlags(u32 flags) {
    m_Flags &= ~flags;
    ForEachChild([flags](Voice* child) { child->OffFlags(flags); });
}

// 0x710004977c
void SeqVoice::SetHold(bool hold) {
    m_Hold = hold;
    ForEachChild([hold](Voice* child) { child->SetHold(hold); });
}

// 0x7100049a08
void SeqVoice::SetChildVolume(f32 vol, f32 fade, u32 index) {
    if (m_Buffer->m_Type != data::SeqVoiceBuffer::TYPE_LAYER) {
        return;
    }
    for (s32 i = 0; i < m_Info->m_Count; i++) {
        if (static_cast<u32>(i) != index) {
            continue;
        }
        Voice* child = GetChild(m_Children->m_Layer[i]);
        if (child != nullptr) {
            child->SetVolume(vol, Fade(fade));
        }
    }
}

// 0x7100049ad4
f32 SeqVoice::GetChildVolume(u32 index) {
    if (m_Buffer->m_Type != data::SeqVoiceBuffer::TYPE_LAYER) {
        return 0.0f;
    }
    for (s32 i = 0; i < m_Info->m_Count; i++) {
        if (static_cast<u32>(i) != index) {
            continue;
        }
        Voice* child = GetChild(m_Children->m_Layer[i]);
        if (child != nullptr) {
            return child->GetVolume();
        }
    }
    return 0.0f;
}

// 0x7100049b78
Handle SeqVoice::GetChildHandle(u32 index) {
    if (m_Buffer->m_Type == data::SeqVoiceBuffer::TYPE_LAYER && m_Info->m_Count > 0 &&
        index <= static_cast<u32>(m_Info->m_Count - 1)) {
        return m_Children->m_Layer[index];
    }
    return Handle();
}

// 0x7100049bc8
f32 SeqVoice::CalcDistance() {
    // The nearest child's distance.
    f32 distance = 0.0f;
    bool first = true;
    ForEachChild([&distance, &first](Voice* child) {
        f32 childDistance = child->CalcDistance();
        if (first || childDistance < distance) {
            distance = childDistance;
            first = false;
        }
    });
    return distance;
}

// 0x7100049e7c
f32 SeqVoice::GetPlayTime(bool total) {
    if (m_Target != nullptr) {
        // FIXME: the draft passed `total`; target::SoundHandle::GetPlayTime takes nothing.
        (void)total;
        return m_Target->GetPlayTime();
    }
    return 0.0f;
}

// 0x7100049e98
bool SeqVoice::IsPlayStarted() {
    s32 type = m_Buffer->m_Type;
    if (type == data::SeqVoiceBuffer::TYPE_LAYER) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Layer[i]);
            if (child != nullptr && !child->IsPlayStarted()) {
                return false;
            }
        }
    } else if (type == data::SeqVoiceBuffer::TYPE_PARALLEL) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Parallel[i]);
            if (child != nullptr && !child->IsPlayStarted()) {
                return false;
            }
        }
    }
    return true;
}

// 0x7100049fc8
void SeqVoice::UpdatePlayState() {
    s32 type = m_Buffer->m_Type;
    if (type == data::SeqVoiceBuffer::TYPE_LAYER) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                child->UpdatePlayState();
            }
        }
    } else if (type == data::SeqVoiceBuffer::TYPE_PARALLEL) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                child->UpdatePlayState();
            }
        }
    }
}

// 0x710004a0cc
f32 SeqVoice::GetStopTime() const {
    // The longest stop time of the children.
    f32 time = 0.0f;
    switch (m_Buffer->m_Type) {
    case data::SeqVoiceBuffer::TYPE_RANDOM:
        if (Voice* child = GetChild(m_Children->m_Random)) {
            time = child->GetStopTime();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SHUFFLE:
        if (Voice* child = GetChild(m_Children->m_Shuffle)) {
            time = child->GetStopTime();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_CYCLE:
        if (Voice* child = GetChild(m_Children->m_Cycle)) {
            time = child->GetStopTime();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_PARALLEL:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                f32 childTime = child->GetStopTime();
                if (time < childTime) {
                    time = childTime;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SELECT:
        if (Voice* child = GetChild(m_Children->m_Select)) {
            time = child->GetStopTime();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SEQUENCE:
        if (Voice* child = GetChild(m_Children->m_Sequence)) {
            time = child->GetStopTime();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_DISTANCE:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                f32 childTime = child->GetStopTime();
                if (time < childTime) {
                    time = childTime;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_BLEND:
        if (Voice* child = GetChild(m_Children->m_Blend)) {
            time = child->GetStopTime();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_LAYER:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                f32 childTime = child->GetStopTime();
                if (time < childTime) {
                    time = childTime;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_EVENT:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Event[i])) {
                f32 childTime = child->GetStopTime();
                if (time < childTime) {
                    time = childTime;
                }
            }
        }
        break;
    }
    return time;
}

// 0x710004a37c
s32 SeqVoice::GetDataType() const { return m_Info->m_DataType; }

// 0x710004a388
s32 SeqVoice::GetDataIndex() const { return m_Info->m_DataIndex; }

// 0x710004a394
VoiceHandle SeqVoice::PlayChild(const data::VoiceBuffer* data, data::SeqVoiceInfo::Element* element, f32* length,
                                bool layer) {
    *length = 0.0f;
    Handle slot = m_Slot;
    if (data->m_SlotName[0] != '\0') {
        slot.clear();
    }
    PlayParam param(Fade(0.0f), 0.0f, 1.0f, m_Mode, m_PlayFlags, m_PlayId);
    param.m_Restart = m_NoParentSlot;
    param.m_Prepare = layer;
    Handle actor = m_Actor;
    Handle self(static_cast<HandlePtr*>(this));
    VoiceHandle handle = m_Owner->PlayVoice(slot, "", data, element, actor, param, self);
    Voice* child = handle.Get<Voice>();
    if (child == nullptr || !child->IsActive()) {
        *length = m_Owner->m_DefaultLength;
    } else {
        child->SetFlags(GetFlags());
        child->SetHold(m_Hold);
        *length = child->GetDistance();
    }
    return handle;
}

// 0x710004a580 is SeqVoice::GetRuntimeTypeInfo, from SND_RUNTIME_TYPEINFO in the header.

// 0x710004a670
u32 Voice::GetFlags() const { return m_Flags; }

// 0x710004a678
bool Voice::IsFlags(u32 flags) const { return (m_Flags & flags) != 0; }

// 0x710004a688
bool Voice::IsHold() const { return m_Hold; }

// 0x710004a690
void data::VoiceBuffer::Merge(const VoiceBuffer* sub) {
    if (sub == nullptr) {
        m_Name[0] = '\0';
    } else {
        strcpy(m_Name, sub->m_Name);
    }
    m_Kind = sub->m_Kind;
    if (sub->m_SlotName[0] != '\0') {
        strcpy(m_SlotName, sub->m_SlotName);
    }
    // TODO: the rest (0x710004a690 + 0x58, 4.3 KiB): the names at 0xc8, 0x108 and 0x148, then
    // every number from 0x1cc on that is set in `sub` (above data::UNSET_VALUE), one by one.
    if (sub->m_Loop >= -9999) {
        m_Loop = sub->m_Loop;
    }
    if (sub->m_AutoRelease >= -9999) {
        m_AutoRelease = sub->m_AutoRelease;
    }
    if (sub->m_AutoReleaseWait >= -9999) {
        m_AutoReleaseWait = sub->m_AutoReleaseWait;
    }
    if (sub->m_Volume > UNSET_VALUE) {
        m_Volume = sub->m_Volume;
    }
}

}  // namespace snd

namespace snd {

namespace {

// Copies `src` into `dst`, an empty string for null.
inline void CopyName(char* dst, const char* src) {
    if (src == nullptr) {
        dst[0] = '\0';
    } else {
        strcpy(dst, src);
    }
}

}  // namespace

// 0x710004c244
void data::SlotBuffer::Set(const SlotData* data) {
    CopyName(m_Name, data->m_Name);
    CopyName(m_ParentName, data->m_ParentName);
    m_VoiceLimit = data->index;
    m_SlotVolume = data->volume;
    m_LpfOffset = data->lpf;
    m_HpfOffset = data->hpf;
    m_FilterCount = data->filterCount;
    for (s32 i = 0; i < SIGNAL_COUNT; i++) {
        CopyName(m_SignalNames[i], data->m_SignalNames[i]);
    }
}

// 0x710004c3c0
void Slot::Initialize() {
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        if (m_Data.m_SignalNames[i][0] != '\0') {
            m_TriggerSets[i] = GetManager()->m_TriggerManager->CreateTriggerSet(m_Data.m_SignalNames[i], GetName());
            if (m_TriggerSets[i].isValid()) {
                m_TriggerSets[i].Get<evt::TriggerSet>()->SetSeqVoice(Handle(this));
            }
        }
    }
    for (s32 i = 0; i < EVENT_SET_COUNT; i++) {
        if (m_Data.m_SignalNames[EVENT_SET_COUNT + i][0] != '\0') {
            m_ActionSets[i] =
                GetManager()->m_ActionManager->CreateActionSet(m_Data.m_SignalNames[EVENT_SET_COUNT + i], GetName());
            if (m_ActionSets[i].isValid()) {
                m_ActionSets[i].Get<evt::ActionSet>()->SetSlot(Handle(this));
            }
        }
    }
    if (m_Data.m_ParentName[0] != '\0') {
        m_Parent = Handle(GetManager()->FindSlot(m_Data.m_ParentName));
    } else {
        m_Parent = GetManager()->m_SystemSlot;
    }
}

// 0x710004c8fc
// The voice lists link through Voice::m_SlotNode (0xa40) and the voices' m_SlotSubNode (0xa50).
Slot::Slot(Manager* owner, const data::SlotData* data)
    : Obj(owner, data->m_Name), m_Voices(0xa40), m_SeqVoices(0xa50), m_VibVoices(0xa50) {
    // TODO: the members after m_Data (0x8a0-0xf40): the voice lists (two intrusive lists whose
    // nodes link at 0xa40 and 0xa50 of a voice), the mutex at 0xde8, the seven handles from 0xe08
    // and the four volume controllers at 0xe88 (Fade::CtrlTypeTime(1, 1, 0)).
    memset(&m_Data, 0, sizeof(m_Data));
    m_Data.Set(data);
    Initialize();
}

}  // namespace snd
