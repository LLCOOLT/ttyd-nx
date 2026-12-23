#include "snd/seq_voice.h"

#include <stdlib.h>
#include <string.h>

#include <new>

#include "nn/util/util_MathEst.h"

#include "snd/actor.h"
#include "snd/effect_signal.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/fnd/math.h"
#include "snd/game.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/slot.h"
#include "snd/sound_signal.h"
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
    f32 scaled = (static_cast<f32>(max) + 0.9f) * r;
    return static_cast<s32>(scaled);
}

}  // namespace

// 0x71000432a8: Param::IsEnvelopeEnd, inline in snd/param.h, is emitted here.

// Where a Voice's HandlePtr base sits in it.
const uintptr_t VOICE_HANDLE_OFFSET = 0x890;

template <typename F, typename G>
void SeqVoice::ForEachChild(F& func, G& cycleFunc) {
    switch (m_Buffer->m_Type) {
    case data::SeqVoiceBuffer::TYPE_RANDOM:
        if (HandlePtr* ptr = m_Children->m_Random.GetPtr()) {
            func(static_cast<Voice*>(ptr));
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SHUFFLE:
        if (HandlePtr* ptr = m_Children->m_Shuffle.GetPtr()) {
            func(static_cast<Voice*>(ptr));
        }
        break;
    case data::SeqVoiceBuffer::TYPE_CYCLE:
        if (HandlePtr* ptr = m_Children->m_Cycle.GetPtr()) {
            // FAKE: the cast written as address arithmetic: main keeps the cycle arm's own
            // subtraction (an inbounds cast is sunk into the call block the arms share).
            cycleFunc(reinterpret_cast<Voice*>(reinterpret_cast<uintptr_t>(ptr) - VOICE_HANDLE_OFFSET));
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
        if (HandlePtr* ptr = m_Children->m_Select.GetPtr()) {
            func(static_cast<Voice*>(ptr));
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SEQUENCE:
        if (HandlePtr* ptr = m_Children->m_Sequence.GetPtr()) {
            func(static_cast<Voice*>(ptr));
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
        if (HandlePtr* ptr = m_Children->m_Blend.GetPtr()) {
            func(static_cast<Voice*>(ptr));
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
                   VoiceBase* parent)
    : Voice(owner, name, param, parent), m_Buffer(nullptr), m_Info(info), m_Children(nullptr), m_Starting(true),
      m_ParentVolume(1.0f), m_Prepared(false) {
    m_Buffer = GetOwner()->m_SeqVoiceBufferAlloc.Alloc();
    m_Buffer->Set(data, sub);
    memcpy(m_Data, &m_Buffer->m_Voice, sizeof(data::VoiceBuffer));
    m_Slot = Handle(slot);
    SetName(name);
    m_DataName = m_Buffer->m_Name;
    m_Label = m_Buffer->m_Name;
    m_SubLabel = m_Buffer->m_Name;
    // The index is stored before the serial (Handle::Invalidate's order), as main's temporary does.
    Handle actorHandle;
    actorHandle.Invalidate();
    if (actor != nullptr) {
        actorHandle.Set(actor);
    }
    m_Actor = actorHandle;
    m_Mode = param.m_Mode;
    Initialize(param);
}

// 0x7100042760
SeqVoice::SeqVoice(Manager* owner, Slot* slot, const char* name, const data::SeqVoiceData* data,
                   data::SeqVoiceInfo* info, const data::VoiceBuffer* sub, f32 x, f32 y, f32 z, const PlayParam& param,
                   VoiceBase* parent)
    : Voice(owner, name, param, parent), m_Buffer(nullptr), m_Info(info), m_Children(nullptr), m_Starting(true),
      m_ParentVolume(1.0f), m_Prepared(false) {
    m_Buffer = GetOwner()->m_SeqVoiceBufferAlloc.Alloc();
    m_Buffer->Set(data, sub);
    memcpy(m_Data, &m_Buffer->m_Voice, sizeof(data::VoiceBuffer));
    m_Slot = Handle(slot);
    SetName(name);
    m_DataName = m_Buffer->m_Name;
    m_Label = m_Buffer->m_Name;
    m_SubLabel = m_Buffer->m_Name;
    m_Mode = param.m_Mode;
    Initialize(param);
    SetPos(x, y, z);
    // The voice plays at its own position: it makes an actor of its own.
    m_Actor = GetOwner()->GetActorHandle(nullptr, 0, -1);
    m_Actor.Get<Actor>()->SetPos(x, y, z);
    m_Actor.Get<Actor>()->Update();
    m_Actor.Get<Actor>()->UpdateActor(g_Proxy->GetFrameMilliSeconds());
    m_OwnsActor = true;
}

// 0x7100041874
void SeqVoice::Initialize(const PlayParam& param) {
    m_Target = target::g_Target->CreateSoundHandle();
    *reinterpret_cast<SeqVoice**>(reinterpret_cast<u8*>(m_Target) + 0x20) = this;
    f32 range = g_Proxy->GetOutputMode() == 1 ? m_Data->m_RangeMode1 : m_Data->m_RangeMode2;
    if (range > 0.0f) {
        m_Length = Voice::CalcMaxDistance();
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
    SetPan(m_RandomPan, 0.0f);
    SetSpan(0.0f + m_RandomSpan, 0.0f);
    SetPitch(m_RandomPitch, Fade(0.0f));
    SetDelay(param.m_Delay + m_Data->m_Delay + m_RandomDelay);
    SetPriority(m_Data->m_Priority);
    SetEnvelope(m_Data->m_Envelope[0], m_Data->m_Envelope[1], m_Data->m_Envelope[2], m_Data->m_Envelope[3],
                m_Data->m_Envelope[4]);

    void* childrenMem = snd::Alloc(sizeof(Children), ALLOC_ALIGNMENT);
    memset(childrenMem, 0, sizeof(Children));
    Children* children = new (childrenMem) Children();
    Children* old = m_Children;
    m_Children = children;
    if (old != nullptr) {
        snd::Free(old);
    }
    memset(m_Children, 0, sizeof(Children));
    if (HasEffectSignal() && !param.m_NoSlot) {
        m_EffectSignal = m_Owner->m_TriggerManager->CreateTriggerSet(m_Data->m_EffectSignalName, nullptr);
    }
    if (HasEvent() && !param.m_NoActor) {
        m_Event = m_Owner->m_ActionManager->CreateActionSet(m_Data->m_EventName, nullptr);
        if (m_Event.isValid()) {
            evt::ActionSet* set = m_Event.Get<evt::ActionSet>();
            Handle self;
            self.Invalidate();  // FAKE: Invalidate() orders m_Index before m_Serial.
            self.Set(this);
            set->SetVoice(self);
        }
    }
    SetFlags(g_Proxy->GetOutputChannelCount());
    if (!m_Slot.isValid() && m_Data->m_SlotName[0] != '\0') {
        m_Slot = Handle(m_Owner->FindSlot(m_Data->m_SlotName));
    }
    if (!m_Slot.isValid()) {
        Handle system = m_Owner->m_SystemSlot;
        m_Slot = system;
    }
    m_Slot.Get<Slot>()->AddVoice(this);
    if (m_Data->m_SubSlotName[0] != '\0') {
        m_SubSlot = Handle(m_Owner->FindSlot(m_Data->m_SubSlotName));
    }
    if (m_Data->m_SubSlot2Name[0] != '\0') {
        m_SubSlot2 = Handle(m_Owner->FindSlot(m_Data->m_SubSlot2Name));
    }
    if (Actor* actor = m_Actor.Get<Actor>()) {
        SetFlags(actor->GetFlags());
        if (m_OwnsActor) {
            actor->Update();
            actor->UpdateActor(g_Proxy->GetFrameMilliSeconds());
        }
    }
    if (IsUseDoppler()) {
        m_Signal = m_Owner->CreateSoundSignal(GetName(), 1, 1);
        if (SoundSignal* signal = m_Signal.Get<SoundSignal>()) {
            SoundSignal::SetVoiceAnime(signal, this, m_Data->m_LabelName);
        }
    }
    Handle flagHandle = evt::Manager::GetInstance()->GetFlag(m_Data->m_EventFlagName);
    if (evt::EventFlag* flag = flagHandle.Get<evt::EventFlag>()) {
        switch (m_Data->m_EventCountMode) {
        case 0:
            flag->m_Value = m_Data->m_EventValue;
            break;
        case 1:
            flag->m_Value = flag->m_Value + m_Data->m_EventValue;
            break;
        case 2:
            flag->m_Value = flag->m_Value - m_Data->m_EventValue;
            break;
        }
    }
    m_PlayCount = ++g_VoicePlayCount;
    VoiceBase::m_Prepared = true;
    m_State = STATE_WAIT;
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
        auto copyFloat = [](f32& dst, f32 src) {
            if (src > UNSET_VALUE) {
                dst = src;
            }
        };
        auto copyInt = [](s32& dst, s32 src) {
            if (src >= -9999) {
                dst = src;
            }
        };
        copyFloat(element.m_StartOffset, m_Voice.m_StartOffset);
        copyFloat(element.m_RandomOffset, m_Voice.m_RandomOffset);
        copyInt(element.m_BiquadType, m_Voice.m_BiquadType);
        copyInt(element.m_3DVolume, m_Voice.m_3DVolume);
        copyInt(element.m_3DPan, m_Voice.m_3DPan);
        copyInt(element.m_3DSpan, m_Voice.m_3DSpan);
        copyInt(element.m_3DBiquad, m_Voice.m_3DBiquad);
        copyInt(element.m_3DPriority, m_Voice.m_3DPriority);
        copyFloat(element.m_RangeMode1, m_Voice.m_RangeMode1);
        copyFloat(element.m_RangeMode2, m_Voice.m_RangeMode2);
        copyInt(element.m_DopplerFactor, m_Voice.m_DopplerFactor);
        copyInt(element.m_UserParam, m_Voice.m_UserParam);
        copyFloat(element.m_ActorParamA, m_Voice.m_ActorParamA);
        copyFloat(element.m_ActorParamB, m_Voice.m_ActorParamB);
        // Kept (possibly original): the loop is unrolled as in main.
        #pragma clang loop unroll(full)
        for (s32 j = 0; j < VoiceBuffer::OPTION_COUNT; j++) {
            if (j != 11) {
                copyInt(element.m_Options[j], m_Voice.m_Options[j]);
            }
        }
    }
}

// 0x7100042990 (and the deleting destructor, 0x71000430bc)
SeqVoice::~SeqVoice() {
    StopWithTime(0.0f, true);
    Handle flagHandle = evt::Manager::GetInstance()->GetFlag(m_Data->m_EventFlagName);
    if (evt::EventFlag* flag = flagHandle.Get<evt::EventFlag>()) {
        switch (m_Data->m_EventCountMode) {
        case 1:
            flag->m_Value = flag->m_Value - m_Data->m_EventValue;
            break;
        case 2:
            flag->m_Value = flag->m_Value + m_Data->m_EventValue;
            break;
        }
    }
    if (m_Children != nullptr) {
        Children* children = m_Children;
        m_Children = nullptr;
        snd::Free(children);
    }
    if (m_OwnsActor && m_Actor.isValid()) {
        m_Owner->ReleaseActor(m_Actor, false);
        m_Actor.clear();
    }
    if (data::SeqVoiceBuffer* buffer = m_Buffer) {
        if (buffer->m_Elements != nullptr) {
            snd::Free(buffer->m_Elements);
            buffer->m_Elements = nullptr;
        }
        m_Owner->m_SeqVoiceBufferAlloc.FreeIndexFirst(m_Buffer);
        m_Buffer = nullptr;
    }
    if (m_EffectSignal.isValid()) {
        m_Owner->m_TriggerManager->DestroyTriggerSet(m_EffectSignal);
        m_EffectSignal.clear();
    }
    if (m_Event.isValid()) {
        m_Owner->m_ActionManager->DestroyActionSet(m_Event);
        m_Event.clear();
    }
    Children* children = m_Children;
    m_Children = nullptr;
    if (children != nullptr) {
        snd::Free(children);
    }
}

// 0x7100042bb8
void SeqVoice::StopWithTime(f32 time, bool force) {
    if (m_Stopped || IsEnvelopeRelease() || IsEnvelopeStopped() || IsEnvelopeDone()) {
        return;
    }
    if (m_Data->m_Envelope[4] > data::UNSET_VALUE) {
        m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_RELEASE;
        if (force) {
            m_Envelope.SetRelease(time);
        } else if (time / g_Proxy->GetFrameMilliSeconds() >
                   m_Data->m_Envelope[4] / g_Proxy->GetFrameMilliSeconds()) {
            m_Envelope.SetRelease(time);
        }
        return;
    }
    m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_STOPPED;
    switch (m_Buffer->m_Type) {
    case data::SeqVoiceBuffer::TYPE_RANDOM:
        if (Voice* child = GetChild(m_Children->m_Random)) {
            child->Stop(Fade(time), force);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SHUFFLE:
        if (Voice* child = GetChild(m_Children->m_Shuffle)) {
            child->Stop(Fade(time), force);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_CYCLE:
        if (Voice* child = GetChild(m_Children->m_Cycle)) {
            child->Stop(Fade(time), force);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_PARALLEL:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                child->Stop(Fade(time), force);
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SELECT:
        if (Voice* child = GetChild(m_Children->m_Select)) {
            child->Stop(Fade(time), force);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SEQUENCE:
        if (Voice* child = GetChild(m_Children->m_Sequence)) {
            child->Stop(Fade(time), force);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_DISTANCE:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                child->Stop(Fade(time), force);
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_BLEND:
        if (Voice* child = GetChild(m_Children->m_Blend)) {
            child->Stop(Fade(time), force);
        }
        break;
    case data::SeqVoiceBuffer::TYPE_LAYER:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                child->Stop(Fade(time), force);
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_EVENT:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Event[i])) {
                child->Stop(Fade(time), force);
            }
        }
        break;
    }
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
void SeqVoice::UpdateParam(f32 frames) {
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
    if (m_Invalid) {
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
        m_State = STATE_START;
    }
    Actor* actor = m_Actor.Get<Actor>();
    if (m_OwnsActor && actor != nullptr && !actor->m_Following) {
        actor->SetPos(GetPos());
    }
    if (evt::TriggerSet* signal = m_EffectSignal.Get<evt::TriggerSet>()) {
        signal->SetPos(GetPos());
    }
    evt::ActionSet* event = m_Event.Get<evt::ActionSet>();
    if (event != nullptr) {
        event->SetPos(GetPos());
    }
    // FAKE: branch weight. Main calls Param::IsEnvelopeEnd out of line at the auto-stop test below:
    // that call site is under 2% of the entry there (cold threshold 45); with the plain test ours is
    // at 2.008% and inlines it. The real cause of main's lower frequency is not found.
    if (__builtin_expect_with_probability(m_Starting, 1, 0.7)) {
        m_Starting = false;
        if ((IsAutoStop() && IsOutOfRange()) || !IsSlotActive()) {
            SetStopped();
            return false;
        }
        if (!IsNoPlayList()) {
            m_Owner->AddPlayHistory(m_Buffer->m_Name, true, false, m_Invalid);
        }
        g_Proxy->OnVoiceStart(this);
        static_cast<Param*>(this)->UpdateAfterDelay(0.0f);
    }
    if (IsPositionVolume() && actor != nullptr) {
        UpdatePositionVolume(actor);
    }
    if (m_Data->m_AutoStop >= 0.0f && !IsEnvelopeEnd()) {
        if (m_TimeOver) {
            Kill();
            return false;
        }
    } else {
        if (m_Data->m_AutoRelease != 0 && m_Data->m_AutoReleaseWait != 0 && !IsEnvelopeEnd()) {
            return true;
        }
        if (IsEnvelopeDone() || m_State == STATE_END) {
            KillVoice();
            return false;
        }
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
                s32 ch = event->GetGroupOwner(i);
                if (ch >= 0) {
                    if (Voice* child = GetChildHandle(ch).Get<Voice>()) {
                        child->SetVolume(event->GetVolume(i), Fade(0.0f));
                        child->SetLpf(event->GetLpf(i), 0.0f);
                        child->SetSendAuxA(event->GetSendAuxA(i), 0.0f);
                    }
                }
            }
        }
        if (force && m_Stopped) {
            return false;
        }
        return true;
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
            f32 lx, ly, lz;
            actor->GetVelocity(x, y, z);
            Handle listenerHandle = m_Owner->GetListenerHandle(actor->m_Target->m_Index);
            Listener* listener = listenerHandle.Get<Listener>();
            listener->GetPos(lx, ly, lz);
            f32 distance = fnd::Distance(x, y, z, lx, ly, lz);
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
                // Not the element that played last.
                if (m_Info->m_Index == index) {
                    index = index + 1 < m_Info->m_Count ? index + 1 : 0;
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
        // FAKE: the children started inside an immediately called lambda (a helper boundary: the game
        // started them in an inline helper, so this block is inlined as a function of its own).
        [&] {
            if (!IsEnvelopeEnd()) {
                m_Length = 0.0f;
                for (s32 i = 0; i < m_Info->m_Count; i++) {
                    f32 length;
                    m_Children->m_Parallel[i] = PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                                          &m_Info->m_Elements[m_Info->m_Order[i]], &length, false);
                    m_Children->m_ParallelLoop[i] = false;
                    Voice* child = GetChild(m_Children->m_Parallel[i]);
                    if (child != nullptr && child->IsActive()) {
                        m_Children->m_ParallelLoop[i] = child->m_Data->m_SeqLoop != 0;
                    }
                    m_Children->m_ParallelEnded[i] = false;
                    if (length > m_Length) {
                        m_Length = length;
                    }
                }
            }
        }();
        m_State = STATE_PLAY;
    }
    m_PlayTime = 0.0f;
    bool running = false;
    bool ended = false;
    for (s32 i = 0; i < m_Info->m_Count; i++) {
        Voice* child = GetChild(m_Children->m_Parallel[i]);
        if (child != nullptr && child->IsActive()) {
            f32 playTime = m_PlayTime;
            bool done = m_Children->m_ParallelEnded[i];
            if (done) {
                ended = true;
            } else {
                running = true;
            }
            if (playTime < child->GetStopTime()) {
                m_PlayTime = child->GetStopTime();
            }
        }
    }
    if (!running) {
        if (ended) {
            return;
        }
        SEQ_VOICE_END_SINGLE();
        return;
    }
    if (IsEnvelopeEnd()) {
        return;
    }
    // Plays a looping child again once it is gone.
    for (s32 i = 0; i < m_Info->m_Count; i++) {
        Voice* child = GetChild(m_Children->m_Parallel[i]);
        if (child != nullptr && child->IsActive() && !child->m_TimeOver && !child->IsEnvelopeRelease()) {
            continue;
        }
        if (m_Children->m_ParallelLoop[i]) {
            f32 length;
            m_Children->m_Parallel[i] = PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                                  &m_Info->m_Elements[m_Info->m_Order[i]], &length, false);
            m_Children->m_ParallelEnded[i] = true;
            if (length > m_Length) {
                m_Length = length;
            }
        }
    }
}

// 0x71000446f0
void SeqVoice::UpdateSelect() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                data::SeqVoiceBuffer* buffer = m_Buffer;
                data::SeqVoiceInfo* info = m_Info;
                u8 element = info->m_Order[i];
                data::VoiceBuffer* data = &buffer->m_Elements[element];
                // The first element whose condition holds, or the last.
                if (!m_Owner->CountVoice(data->m_Name + 0x44) || i == m_Info->m_Count - 1) {
                    m_Children->m_Select = PlayChild(data, &info->m_Elements[element], &m_Length, false);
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
            s32 index = m_Children->m_SequenceIndex;
            data::SeqVoiceBuffer* buffer = m_Buffer;
            u8 element = m_Info->m_Order[index];
            m_Children->m_Sequence =
                PlayChild(&buffer->m_Elements[element], &m_Info->m_Elements[element], &m_Length, false);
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
                f32 length;
                m_Children->m_Distance[i] = PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                                      &m_Info->m_Elements[m_Info->m_Order[i]], &length, false);
                if (length > m_Length) {
                    m_Length = length;
                }
            }
        }
        m_State = STATE_PLAY;
    }
    if (m_Length > 0.0f) {
        if (Actor* actor = m_Actor.Get<Actor>()) {
            s32 count = m_Info->m_Count;
            s32 segments = count - 1;
            size_t n = static_cast<u32>(segments);
            if (segments > 0) {
                f32 lx, ly, lz;
                {
                    Handle listenerHandle = m_Owner->GetListenerHandle(actor->m_Target->m_Index);
                    Listener* listener = listenerHandle.Get<Listener>();
                    listener->GetPos(lx, ly, lz);
                }
                f32 ax, ay, az;
                actor->GetPos(ax, ay, az);
                f32 dist = fnd::Distance(lx, ly, lz, ax, ay, az);
                f32 step = (m_Length / static_cast<f32>(segments)) * 0.5f;
                f32 threshold = step;
                // A found flag, not a break: main loads the sine constants before the loop, so the
                // sine code was inside the loop when LICM ran. The outer loop counts with `!=` against
                // a zero-extended count (main's offset IV and 32-bit i + 2 IV); the inner loop is a
                // signed guard plus a `!=` do-while (main's signed guard and 32-bit count-down).
                bool done = false;
                for (size_t i = 0; !done && i != n; i++) {
                    if (!(dist >= threshold)) {
                        f32 t = (threshold - dist) / step;
                        if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                            child->SetDataVolume(nn::util::SinEst((t * 90.0f * 3.1415927f) / 180.0f));
                        }
                        if (Voice* child = GetChild(m_Children->m_Distance[i + 1])) {
                            child->SetDataVolume(
                                nn::util::SinEst(((1.0f - t) * 90.0f * 3.1415927f) / 180.0f));
                        }
                        s32 j = i + 2;
                        if (j < count) {
                            do {
                                if (Voice* child = GetChild(m_Children->m_Distance[j])) {
                                    child->SetDataVolume(0.0f);
                                }
                            } while (++j != count);
                        }
                        done = true;
                        continue;
                    }
                    if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                        child->SetDataVolume(0.0f);
                    }
                    if (i == n - 1) {
                        if (Voice* child = GetChild(m_Children->m_Distance[segments])) {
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
            const data::VoiceBuffer* elems = m_Buffer->m_Elements;
            u8 element = m_Info->m_Order[0];
            m_Children->m_Blend =
                PlayChild(&elems[element], &m_Info->m_Elements[element], &m_Length, false);
        }
        m_State = STATE_PLAY;
    }
    if (m_Length > 0.0f) {
        if (Actor* actor = m_Actor.Get<Actor>()) {
            s32 count = m_Info->m_Count;
            if (count >= 2) {
                Voice* child = GetChild(m_Children->m_Blend);
                f32 lx, ly, lz;
                {
                    Handle listenerHandle = m_Owner->GetListenerHandle(actor->m_Target->m_Index);
                    Listener* listener = listenerHandle.Get<Listener>();
                    listener->GetPos(lx, ly, lz);
                }
                f32 ax, ay, az;
                actor->GetPos(ax, ay, az);
                f32 dist = fnd::Distance(lx, ly, lz, ax, ay, az);
                s32 segments = count - 1;
                f32 step = m_Length / static_cast<f32>(segments);
                f32 half = step * 0.5f;
                f32 cur = half;
                for (size_t i = 0; i < static_cast<u32>(segments); i++) {
                    if (dist >= cur) {
                        if (i == static_cast<size_t>(static_cast<u32>(segments)) - 1) {
                            const data::VoiceBuffer& last = m_Buffer->m_Elements[m_Info->m_Order[segments]];
                            child->m_Data->m_Volume = last.m_Volume;
                            child->m_Data->m_Pitch = last.m_Pitch;
                            child->m_Data->m_Lpf = last.m_Lpf;
                            child->m_Data->m_Biquad = last.m_Biquad;
                            child->m_Data->m_SendAuxA = last.m_SendAuxA;
                        }
                        cur += half;
                    } else {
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
                }
            }
        }
    }
    Voice* child = GetChild(m_Children->m_Blend);
    if (child != nullptr && child->IsActive()) {
        m_PlayTime = child->GetStopTime();
    } else if (!IsEnvelopeEnd()) {
        m_State = STATE_END;
    } else {
        Kill();
    }
}

// 0x7100045404
void SeqVoice::UpdateLayer() {
    switch (m_State) {
    case STATE_START:
        if (!IsEnvelopeEnd()) {
            m_Length = 0.0f;
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                f32 length;
                m_Children->m_Layer[i] = PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                                   &m_Info->m_Elements[m_Info->m_Order[i]], &length, true);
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
                const data::VoiceBuffer* elements = m_Buffer->m_Elements;
                u8 element = m_Info->m_Order[i];
                const data::VoiceBuffer* data = &elements[element];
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
            const data::VoiceBuffer* elements = m_Buffer->m_Elements;
            u8 element = m_Info->m_Order[i];
            const data::VoiceBuffer* data = &elements[element];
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
void SeqVoice::StopFrom(Fade fade, Actor* actor, bool force) {
    if (m_Actor.Get<Actor>() != actor) {
        return;
    }
    StopWithFade(fade, force);
}

// 0x7100045af8
void SeqVoice::StopWithFade(const Fade& fade, bool force) {
    if (!m_Stopped && !IsEnvelopeRelease() && !IsEnvelopeStopped() && !IsEnvelopeDone()) {
        m_Paused2 = false;
        m_Muted = false;
        m_Paused = false;
        if (m_Data->m_Envelope[4] > data::UNSET_VALUE) {
            m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_RELEASE;
            m_Envelope.SetRelease(Fade(fade), force);
        } else {
            m_Envelope.m_State = Fade::CtrlTypeAHDSR::STATE_STOPPED;
            switch (m_Buffer->m_Type) {
            case data::SeqVoiceBuffer::TYPE_RANDOM:
                if (Voice* child = GetChild(m_Children->m_Random)) {
                    child->Stop(Fade(fade), force);
                }
                break;
            case data::SeqVoiceBuffer::TYPE_SHUFFLE:
                if (Voice* child = GetChild(m_Children->m_Shuffle)) {
                    child->Stop(Fade(fade), force);
                }
                break;
            case data::SeqVoiceBuffer::TYPE_CYCLE:
                if (Voice* child = GetChild(m_Children->m_Cycle)) {
                    child->Stop(Fade(fade), force);
                }
                break;
            case data::SeqVoiceBuffer::TYPE_PARALLEL:
                for (s32 i = 0; i < m_Info->m_Count; i++) {
                    if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                        child->Stop(Fade(fade), force);
                    }
                }
                break;
            case data::SeqVoiceBuffer::TYPE_SELECT:
                if (Voice* child = GetChild(m_Children->m_Select)) {
                    child->Stop(Fade(fade), force);
                }
                break;
            case data::SeqVoiceBuffer::TYPE_SEQUENCE:
                if (Voice* child = GetChild(m_Children->m_Sequence)) {
                    child->Stop(Fade(fade), force);
                }
                break;
            case data::SeqVoiceBuffer::TYPE_DISTANCE:
                for (s32 i = 0; i < m_Info->m_Count; i++) {
                    if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                        child->Stop(Fade(fade), force);
                    }
                }
                break;
            case data::SeqVoiceBuffer::TYPE_BLEND:
                if (Voice* child = GetChild(m_Children->m_Blend)) {
                    child->Stop(Fade(fade), force);
                }
                break;
            case data::SeqVoiceBuffer::TYPE_LAYER:
                for (s32 i = 0; i < m_Info->m_Count; i++) {
                    if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                        child->Stop(Fade(fade), force);
                    }
                }
                break;
            case data::SeqVoiceBuffer::TYPE_EVENT:
                for (s32 i = 0; i < m_Info->m_Count; i++) {
                    if (Voice* child = GetChild(m_Children->m_Event[i])) {
                        child->Stop(Fade(fade), force);
                    }
                }
                break;
            }
        }
    }
}

// 0x7100045f68
void SeqVoice::Stop(Fade fade, bool force) { StopWithFade(fade, force); }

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
void SeqVoice::Pause2(f32 fade, bool force) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused2) {
        return;
    }
    m_Paused2 = true;
    ForEachChild([fade, force](Voice* child) { child->Pause2(fade, force); });
}

// 0x71000479e8
void SeqVoice::ResumePause2From(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    // The child of a cycle takes ResumePauseFrom (as in the game).
    auto resume = [fade, actor](Voice* child) { child->ResumePause2From(fade, actor); };
    auto resumeCycle = [fade, actor](Voice* child) { child->ResumePauseFrom(fade, actor); };
    ForEachChild(resume, resumeCycle);
}

// 0x7100047c9c
void SeqVoice::ResumePause2(f32 fade) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    ForEachChild([fade](Voice* child) { child->ResumePause2(fade); });
}

// `sequencePending` (IsActive): a sequence or blend whose element index has not reached the
// element count is active before its child is asked (main reads m_SequenceIndex for the blend
// too). IsActiveFrom asks only the child.
template <bool sequencePending, typename ChildCheck>
static inline bool IsSeqVoiceActiveImpl(SeqVoice* voice, ChildCheck&& checkChild) {
    if (voice->m_Data->m_AutoStop >= 0.0f && !voice->IsEnvelopeEnd()) {
        if (!voice->m_KillRequested) {
            // FAKE: keeps the branch to the shared false return (SimplifyCFG would return the cset); the assume
            // emits no code and, unlike an empty asm, leaves the jump table compressed.
            __builtin_assume(voice->m_Data->m_AutoStop >= 0.0f);
            return true;
        }
        return false;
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
        if (sequencePending && voice->m_Children->m_SequenceIndex < voice->m_Info->m_Count) {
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
        if (sequencePending && voice->m_Children->m_SequenceIndex < voice->m_Info->m_Count) {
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
    return IsSeqVoiceActiveImpl<false>(this, [actor](Voice* child) { return child->IsActiveFrom(actor); });
}

// 0x7100048404
bool SeqVoice::IsActive() {
    if (m_Stopped || m_State == STATE_NONE) {
        return false;
    }
    return IsSeqVoiceActiveImpl<true>(this, [](Voice* child) { return child->IsActive(); });
}

// 0x71000488ec
bool SeqVoice::IsMuted() const { return m_Muted; }

// 0x71000488f4
bool SeqVoice::IsPaused() const { return m_Paused; }

// 0x71000488fc
u32 SeqVoice::CountLabel(const char* label) {
    // ForEachChild's walk written out: the count's loop phis come after the widened index's, as in
    // main (through ForEachChild the index is widened before the count is promoted).
    u32 count = 0;

    switch (m_Buffer->m_Type) {
    case data::SeqVoiceBuffer::TYPE_RANDOM:
        if (Voice* child = GetChild(m_Children->m_Random)) {
            count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SHUFFLE:
        if (Voice* child = GetChild(m_Children->m_Shuffle)) {
            count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
        }
        break;
    case data::SeqVoiceBuffer::TYPE_CYCLE:
        if (Voice* child = GetChild(m_Children->m_Cycle)) {
            count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
        }
        break;
    case data::SeqVoiceBuffer::TYPE_PARALLEL:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SELECT:
        if (Voice* child = GetChild(m_Children->m_Select)) {
            count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SEQUENCE:
        if (Voice* child = GetChild(m_Children->m_Sequence)) {
            count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
        }
        break;
    case data::SeqVoiceBuffer::TYPE_DISTANCE:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_BLEND:
        if (Voice* child = GetChild(m_Children->m_Blend)) {
            count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
        }
        break;
    case data::SeqVoiceBuffer::TYPE_LAYER:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_EVENT:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Event[i])) {
                count += strcmp(child->m_SubLabel, label) == 0 ? 1 : 0;
            }
        }
        break;
    }
    return count;
}

// 0x7100048b94
f32 SeqVoice::CalcVolume() const { return const_cast<SeqVoice*>(this)->CalcVolume(nullptr); }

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
    f32 distance = 0.0f;
    switch (m_Buffer->m_Type) {
    case data::SeqVoiceBuffer::TYPE_RANDOM:
        if (Voice* child = GetChild(m_Children->m_Random)) {
            distance = child->CalcDistance();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SHUFFLE:
        if (Voice* child = GetChild(m_Children->m_Shuffle)) {
            distance = child->CalcDistance();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_CYCLE:
        if (Voice* child = GetChild(m_Children->m_Cycle)) {
            distance = child->CalcDistance();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_PARALLEL:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                f32 childDistance = child->CalcDistance();
                if (childDistance > distance) {
                    distance = childDistance;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SELECT:
        if (Voice* child = GetChild(m_Children->m_Select)) {
            distance = child->CalcDistance();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SEQUENCE:
        if (Voice* child = GetChild(m_Children->m_Sequence)) {
            distance = child->CalcDistance();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_DISTANCE:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                f32 childDistance = child->CalcDistance();
                if (childDistance > distance) {
                    distance = childDistance;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_BLEND:
        if (Voice* child = GetChild(m_Children->m_Blend)) {
            distance = child->CalcDistance();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_LAYER:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                f32 childDistance = child->CalcDistance();
                if (childDistance > distance) {
                    distance = childDistance;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_EVENT:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Event[i])) {
                f32 childDistance = child->CalcDistance();
                if (childDistance > distance) {
                    distance = childDistance;
                }
            }
        }
        break;
    }
    return distance == 0.0f ? 9999.0f : distance;
}

// 0x7100049e7c
f32 SeqVoice::GetPlayTime(s32 offset) {
    if (m_Target != nullptr) {
        // FIXME: the draft passed `offset`; target::SoundHandle::GetPlayTime takes nothing.
        (void)offset;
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
                if (childTime > time) {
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
                if (childTime > time) {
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
                if (childTime > time) {
                    time = childTime;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_EVENT:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Event[i])) {
                f32 childTime = child->GetStopTime();
                if (childTime > time) {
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

// FAKE: the store is made in an inline function, so the bool parameter's zext happens at the call.
static inline void SetPrepare(PlayParam& param, bool layer) { param.m_Prepare = layer; }

// 0x710004a394
VoiceHandle SeqVoice::PlayChild(const data::VoiceBuffer* data, data::SeqVoiceInfo::Element* element, f32* length,
                                bool layer) {
    *length = 0.0f;
    Handle slot = m_Slot;
    if (data->m_SlotName[0] != '\0') {
        slot.clear();
    }
    PlayParam param(0.0f, 0.0f, 1.0f, m_NoParentSlot, m_Mode, m_PlayFlags, m_PlayId);
    SetPrepare(param, layer);
    Handle actor = m_Actor;
    Manager* owner = m_Owner;
    Handle self(static_cast<HandlePtr*>(this));
    // PlayVoiceData takes the buffer as its flag name argument and the element as its info.
    VoiceHandle handle = owner->PlayVoiceData(slot, "", reinterpret_cast<const char*>(data),
                                                reinterpret_cast<const data::VoiceInfo*>(element), actor, param, self);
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

// 0x710004a690
void data::VoiceBuffer::Merge(const VoiceBuffer* sub) {
    CopyName(m_Name, sub->m_Name);
    m_Kind = sub->m_Kind;
    if (sub->m_SlotName[0] != '\0') {
        strcpy(m_SlotName, sub->m_SlotName);
    }
    if (sub->m_SubSlotName[0] != '\0') {
        strcpy(m_SubSlotName, sub->m_SubSlotName);
    }
    if (sub->m_SubSlot2Name[0] != '\0') {
        strcpy(m_SubSlot2Name, sub->m_SubSlot2Name);
    }
    if (sub->m_ItemName[0] != '\0') {
        strcpy(m_ItemName, sub->m_ItemName);
    }
    if (sub->m_SeqLoop >= -9999) {
        m_SeqLoop = sub->m_SeqLoop;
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
    if (sub->m_ModeVolume[0] > UNSET_VALUE) {
        m_ModeVolume[0] = sub->m_ModeVolume[0];
    }
    if (sub->m_ModeVolume[1] > UNSET_VALUE) {
        m_ModeVolume[1] = sub->m_ModeVolume[1];
    }
    if (sub->m_OutputVolume[0] > UNSET_VALUE) {
        m_OutputVolume[0] = sub->m_OutputVolume[0];
    }
    if (sub->m_OutputVolume[1] > UNSET_VALUE) {
        m_OutputVolume[1] = sub->m_OutputVolume[1];
    }
    if (sub->m_OutputVolume[2] > UNSET_VALUE) {
        m_OutputVolume[2] = sub->m_OutputVolume[2];
    }
    if (sub->m_PositionVolume > UNSET_VALUE) {
        m_PositionVolume = sub->m_PositionVolume;
    }
    if (sub->m_SlotLimit >= -9999) {
        m_SlotLimit = sub->m_SlotLimit;
    }
    const char* flagName = sub->m_FlagName;
    strcpy(m_FlagName, flagName);
    m_FlagId = sub->m_FlagId;
    if (sub->m_Priority >= -9999) {
        m_Priority = sub->m_Priority;
    }
    if (sub->m_KeepOldest >= -9999) {
        m_KeepOldest = sub->m_KeepOldest;
    }
    if (sub->m_UseSwitch >= -9999) {
        m_UseSwitch = sub->m_UseSwitch;
    }
    if (sub->m_DecimationTime > UNSET_VALUE) {
        m_DecimationTime = sub->m_DecimationTime;
    }
    if (sub->m_DecimationRange > UNSET_VALUE) {
        m_DecimationRange = sub->m_DecimationRange;
    }
    if (sub->m_DecimationVolume > UNSET_VALUE) {
        m_DecimationVolume = sub->m_DecimationVolume;
    }
    if (sub->m_DecimationLpf > UNSET_VALUE) {
        m_DecimationLpf = sub->m_DecimationLpf;
    }
    if (sub->m_DelayType >= -9999) {
        m_DelayType = sub->m_DelayType;
    }
    if (sub->m_BaseVolume > UNSET_VALUE) {
        m_BaseVolume = sub->m_BaseVolume;
    }
    if (sub->m_Pitch > UNSET_VALUE) {
        m_Pitch = sub->m_Pitch;
    }
    if (sub->m_Pan > UNSET_VALUE) {
        m_Pan = sub->m_Pan;
    }
    if (sub->m_Span > UNSET_VALUE) {
        m_Span = sub->m_Span;
    }
    if (sub->m_Delay > UNSET_VALUE) {
        m_Delay = sub->m_Delay;
    }
    if (sub->m_StartOffset > UNSET_VALUE) {
        m_StartOffset = sub->m_StartOffset;
    }
    if (sub->m_RandomOffset > UNSET_VALUE) {
        m_RandomOffset = sub->m_RandomOffset;
    }
    if (sub->m_MaxTime > UNSET_VALUE) {
        m_MaxTime = sub->m_MaxTime;
    }
// Kept (possibly original): the loop is unrolled as in main.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 5; i++) {
        if (sub->m_Envelope[i] > UNSET_VALUE) {
            m_Envelope[i] = sub->m_Envelope[i];
        }
    }
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomVolume[i] > UNSET_VALUE) {
            m_RandomVolume[i] = sub->m_RandomVolume[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in main.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomPitch[i] > UNSET_VALUE) {
            m_RandomPitch[i] = sub->m_RandomPitch[i];
        }
    }
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomPan[i] > UNSET_VALUE) {
            m_RandomPan[i] = sub->m_RandomPan[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in main.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomSpan[i] > UNSET_VALUE) {
            m_RandomSpan[i] = sub->m_RandomSpan[i];
        }
    }
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomDelay[i] > UNSET_VALUE) {
            m_RandomDelay[i] = sub->m_RandomDelay[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in main.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 4; i++) {
        if (sub->m_VolumeSwing[i] > UNSET_VALUE) {
            m_VolumeSwing[i] = sub->m_VolumeSwing[i];
        }
    }
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 4; i++) {
        if (sub->m_PitchSwing[i] > UNSET_VALUE) {
            m_PitchSwing[i] = sub->m_PitchSwing[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in main.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 4; i++) {
        if (sub->m_SpanSwing[i] > UNSET_VALUE) {
            m_SpanSwing[i] = sub->m_SpanSwing[i];
        }
    }
    if (sub->m_Lpf > UNSET_VALUE) {
        m_Lpf = sub->m_Lpf;
    }
    if (sub->m_BiquadType >= -9999) {
        m_BiquadType = sub->m_BiquadType;
    }
    if (sub->m_Biquad > UNSET_VALUE) {
        m_Biquad = sub->m_Biquad;
    }
    if (sub->m_OutputScale > UNSET_VALUE) {
        m_OutputScale = sub->m_OutputScale;
    }
    if (sub->m_SendAuxA > UNSET_VALUE) {
        m_SendAuxA = sub->m_SendAuxA;
    }
    if (sub->m_SendAuxB > UNSET_VALUE) {
        m_SendAuxB = sub->m_SendAuxB;
    }
    if (sub->m_SendAuxC > UNSET_VALUE) {
        m_SendAuxC = sub->m_SendAuxC;
    }
    if (sub->m_SubMixSendA > UNSET_VALUE) {
        m_SubMixSendA = sub->m_SubMixSendA;
    }
    if (sub->m_SubMixSendB > UNSET_VALUE) {
        m_SubMixSendB = sub->m_SubMixSendB;
    }
    if (sub->m_3DVolume >= -9999) {
        m_3DVolume = sub->m_3DVolume;
    }
    if (sub->m_3DPan >= -9999) {
        m_3DPan = sub->m_3DPan;
    }
    if (sub->m_3DSpan >= -9999) {
        m_3DSpan = sub->m_3DSpan;
    }
    if (sub->m_3DBiquad >= -9999) {
        m_3DBiquad = sub->m_3DBiquad;
    }
    if (sub->m_3DPriority >= -9999) {
        m_3DPriority = sub->m_3DPriority;
    }
    if (sub->m_DecayCurve >= -9999) {
        m_DecayCurve = sub->m_DecayCurve;
    }
    if (sub->m_DecayRatio[0] > UNSET_VALUE) {
        m_DecayRatio[0] = sub->m_DecayRatio[0];
    }
    if (sub->m_DecayRatio[1] > UNSET_VALUE) {
        m_DecayRatio[1] = sub->m_DecayRatio[1];
    }
    if (sub->m_DopplerFactor >= -9999) {
        m_DopplerFactor = sub->m_DopplerFactor;
    }
    if (sub->m_UserParam >= -9999) {
        m_UserParam = sub->m_UserParam;
    }
    if (sub->m_ActorParamA > UNSET_VALUE) {
        m_ActorParamA = sub->m_ActorParamA;
    }
    if (sub->m_ActorParamB > UNSET_VALUE) {
        m_ActorParamB = sub->m_ActorParamB;
    }
    if (sub->m_EffectSignalName[0] != '\0') {
        strcpy(m_EffectSignalName, sub->m_EffectSignalName);
        m_EffectSignalId = sub->m_EffectSignalId;
    }
    if (sub->m_EventName[0] != '\0') {
        strcpy(m_EventName, sub->m_EventName);
        m_EventId = sub->m_EventId;
    }
    if (sub->m_SignalName[0] != '\0') {
        strcpy(m_SignalName, sub->m_SignalName);
    }
    if (sub->m_SignalOffset >= -9999) {
        m_SignalOffset = sub->m_SignalOffset;
    }
    if (sub->m_SignalOffsetMode >= -9999) {
        m_SignalOffsetMode = sub->m_SignalOffsetMode;
    }
    // The options one by one: a loop, even fully unrolled, gives option 1 its own constant.
    if (sub->m_Options[0] >= -9999) {
        m_Options[0] = sub->m_Options[0];
    }
    if (sub->m_Options[1] >= -9999) {
        m_Options[1] = sub->m_Options[1];
    }
    if (sub->m_Options[2] >= -9999) {
        m_Options[2] = sub->m_Options[2];
    }
    if (sub->m_Options[3] >= -9999) {
        m_Options[3] = sub->m_Options[3];
    }
    if (sub->m_Options[4] >= -9999) {
        m_Options[4] = sub->m_Options[4];
    }
    if (sub->m_Options[5] >= -9999) {
        m_Options[5] = sub->m_Options[5];
    }
    if (sub->m_Options[6] >= -9999) {
        m_Options[6] = sub->m_Options[6];
    }
    if (sub->m_Options[7] >= -9999) {
        m_Options[7] = sub->m_Options[7];
    }
    if (sub->m_Options[8] >= -9999) {
        m_Options[8] = sub->m_Options[8];
    }
    if (sub->m_Options[9] >= -9999) {
        m_Options[9] = sub->m_Options[9];
    }
    if (sub->m_Options[10] >= -9999) {
        m_Options[10] = sub->m_Options[10];
    }
    if (sub->m_Options[11] >= -9999) {
        m_Options[11] = sub->m_Options[11];
    }
    if (sub->m_Options[12] >= -9999) {
        m_Options[12] = sub->m_Options[12];
    }
    if (sub->m_Options[13] >= -9999) {
        m_Options[13] = sub->m_Options[13];
    }
    if (sub->m_Options[14] >= -9999) {
        m_Options[14] = sub->m_Options[14];
    }
    if (sub->m_Options[15] >= -9999) {
        m_Options[15] = sub->m_Options[15];
    }
    if (sub->m_Options[16] >= -9999) {
        m_Options[16] = sub->m_Options[16];
    }
    if (sub->m_Options[17] >= -9999) {
        m_Options[17] = sub->m_Options[17];
    }
    if (sub->m_Options[18] >= -9999) {
        m_Options[18] = sub->m_Options[18];
    }
    if (sub->m_Options[19] >= -9999) {
        m_Options[19] = sub->m_Options[19];
    }
}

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
        const char* name = data->m_SignalNames[i];
        CopyName(m_SignalNames[i], name);
    }
}

// 0x710004c3c0
void Slot::Initialize() {
    auto createTriggerSet = [this](s32 i) {
        const char* name = m_Data.m_SignalNames[i];
        if (name[0] != '\0') {
            m_TriggerSets[i] = m_Owner->m_TriggerManager->CreateTriggerSet(name, GetName());
            if (m_TriggerSets[i].isValid()) {
                evt::TriggerSet* set = m_TriggerSets[i].Get<evt::TriggerSet>();
                Handle self;
                self.Invalidate();  // FAKE: Invalidate() orders m_Index before m_Serial.
                self.Set(this);
                set->SetSeqVoice(self);
            }
        }
    };
    auto createActionSet = [this](s32 i) {
        const char* name = m_Data.m_SignalNames[EVENT_SET_COUNT + i];
        if (name[0] != '\0') {
            m_ActionSets[i] = m_Owner->m_ActionManager->CreateActionSet(name, GetName());
            if (m_ActionSets[i].isValid()) {
                evt::ActionSet* set = m_ActionSets[i].Get<evt::ActionSet>();
                Handle self;
                self.Invalidate();  // FAKE: Invalidate() orders m_Index before m_Serial.
                self.Set(this);
                set->SetSlot(self);
            }
        }
    };
    if (m_Data.m_SignalNames[0][0] != '\0' || m_Data.m_SignalNames[1][0] != '\0' ||
        m_Data.m_SignalNames[2][0] != '\0' || m_Data.m_SignalNames[3][0] != '\0') {
        createTriggerSet(0);
        createTriggerSet(1);
        createTriggerSet(2);
        createTriggerSet(3);
    }
    if (m_Data.m_SignalNames[4][0] != '\0' || m_Data.m_SignalNames[5][0] != '\0' ||
        m_Data.m_SignalNames[6][0] != '\0' || m_Data.m_SignalNames[7][0] != '\0') {
        createActionSet(0);
        createActionSet(1);
        createActionSet(2);
        createActionSet(3);
    }
    Handle parent;
    if (m_Data.m_ParentName[0] != '\0') {
        parent = Handle(m_Owner->FindSlot(m_Data.m_ParentName));
    } else {
        parent = m_Owner->m_SystemSlot;
    }
    m_Parent = parent;
}

// 0x710004c8fc
// The voice lists link through Voice::m_SlotNode (0xa40) and the voices' m_SlotSubNode (0xa50).
Slot::Slot(Manager* owner, const data::SlotData* data)
    : Obj(owner, data->m_Name), m_Node(), m_Data(data::SlotBuffer::FakeTag{}, &m_Parent), m_Parent(Handle::FakeTag{}),
      m_Voices(0xa40), m_SeqVoices(0xa50), m_VibVoices(0xa50),
      m_VoiceCount(0), m_SeqVoiceCount(0), m_VibVoiceCount(0), m_Serial(1),
      m_ActionVolumes{{1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}} {
    // TODO: the members after m_Data (0x8a0-0xf40): the voice lists (two intrusive lists whose
    // nodes link at 0xa40 and 0xa50 of a voice), the mutex at 0xde8, the seven handles from 0xe08
    // and the four volume controllers at 0xe88 (Fade::CtrlTypeTime(1, 1, 0)).
    memset(&m_Data, 0, sizeof(m_Data));
    m_Data.Set(data);
    Initialize();
}

}  // namespace snd
