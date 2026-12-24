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
#include "snd/vib_voice.h"

namespace snd {

namespace {

/** The child a handle names, or null. */
inline Voice* GetChild(Handle& handle) { return handle.Get<Voice>(); }

/** A random index up to `max`. */
inline s32 RandomIndex(s32 max) {
    f32 r = static_cast<f32>(rand()) * (1.0f / 2147483648.0f);
    f32 scaled = (static_cast<f32>(max) + 0.9f) * r;
    return static_cast<s32>(scaled);
}

}  // namespace

// Where a Voice's HandlePtr base sits in it.
const uintptr_t VOICE_HANDLE_OFFSET = 0x890;

/**
 * Calls `func` for every child that plays, in the way the type of the sequence keeps its children.
 * The child of a cycle gets `cycleFunc`.
 */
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
            // FAKE: the cast is written as arithmetic on the address, which keeps the two branches apart.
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

/** A sequence that plays the data `data` at `actor`. `sub` replaces values of the data. */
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
    m_Label = m_Buffer->m_Name;
    m_SubLabel = m_Buffer->m_Name;
    Handle actorHandle;
    actorHandle.Invalidate();
    if (actor != nullptr) {
        actorHandle.Set(actor);
    }
    m_Actor = actorHandle;
    m_SkipTime = param.m_SkipTime;
    Initialize(param);
}

/** A sequence that plays the data `data` at a place. `sub` replaces values of the data. */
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
    m_Label = m_Buffer->m_Name;
    m_SubLabel = m_Buffer->m_Name;
    m_SkipTime = param.m_SkipTime;
    Initialize(param);
    SetPos(x, y, z);
    // The voice plays at its own position: it makes an actor of its own.
    m_Actor = GetOwner()->GetActorHandle(nullptr, 0, -1);
    m_Actor.Get<Actor>()->SetPos(x, y, z);
    m_Actor.Get<Actor>()->Update();
    m_Actor.Get<Actor>()->UpdateActor(g_Proxy->GetFrameMilliSeconds());
    m_OwnsActor = true;
}

/** Sets the parameters of the data and starts the children's storage. */
void SeqVoice::Initialize(const PlayParam& param) {
    m_Sound = target::g_Target->CreateSoundHandle();
    m_Sound->m_Voice = this;
    f32 range = g_Proxy->GetPlayMode() == PLAY_MODE_FIELD ? m_Data->m_DecayRatio[0] : m_Data->m_DecayRatio[1];
    if (range > 0.0f) {
        m_MaxDistance = Voice::CalcMaxDistance();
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
    m_IsSeqVoice = true;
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
    if (HasTriggerSet() && !param.m_NoSlot) {
        m_TriggerSet = m_Owner->m_TriggerManager->CreateTriggerSet(m_Data->m_TriggerSetName, nullptr);
    }
    if (HasActionSet() && !param.m_NoActor) {
        m_ActionSet = m_Owner->m_ActionManager->CreateActionSet(m_Data->m_ActionSetName, nullptr);
        if (m_ActionSet.isValid()) {
            evt::ActionSet* set = m_ActionSet.Get<evt::ActionSet>();
            Handle self;
            // FAKE: Invalidate(), not clear(), which writes the two halves of the empty handle in the other order.
            self.Invalidate();
            self.Set(this);
            set->SetVoice(self);
        }
    }
    SetFlags(g_Proxy->GetDefaultVoiceFlags());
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
    if (HasSoundSignal()) {
        m_Signal = m_Owner->CreateSoundSignal(GetName(), 1, 1);
        if (SoundSignal* signal = m_Signal.Get<SoundSignal>()) {
            SoundSignal::SetVoiceAnime(signal, this, m_Data->m_LabelName);
        }
    }
    Handle flagHandle = evt::Manager::GetInstance()->GetFlag(m_Data->m_EventFlagName);
    if (evt::EventFlag* flag = flagHandle.Get<evt::EventFlag>()) {
        switch (m_Data->m_EventFlagMode) {
        case data::VoiceBuffer::EVENT_FLAG_SET:
            flag->m_Value = m_Data->m_EventFlagValue;
            break;
        case data::VoiceBuffer::EVENT_FLAG_ADD:
            flag->m_Value = flag->m_Value + m_Data->m_EventFlagValue;
            break;
        case data::VoiceBuffer::EVENT_FLAG_SUBTRACT:
            flag->m_Value = flag->m_Value - m_Data->m_EventFlagValue;
            break;
        }
    }
    m_PlayCount = ++g_VoicePlayCount;
    VoiceBase::m_Prepared = true;
    m_State = STATE_WAIT;
}

/**
 * Copies `data` and its elements, merging `sub` into the sequence's own buffer and the
 * sequence's set fields into each element.
 */
void data::SeqVoiceBuffer::Set(const SeqVoiceData* data, const VoiceBuffer* sub) {
    if (data->name == nullptr) {
        m_Name[0] = '\0';
    } else {
        strcpy(m_Name, data->name);
    }
    m_Hash = data->hash;
    m_Type = data->type;
    m_Voice.SetLabels(&data->voice);
    if (sub != nullptr) {
        m_Voice.Merge(sub);
    }
    m_ElementCount = data->elementNum;
    if (m_ElementCount == 0) {
        m_Elements = nullptr;
        return;
    }
    m_Elements = static_cast<VoiceBuffer*>(snd::Alloc(m_ElementCount * sizeof(VoiceBuffer), ALLOC_ALIGNMENT));
    memset(m_Elements, 0, m_ElementCount * sizeof(VoiceBuffer));
    for (s32 i = 0; i < m_ElementCount; i++) {
        VoiceBuffer& element = m_Elements[i];
        element.SetLabels(&data->elements[i]);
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
        copyFloat(element.m_DecayRatio[0], m_Voice.m_DecayRatio[0]);
        copyFloat(element.m_DecayRatio[1], m_Voice.m_DecayRatio[1]);
        copyInt(element.m_DopplerFactor, m_Voice.m_DopplerFactor);
        copyInt(element.m_3DFlags, m_Voice.m_3DFlags);
        copyFloat(element.m_ActorScale[0], m_Voice.m_ActorScale[0]);
        copyFloat(element.m_ActorScale[1], m_Voice.m_ActorScale[1]);
        // Kept (possibly original): the loop is unrolled as in the original.
        #pragma clang loop unroll(full)
        for (s32 j = 0; j < VoiceBuffer::OPTION_COUNT; j++) {
            if (j != VoiceBuffer::OPTION_SOUND_SIGNAL) {
                copyInt(element.m_Options[j], m_Voice.m_Options[j]);
            }
        }
    }
}

/**
 * Ends the elements, undoes its change of the event flag its data names, and gives its buffers
 * back.
 */
SeqVoice::~SeqVoice() {
    StopWithTime(0.0f, true);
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
    if (m_TriggerSet.isValid()) {
        m_Owner->m_TriggerManager->DestroyTriggerSet(m_TriggerSet);
        m_TriggerSet.clear();
    }
    if (m_ActionSet.isValid()) {
        m_Owner->m_ActionManager->DestroyActionSet(m_ActionSet);
        m_ActionSet.clear();
    }
    Children* children = m_Children;
    m_Children = nullptr;
    if (children != nullptr) {
        snd::Free(children);
    }
}

/**
 * Stops over `time` milliseconds or the way `fade` does: through the voice's release if its
 * data has one, else by stopping the children.
 */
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

/** Gives the sequence back to its mixer slot, which destroys it. */
void SeqVoice::Release() {
    Slot* slot = m_Slot.Get<Slot>();
    slot->RemoveVoice(this);
}

/** Does the sequence's work for one frame. */
void SeqVoice::Update() { UpdateVoice(false); }

/** Releases the sequence once it has stopped. */
void SeqVoice::ReleaseIfStopped() {
    if (m_Stopped) {
        Release();
    }
}

/**
 * Moves the sequence's values by `frames`, and stops it once it has played for the longest time
 * its data allows.
 */
void SeqVoice::UpdateParam(f32 frames) {
    if (m_Stopped || m_WaitStart || m_State == STATE_PREPARE || m_Muted || m_Paused || m_Paused2) {
        return;
    }
    if (!IsEnvelopeEnd() && m_Data->m_MaxTime >= 0.0f &&
        GetPlayFrames() >= m_Data->m_MaxTime / g_Proxy->GetFrameMilliSeconds()) {
        m_TimeOver = true;
        StopWithTime(0.0f, false);
        return;
    }
    Param::UpdateAfterDelay(frames);
    if (m_Sound != nullptr) {
        m_Sound->Update();
    }
}

/**
 * The sequence's work for one frame: waits for its delay, then starts and follows its elements the
 * way its type says. Returns false once it has stopped.
 */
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
    if (m_OwnsActor && actor != nullptr && !actor->m_IsMoving) {
        actor->SetPos(GetPos());
    }
    if (evt::TriggerSet* signal = m_TriggerSet.Get<evt::TriggerSet>()) {
        signal->SetPos(GetPos());
    }
    evt::ActionSet* event = m_ActionSet.Get<evt::ActionSet>();
    if (event != nullptr) {
        event->SetPos(GetPos());
    }
    // FAKE: branch weight, which keeps Param::IsEnvelopeEnd a call at the auto-stop test below.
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
    if (m_Data->m_MaxTime >= 0.0f && !IsEnvelopeEnd()) {
        if (m_TimeOver) {
            Kill();
            return false;
        }
    } else {
        if (m_Data->m_NoSound != 0 && m_Data->m_Loop != 0 && !IsEnvelopeEnd()) {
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
            for (s32 i = 0; i < evt::Event::CHANNEL_COUNT; i++) {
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

/** Ends the voice and kills the children. */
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

/** Whether the listener is beyond the data's range, which stops the voice. */
bool SeqVoice::IsOutOfRange() {
    f32 range = g_Proxy->GetPlayMode() == PLAY_MODE_FIELD ? m_Data->m_DecayRatio[0] : m_Data->m_DecayRatio[1];
    if (range > 0.0f) {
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
                g_Proxy->Print("#SoundLibrary warning : SeqVoice AutoStop Out of range : %s\n", m_Label);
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
        if (m_Data->m_MaxTime >= 0.0f && !IsEnvelopeEnd()) {                        \
            m_State = STATE_END;                                                     \
            return;                                                                  \
        }                                                                            \
        Kill();                                                                      \
    } while (0)

/** Plays an element picked at random, not the one that played last when there are more than two. */
void SeqVoice::UpdateRandom() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            s32 index = RandomIndex(m_Info->m_Count - 1);
            if (m_Info->m_Count > 2) {
                // Not the element that played last.
                if (m_Info->m_OrderPos == index) {
                    index = index + 1 < m_Info->m_Count ? index + 1 : 0;
                }
            }
            m_Info->m_OrderPos = index;
            u8 element = m_Info->m_Order[m_Info->m_OrderPos];
            m_Children->m_Random =
                PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &m_MaxDistance, false);
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Random);
    if (child != nullptr && child->IsActive()) {
        m_CurrentVolume = child->GetCurrentVolume();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

/** Plays the elements in a shuffled order, one each time the sequence is played. */
void SeqVoice::UpdateShuffle() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            u8 element = m_Info->m_Order[m_Info->m_OrderPos];
            m_Children->m_Shuffle =
                PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &m_MaxDistance, false);
            m_Info->m_OrderPos++;
            if (m_Info->m_OrderPos >= m_Info->m_Count) {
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
                m_Info->m_OrderPos = 0;
            }
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Shuffle);
    if (child != nullptr && child->IsActive()) {
        m_CurrentVolume = child->GetCurrentVolume();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

/** Plays the elements in order, one each time the sequence is played. */
void SeqVoice::UpdateCycle() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            u8 element = m_Info->m_Order[m_Info->m_OrderPos];
            m_Children->m_Cycle =
                PlayChild(&m_Buffer->m_Elements[element], &m_Info->m_Elements[element], &m_MaxDistance, false);
            m_Info->m_OrderPos++;
            if (m_Info->m_OrderPos >= m_Info->m_Count) {
                m_Info->m_OrderPos = 0;
            }
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Cycle);
    if (child != nullptr && child->IsActive()) {
        m_CurrentVolume = child->GetCurrentVolume();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

/** Plays all elements together; a looping one starts again once it is over. */
void SeqVoice::UpdateParallel() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        // FAKE: the children are started inside a function called on the spot. Guess: the game has an inline function
        // here.
        [&] {
            if (!IsEnvelopeEnd()) {
                m_MaxDistance = 0.0f;
                for (s32 i = 0; i < m_Info->m_Count; i++) {
                    f32 maxDistance;
                    m_Children->m_Parallel[i] = PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                                          &m_Info->m_Elements[m_Info->m_Order[i]], &maxDistance, false);
                    m_Children->m_ParallelLoop[i] = false;
                    Voice* child = GetChild(m_Children->m_Parallel[i]);
                    if (child != nullptr && child->IsActive()) {
                        m_Children->m_ParallelLoop[i] = child->m_Data->m_SeqLoop != 0;
                    }
                    m_Children->m_ParallelEnded[i] = false;
                    if (maxDistance > m_MaxDistance) {
                        m_MaxDistance = maxDistance;
                    }
                }
            }
        }();
        m_State = STATE_PLAY;
    }
    m_CurrentVolume = 0.0f;
    bool running = false;
    bool ended = false;
    for (s32 i = 0; i < m_Info->m_Count; i++) {
        Voice* child = GetChild(m_Children->m_Parallel[i]);
        if (child != nullptr && child->IsActive()) {
            f32 volume = m_CurrentVolume;
            bool done = m_Children->m_ParallelEnded[i];
            if (done) {
                ended = true;
            } else {
                running = true;
            }
            if (volume < child->GetCurrentVolume()) {
                m_CurrentVolume = child->GetCurrentVolume();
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
            f32 maxDistance;
            m_Children->m_Parallel[i] = PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                                  &m_Info->m_Elements[m_Info->m_Order[i]], &maxDistance, false);
            m_Children->m_ParallelEnded[i] = true;
            if (maxDistance > m_MaxDistance) {
                m_MaxDistance = maxDistance;
            }
        }
    }
}

/** Plays the first element that does not play already, or the last. */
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
                // The first element that does not play already, or the last.
                if (!m_Owner->CountVoice(data->m_LabelName) || i == m_Info->m_Count - 1) {
                    m_Children->m_Select = PlayChild(data, &info->m_Elements[element], &m_MaxDistance, false);
                    break;
                }
            }
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Select);
    if (child != nullptr && child->IsActive()) {
        m_CurrentVolume = child->GetCurrentVolume();
        return;
    }
    SEQ_VOICE_END_SINGLE();
}

/** Plays the elements one after the other. */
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
                PlayChild(&buffer->m_Elements[element], &m_Info->m_Elements[element], &m_MaxDistance, false);
        }
        m_State = STATE_PLAY;
    }
    Voice* child = GetChild(m_Children->m_Sequence);
    if (child != nullptr && child->IsActive()) {
        m_CurrentVolume = child->GetCurrentVolume();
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

/** Plays all elements together and fades between two of them by the listener's distance. */
void SeqVoice::UpdateDistance() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            m_MaxDistance = 0.0f;
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                f32 maxDistance;
                m_Children->m_Distance[i] = PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                                      &m_Info->m_Elements[m_Info->m_Order[i]], &maxDistance, false);
                if (maxDistance > m_MaxDistance) {
                    m_MaxDistance = maxDistance;
                }
            }
        }
        m_State = STATE_PLAY;
    }
    if (m_MaxDistance > 0.0f) {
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
                f32 step = (m_MaxDistance / static_cast<f32>(segments)) * 0.5f;
                f32 threshold = step;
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
    m_CurrentVolume = 0.0f;
    if (m_Info->m_Count > 0) {
        bool active = false;
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Distance[i]);
            if (child != nullptr && child->IsActive()) {
                if (m_CurrentVolume < child->GetCurrentVolume()) {
                    m_CurrentVolume = child->GetCurrentVolume();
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

/** Plays the first element with the volume, pitch and filters of the elements blended by the listener's distance. */
void SeqVoice::UpdateBlend() {
    if (m_State != STATE_PLAY) {
        if (m_State != STATE_START) {
            return;
        }
        if (!IsEnvelopeEnd()) {
            const data::VoiceBuffer* elems = m_Buffer->m_Elements;
            u8 element = m_Info->m_Order[0];
            m_Children->m_Blend =
                PlayChild(&elems[element], &m_Info->m_Elements[element], &m_MaxDistance, false);
        }
        m_State = STATE_PLAY;
    }
    if (m_MaxDistance > 0.0f) {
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
                f32 step = m_MaxDistance / static_cast<f32>(segments);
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
        m_CurrentVolume = child->GetCurrentVolume();
    } else if (!IsEnvelopeEnd()) {
        m_State = STATE_END;
    } else {
        Kill();
    }
}

/** Runs a sequence whose elements play together as layers of one track. */
void SeqVoice::UpdateLayer() {
    switch (m_State) {
    case STATE_START:
        if (!IsEnvelopeEnd()) {
            m_MaxDistance = 0.0f;
            for (s32 i = 0; i < m_Info->m_Count; i++) {
                f32 maxDistance;
                m_Children->m_Layer[i] = PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                                   &m_Info->m_Elements[m_Info->m_Order[i]], &maxDistance, true);
                Voice* child = GetChild(m_Children->m_Layer[i]);
                if (child != nullptr && child->IsActive()) {
                    child->SetVolume(1.0f, Fade(0.0f));
                }
                if (maxDistance > m_MaxDistance) {
                    m_MaxDistance = maxDistance;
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

/** Plays each element when its event flag gets the value the data names. */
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
                    if (flag->m_Value != data->m_EventFlagValue) {
                        m_Children->m_EventStarted[i] = false;
                    }
                } else if (flag->m_Value == data->m_EventFlagValue) {
                    m_Children->m_EventStarted[i] = true;
                    if (!m_Children->m_Event[i].isValid()) {
                        m_Children->m_Event[i] =
                            PlayChild(&m_Buffer->m_Elements[m_Info->m_Order[i]],
                                      &m_Info->m_Elements[m_Info->m_Order[i]], &m_MaxDistance, false);
                    }
                }
            }
        }
        if (m_Data->m_MaxTime >= 0.0f) {
            SEQ_VOICE_END_SINGLE();
        }
    }
}

#undef SEQ_VOICE_END_SINGLE

/** Whether the mixer slot lets the sequence play next to those that play already. */
bool SeqVoice::IsSlotActive() {
    Slot* slot = m_Slot.Get<Slot>();
    return slot->IsPlayable(this);
}

/** How far from the listener the sequence can be heard; 9999 while it plays. */
f32 SeqVoice::GetMaxDistance() const {
    if (const_cast<SeqVoice*>(this)->IsWaiting()) {
        return 9999.0f;
    }
    return m_MaxDistance;
}

/**
 * Lets the sequence fade out the way `fade` says if `actor` plays it. `force` makes the fade's
 * time the release time even if it is shorter.
 */
void SeqVoice::StopFrom(Fade fade, Actor* actor, bool force) {
    if (m_Actor.Get<Actor>() != actor) {
        return;
    }
    StopWithFade(fade, force);
}

/** Lets the sequence fade out, or its elements if it has no envelope for that. */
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

/**
 * Lets the sequence fade out the way `fade` says. `force` makes the fade's time the release time
 * even if it is shorter.
 */
void SeqVoice::Stop(Fade fade, bool force) { StopWithFade(fade, force); }

/** Ends the sequence at once if `actor` plays it. */
void SeqVoice::KillFrom(Actor* actor) {
    if (m_Actor.Get<Actor>() != actor) {
        return;
    }
    KillVoice();
}

/** Ends the sequence at once. */
void SeqVoice::Kill() { KillVoice(); }

/**
 * Mutes the sequence and its elements over `fade` milliseconds if `actor` plays it; it plays on
 * unheard.
 */
void SeqVoice::MuteFrom(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || m_Muted) {
        return;
    }
    m_Muted = true;
    ForEachChild([fade, actor](Voice* child) { child->MuteFrom(fade, actor); });
}

/** Mutes the sequence and its elements over `fade` milliseconds; it plays on unheard. */
void SeqVoice::Mute(f32 fade, bool force) {
    if (m_Stopped || m_State == STATE_NONE || m_Muted) {
        return;
    }
    m_Muted = true;
    ForEachChild([fade, force](Voice* child) { child->Mute(fade, force); });
}

/** Makes the sequence and its elements heard again over `fade` milliseconds if `actor` plays it. */
void SeqVoice::ResumeMuteFrom(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || !m_Muted) {
        return;
    }
    m_Muted = false;
    ForEachChild([fade, actor](Voice* child) { child->ResumeMuteFrom(fade, actor); });
}

/** Makes the sequence and its elements heard again over `fade` milliseconds. */
void SeqVoice::ResumeMute(f32 fade) {
    if (m_Stopped || m_State == STATE_NONE || !m_Muted) {
        return;
    }
    m_Muted = false;
    ForEachChild([fade](Voice* child) { child->ResumeMute(fade); });
}

/** Pauses the sequence and its elements over `fade` milliseconds if `actor` plays it. */
void SeqVoice::PauseFrom(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused) {
        return;
    }
    m_Paused = true;
    ForEachChild([fade, actor](Voice* child) { child->PauseFrom(fade, actor); });
}

/** Pauses the sequence and its elements over `fade` milliseconds. */
void SeqVoice::Pause(f32 fade, bool force) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused) {
        return;
    }
    m_Paused = true;
    ForEachChild([fade, force](Voice* child) { child->Pause(fade, force); });
}

/**
 * Lets the sequence and its elements go on over `fade` milliseconds if `actor` plays it, unless
 * the second pause holds.
 */
void SeqVoice::ResumePauseFrom(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused) {
        return;
    }
    m_Paused = false;
    ForEachChild([fade, actor](Voice* child) { child->ResumePauseFrom(fade, actor); });
}

/**
 * Lets the sequence and its elements go on over `fade` milliseconds, unless the second pause
 * holds.
 */
void SeqVoice::ResumePause(f32 fade) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused) {
        return;
    }
    m_Paused = false;
    ForEachChild([fade](Voice* child) { child->ResumePause(fade); });
}

/**
 * Sets the second pause of the sequence and its elements if `actor` plays it. The sequence goes on
 * only when both pauses have been taken back.
 */
void SeqVoice::Pause2From(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused2) {
        return;
    }
    m_Paused2 = true;
    ForEachChild([fade, actor](Voice* child) { child->Pause2From(fade, actor); });
}

/**
 * Sets the second pause of the sequence and its elements. The sequence goes on only when both
 * pauses have been taken back.
 */
void SeqVoice::Pause2(f32 fade, bool force) {
    if (m_Stopped || m_State == STATE_NONE || m_Paused2) {
        return;
    }
    m_Paused2 = true;
    ForEachChild([fade, force](Voice* child) { child->Pause2(fade, force); });
}

/**
 * Takes the second pause back if `actor` plays it. The sequence goes on unless the first pause
 * holds.
 */
void SeqVoice::ResumePause2From(f32 fade, Actor* actor) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    // The child of a cycle takes ResumePauseFrom.
    auto resume = [fade, actor](Voice* child) { child->ResumePause2From(fade, actor); };
    auto resumeCycle = [fade, actor](Voice* child) { child->ResumePauseFrom(fade, actor); };
    ForEachChild(resume, resumeCycle);
}

/** Takes the second pause back. The sequence goes on unless the first pause holds. */
void SeqVoice::ResumePause2(f32 fade) {
    if (m_Stopped || m_State == STATE_NONE || !m_Paused2) {
        return;
    }
    m_Paused2 = false;
    ForEachChild([fade](Voice* child) { child->ResumePause2(fade); });
}

/**
 * Whether the sequence waits to start or one of its elements passes `checkChild`. With `sequencePending` a sequence
 * that has elements left to play counts too.
 */
template <bool sequencePending, typename ChildCheck>
static inline bool IsSeqVoiceActiveImpl(SeqVoice* voice, ChildCheck&& checkChild) {
    if (voice->m_Data->m_MaxTime >= 0.0f && !voice->IsEnvelopeEnd()) {
        if (!voice->m_TimeOver) {
            // FAKE: a promise that is known to be true, which keeps the two returns apart. It adds no code.
            __builtin_assume(voice->m_Data->m_MaxTime >= 0.0f);
            return true;
        }
        return false;
    }
    if (voice->IsWaitStart() || voice->IsWaiting()) {
        return true;
    }
    if (voice->m_Data->m_NoSound != 0 && voice->m_Data->m_Loop != 0) {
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

/** Whether `actor` plays the sequence and it has not ended. */
bool SeqVoice::IsActiveFrom(Actor* actor) {
    if (m_Stopped || m_Actor.Get<Actor>() != actor || m_State == STATE_NONE) {
        return false;
    }
    return IsSeqVoiceActiveImpl<false>(this, [actor](Voice* child) { return child->IsActiveFrom(actor); });
}

/** Whether the sequence still plays. */
bool SeqVoice::IsActive() {
    if (m_Stopped || m_State == STATE_NONE) {
        return false;
    }
    return IsSeqVoiceActiveImpl<true>(this, [](Voice* child) { return child->IsActive(); });
}

/** Whether the sequence is muted. */
bool SeqVoice::IsMuted() const { return m_Muted; }

/** Whether the sequence is paused. */
bool SeqVoice::IsPaused() const { return m_Paused; }

/** How many children play under `label`. */
u32 SeqVoice::CountLabel(const char* label) {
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

/** The volume of the sequence, with those of all its slots. */
f32 SeqVoice::CalcVolume() const { return const_cast<SeqVoice*>(this)->CalcVolume(nullptr); }

/**
 * The volume of the sequence with those of its slot, the sequence it is part of, the voice it is
 * linked to and its action set, but without that of the slot `skip`.
 */
f32 SeqVoice::CalcVolume(Slot* skip) {
    m_Mutex.Lock();
    f32 volume = 0.0f;
    Actor* actor = m_Actor.Get<Actor>();
    if ((actor == nullptr || actor->m_IsActive) && !m_Invalid) {
        volume = Param::CalcVolume() * m_Data->m_Volume;
        if (!g_Proxy->IsPlayModeIgnored()) {
            s32 mode = g_Proxy->GetPlayMode();
            if (mode == PLAY_MODE_FIELD) {
                volume *= m_Data->m_ModeVolume[0];
            } else if (mode == PLAY_MODE_BATTLE) {
                volume *= m_Data->m_ModeVolume[1];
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
        if (evt::ActionSet* event = m_ActionSet.Get<evt::ActionSet>()) {
            volume *= event->GetVolume();
        }
    }
    m_Mutex.Unlock();
    return volume;
}

/**
 * The volume the sequence passes on to its vibrations: without the factors of the voice it is
 * linked to and of its action set, and without that of the slot `skip`.
 */
f32 SeqVoice::CalcVibrationVolume(Slot* skip) {
    m_Mutex.Lock();
    f32 volume = 0.0f;
    Actor* actor = m_Actor.Get<Actor>();
    if ((actor == nullptr || actor->m_IsActive) && !m_Invalid) {
        volume = Param::CalcVolume() * m_Data->m_Volume;
        if (!g_Proxy->IsPlayModeIgnored()) {
            s32 mode = g_Proxy->GetPlayMode();
            if (mode == PLAY_MODE_FIELD) {
                volume *= m_Data->m_ModeVolume[0];
            } else if (mode == PLAY_MODE_BATTLE) {
                volume *= m_Data->m_ModeVolume[1];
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

/** The pan of the sequence and of those it is an element of. */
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

/** The pitch of the sequence and of those it is an element of. */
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

/** Sets the flags of the sequence and its elements. */
void SeqVoice::SetFlags(u32 flags) {
    m_Flags = flags;
    ForEachChild([flags](Voice* child) { child->SetFlags(flags); });
}

/** Turns flags of the sequence and its elements on. */
void SeqVoice::OnFlags(u32 flags) {
    m_Flags |= flags;
    ForEachChild([flags](Voice* child) { child->OnFlags(flags); });
}

/** Turns flags of the sequence and its elements off. */
void SeqVoice::OffFlags(u32 flags) {
    m_Flags &= ~flags;
    ForEachChild([flags](Voice* child) { child->OffFlags(flags); });
}

/** Holds the sequence and its elements, or lets them go. */
void SeqVoice::SetHold(bool hold) {
    m_Hold = hold;
    ForEachChild([hold](Voice* child) { child->SetHold(hold); });
}

/** Sets the volume of layer `index`; only for a layered sequence. */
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

/** The volume of layer `index`; 0 for a sequence that is not layered. */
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

/** A handle to layer `index`; empty for a sequence that is not layered. */
Handle SeqVoice::GetChildHandle(u32 index) {
    if (m_Buffer->m_Type == data::SeqVoiceBuffer::TYPE_LAYER && m_Info->m_Count > 0 &&
        index <= static_cast<u32>(m_Info->m_Count - 1)) {
        return m_Children->m_Layer[index];
    }
    return Handle();
}

/** The distance at which the last of its elements falls silent. */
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

/** How long the sequence's own sound has played, 0 without one. The offset is not used. */
f32 SeqVoice::GetPlayTime(s32 offset) {
    if (m_Sound != nullptr) {
        return m_Sound->GetPlayTime();
    }
    return 0.0f;
}

/** Whether all elements of a layered or parallel sequence have looped; true for the other types. */
bool SeqVoice::HasLooped() {
    s32 type = m_Buffer->m_Type;
    if (type == data::SeqVoiceBuffer::TYPE_LAYER) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Layer[i]);
            if (child != nullptr && !child->HasLooped()) {
                return false;
            }
        }
    } else if (type == data::SeqVoiceBuffer::TYPE_PARALLEL) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            Voice* child = GetChild(m_Children->m_Parallel[i]);
            if (child != nullptr && !child->HasLooped()) {
                return false;
            }
        }
    }
    return true;
}

/** Has the elements of a layered or parallel sequence forget that they have looped. */
void SeqVoice::ResetLooped() {
    s32 type = m_Buffer->m_Type;
    if (type == data::SeqVoiceBuffer::TYPE_LAYER) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                child->ResetLooped();
            }
        }
    } else if (type == data::SeqVoiceBuffer::TYPE_PARALLEL) {
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                child->ResetLooped();
            }
        }
    }
}

/** How loud the loudest element plays now. */
f32 SeqVoice::GetCurrentVolume() const {
    f32 volume = 0.0f;
    switch (m_Buffer->m_Type) {
    case data::SeqVoiceBuffer::TYPE_RANDOM:
        if (Voice* child = GetChild(m_Children->m_Random)) {
            volume = child->GetCurrentVolume();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SHUFFLE:
        if (Voice* child = GetChild(m_Children->m_Shuffle)) {
            volume = child->GetCurrentVolume();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_CYCLE:
        if (Voice* child = GetChild(m_Children->m_Cycle)) {
            volume = child->GetCurrentVolume();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_PARALLEL:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Parallel[i])) {
                f32 childVolume = child->GetCurrentVolume();
                if (childVolume > volume) {
                    volume = childVolume;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SELECT:
        if (Voice* child = GetChild(m_Children->m_Select)) {
            volume = child->GetCurrentVolume();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_SEQUENCE:
        if (Voice* child = GetChild(m_Children->m_Sequence)) {
            volume = child->GetCurrentVolume();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_DISTANCE:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Distance[i])) {
                f32 childVolume = child->GetCurrentVolume();
                if (childVolume > volume) {
                    volume = childVolume;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_BLEND:
        if (Voice* child = GetChild(m_Children->m_Blend)) {
            volume = child->GetCurrentVolume();
        }
        break;
    case data::SeqVoiceBuffer::TYPE_LAYER:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Layer[i])) {
                f32 childVolume = child->GetCurrentVolume();
                if (childVolume > volume) {
                    volume = childVolume;
                }
            }
        }
        break;
    case data::SeqVoiceBuffer::TYPE_EVENT:
        for (s32 i = 0; i < m_Info->m_Count; i++) {
            if (Voice* child = GetChild(m_Children->m_Event[i])) {
                f32 childVolume = child->GetCurrentVolume();
                if (childVolume > volume) {
                    volume = childVolume;
                }
            }
        }
        break;
    }
    return volume;
}

/** The number of the sequence's data. */
s32 SeqVoice::GetDataNumber() const { return m_Info->m_Index; }

/** The number of the data whose limits the sequence shares. */
s32 SeqVoice::GetDataGroupIndex() const { return m_Info->m_GroupIndex; }

/** Sets whether the voice is only prepared. */
// FAKE: an invented function, which only fixes the order of two instructions.
static inline void SetPrepare(PlayParam& param, bool layer) { param.m_Prepare = layer; }

/**
 * Plays the element `data` as a child; `maxDistance` gets the distance at which it can still be heard. The child of a
 * layered sequence is only prepared, so that all layers can start together.
 */
VoiceHandle SeqVoice::PlayChild(const data::VoiceBuffer* data, data::SeqVoiceInfo::Element* element, f32* maxDistance,
                                bool layer) {
    *maxDistance = 0.0f;
    Handle slot = m_Slot;
    if (data->m_SlotName[0] != '\0') {
        slot.clear();
    }
    PlayParam param(0.0f, 0.0f, 1.0f, m_LoadData, m_SkipTime, m_PlayFlags, m_ListenerIndex);
    SetPrepare(param, layer);
    Handle actor = m_Actor;
    Manager* owner = m_Owner;
    Handle self(static_cast<HandlePtr*>(this));
    VoiceHandle handle = owner->PlayVoiceData(slot, "", data, element, actor, param, self);
    Voice* child = handle.Get<Voice>();
    if (child == nullptr || !child->IsActive()) {
        *maxDistance = m_Owner->m_DefaultMaxDistance;
    } else {
        child->SetFlags(GetFlags());
        child->SetHold(m_Hold);
        *maxDistance = child->GetMaxDistance();
    }
    return handle;
}

/** The flags of the voice. */
u32 Voice::GetFlags() const { return m_Flags; }

/** Whether any of the given flags is set. */
bool Voice::IsFlags(u32 flags) const { return (m_Flags & flags) != 0; }

/** Whether the voice plays only as long as it is held. */
bool Voice::IsHold() const { return m_Hold; }

namespace {

/** Copies `src` into `dst`, an empty string for null. */
inline void CopyName(char* dst, const char* src) {
    if (src == nullptr) {
        dst[0] = '\0';
    } else {
        strcpy(dst, src);
    }
}

}  // namespace

/** Copies the set fields of `sub`. */
void data::VoiceBuffer::Merge(const VoiceBuffer* sub) {
    CopyName(m_Name, sub->m_Name);
    m_Hash = sub->m_Hash;
    if (sub->m_SlotName[0] != '\0') {
        strcpy(m_SlotName, sub->m_SlotName);
    }
    if (sub->m_SubSlotName[0] != '\0') {
        strcpy(m_SubSlotName, sub->m_SubSlotName);
    }
    if (sub->m_SubSlot2Name[0] != '\0') {
        strcpy(m_SubSlot2Name, sub->m_SubSlot2Name);
    }
    if (sub->m_PlayerName[0] != '\0') {
        strcpy(m_PlayerName, sub->m_PlayerName);
    }
    if (sub->m_SeqLoop >= -9999) {
        m_SeqLoop = sub->m_SeqLoop;
    }
    if (sub->m_NoSound >= -9999) {
        m_NoSound = sub->m_NoSound;
    }
    if (sub->m_Loop >= -9999) {
        m_Loop = sub->m_Loop;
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
    if (sub->m_IntervalType >= -9999) {
        m_IntervalType = sub->m_IntervalType;
    }
    if (sub->m_PlayInterval > UNSET_VALUE) {
        m_PlayInterval = sub->m_PlayInterval;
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
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 5; i++) {
        if (sub->m_Envelope[i] > UNSET_VALUE) {
            m_Envelope[i] = sub->m_Envelope[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomVolume[i] > UNSET_VALUE) {
            m_RandomVolume[i] = sub->m_RandomVolume[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomPitch[i] > UNSET_VALUE) {
            m_RandomPitch[i] = sub->m_RandomPitch[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomPan[i] > UNSET_VALUE) {
            m_RandomPan[i] = sub->m_RandomPan[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomSpan[i] > UNSET_VALUE) {
            m_RandomSpan[i] = sub->m_RandomSpan[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 2; i++) {
        if (sub->m_RandomDelay[i] > UNSET_VALUE) {
            m_RandomDelay[i] = sub->m_RandomDelay[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 4; i++) {
        if (sub->m_VolumeSwing[i] > UNSET_VALUE) {
            m_VolumeSwing[i] = sub->m_VolumeSwing[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
#pragma clang loop unroll(full)
    for (s32 i = 0; i < 4; i++) {
        if (sub->m_PitchSwing[i] > UNSET_VALUE) {
            m_PitchSwing[i] = sub->m_PitchSwing[i];
        }
    }
// Kept (possibly original): the loop is unrolled as in the original.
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
    if (sub->m_3DFlags >= -9999) {
        m_3DFlags = sub->m_3DFlags;
    }
    if (sub->m_ActorScale[0] > UNSET_VALUE) {
        m_ActorScale[0] = sub->m_ActorScale[0];
    }
    if (sub->m_ActorScale[1] > UNSET_VALUE) {
        m_ActorScale[1] = sub->m_ActorScale[1];
    }
    if (sub->m_TriggerSetName[0] != '\0') {
        strcpy(m_TriggerSetName, sub->m_TriggerSetName);
        m_TriggerSetId = sub->m_TriggerSetId;
    }
    if (sub->m_ActionSetName[0] != '\0') {
        strcpy(m_ActionSetName, sub->m_ActionSetName);
        m_ActionSetId = sub->m_ActionSetId;
    }
    if (sub->m_EventFlagName[0] != '\0') {
        strcpy(m_EventFlagName, sub->m_EventFlagName);
    }
    if (sub->m_EventFlagValue >= -9999) {
        m_EventFlagValue = sub->m_EventFlagValue;
    }
    if (sub->m_EventFlagMode >= -9999) {
        m_EventFlagMode = sub->m_EventFlagMode;
    }
    // The options are taken one by one, not in a loop, because that gives the original's code.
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

/** Copies `data`. */
void data::SlotBuffer::Set(const SlotData* data) {
    CopyName(m_Name, data->name);
    CopyName(m_ParentName, data->parentName);
    m_VoiceLimit = data->voiceLimit;
    m_Volume = data->volume;
    m_Lpf = data->lpf;
    m_Hpf = data->hpf;
    m_UseFilter = data->useFilter;
    for (s32 i = 0; i < EVENT_SET_NAME_COUNT; i++) {
        const char* name = data->eventSetNames[i];
        CopyName(m_EventSetNames[i], name);
    }
}

/** Starts the slot's signals. */
void Slot::Initialize() {
    auto createTriggerSet = [this](s32 i) {
        const char* name = m_Data.m_EventSetNames[i];
        if (name[0] != '\0') {
            m_TriggerSets[i] = m_Owner->m_TriggerManager->CreateTriggerSet(name, GetName());
            if (m_TriggerSets[i].isValid()) {
                evt::TriggerSet* set = m_TriggerSets[i].Get<evt::TriggerSet>();
                Handle self;
                // FAKE: Invalidate(), not clear(), which writes the two halves of the empty handle in the other order.
                self.Invalidate();
                self.Set(this);
                set->SetSlot(self);
            }
        }
    };
    auto createActionSet = [this](s32 i) {
        const char* name = m_Data.m_EventSetNames[EVENT_SET_COUNT + i];
        if (name[0] != '\0') {
            m_ActionSets[i] = m_Owner->m_ActionManager->CreateActionSet(name, GetName());
            if (m_ActionSets[i].isValid()) {
                evt::ActionSet* set = m_ActionSets[i].Get<evt::ActionSet>();
                Handle self;
                // FAKE: Invalidate(), not clear(), which writes the two halves of the empty handle in the other order.
                self.Invalidate();
                self.Set(this);
                set->SetSlot(self);
            }
        }
    };
    if (m_Data.m_EventSetNames[0][0] != '\0' || m_Data.m_EventSetNames[1][0] != '\0' ||
        m_Data.m_EventSetNames[2][0] != '\0' || m_Data.m_EventSetNames[3][0] != '\0') {
        createTriggerSet(0);
        createTriggerSet(1);
        createTriggerSet(2);
        createTriggerSet(3);
    }
    if (m_Data.m_EventSetNames[4][0] != '\0' || m_Data.m_EventSetNames[5][0] != '\0' ||
        m_Data.m_EventSetNames[6][0] != '\0' || m_Data.m_EventSetNames[7][0] != '\0') {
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

/** A mixer slot with the settings of `data`, not yet connected to its parent. */
Slot::Slot(Manager* owner, const data::SlotData* data)
    : Obj(owner, data->name), m_Node(), m_Data(data::SlotBuffer::FakeTag{}, &m_Parent), m_Parent(Handle::FakeTag{}),
      m_Voices(offsetof(Voice, m_SlotNode)), m_SeqVoices(offsetof(SeqVoice, m_SlotSubNode)),
      m_VibVoices(offsetof(VibVoice, m_SlotSubNode)),
      m_VoiceCount(0), m_SeqVoiceCount(0), m_VibVoiceCount(0), m_Serial(1),
      m_ActionVolumes{{1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}} {
    memset(&m_Data, 0, sizeof(m_Data));
    m_Data.Set(data);
    Initialize();
}

}  // namespace snd
