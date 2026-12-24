// The sound library's API functions that forward to snd::Manager and the objects it owns.

#include "snd/data/data.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/fnd/math.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/slot.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {

namespace se {

VoiceHandle Play(const char* name, const char* flag_name, Fade fade, f32 dly, f32 vol, s32 mode, u32 flags,
                 s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, Handle(), param, Handle());
}

/**
 * Sound effects. Prepare loads the voice `name` with the replace flag `flag_name` for a later
 * Start; Play starts it at once; the Pos variants place it. The last three parameters go into the
 * play parameters unchanged; every caller passes the defaults. The variant for an actor.
 */
VoiceHandle Play(const char* name, const char* flag_name, const Handle& actor, Fade fade, f32 dly, f32 vol,
                 s32 mode, u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, actor, param, Handle());
}

VoiceHandle PlayPos(const char* name, const char* flag_name, f32 x, f32 y, f32 z, Fade fade, f32 dly,
                    f32 vol, s32 mode, u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    return Manager::s_Instance->PlayVoicePos(Handle(), x, y, z, name, flag_name, nullptr, param);
}

VoiceHandle Prepare(const char* name, const char* flag_name, Fade fade, f32 dly, f32 vol, s32 mode,
                    u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    param.m_Prepare = true;
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, Handle(), param, Handle());
}

VoiceHandle PreparePos(const char* name, const char* flag_name, f32 x, f32 y, f32 z, Fade fade, f32 dly,
                       f32 vol, s32 mode, u32 flags, s32 id) {
    // FAKE: an empty asm that only chooses registers.
    FAKE_BARRIER();
    PlayParam param(fade, dly, vol, mode, flags, id);
    param.m_Prepare = true;
    return Manager::s_Instance->PlayVoicePos(Handle(), x, y, z, name, flag_name, nullptr, param);
}

/** The variant with the position as a vector. */
VoiceHandle PlayPos(const char* name, const char* flag_name, const fnd::Vec3& pos, Fade fade, f32 dly, f32 vol,
                    s32 mode, u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    return Manager::s_Instance->PlayVoicePos(Handle(), name, flag_name, pos, nullptr, param);
}

/** The variant with the position as a vector. */
VoiceHandle PreparePos(const char* name, const char* flag_name, const fnd::Vec3& pos, Fade fade, f32 dly,
                       f32 vol, s32 mode, u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    param.m_Prepare = true;
    return Manager::s_Instance->PlayVoicePos(Handle(), name, flag_name, pos, nullptr, param);
}

/** Stops the voice called `name`. */
void Stop(const char* name, Fade fade) {
    VoiceHandle voice = Manager::s_Instance->GetVoiceHandle(name);
    if (voice.isValid()) {
        Manager::s_Instance->StopVoice(voice, fade, Handle(voice.Get<Voice>()->m_Actor.GetPtr()), false);
    }
}

void Start(Handle& handle) {
    if (handle.isValid()) {
        handle.Get<Voice>()->Start();
    }
}

void Stop(Handle& handle, Fade fade) {
    if (handle.isValid()) {
        Manager::s_Instance->StopVoice(handle, fade, Handle(handle.Get<Voice>()->m_Actor.GetPtr()), false);
    }
}

/** Stops without the voice's release phase. */
void StopNoRelease(Handle& handle, Fade fade) {
    if (handle.isValid()) {
        Manager::s_Instance->StopVoice(handle, fade, Handle(handle.Get<Voice>()->m_Actor.GetPtr()), true);
    }
}

void Kill(Handle& handle) {
    if (handle.isValid()) {
        Manager::s_Instance->KillVoice(handle, Handle(handle.Get<Voice>()->m_Actor.GetPtr()));
    }
}

void StopAll(Fade fade) {
    Manager::s_Instance->StopAllSE(fade);
}

bool IsActive(Handle& handle) {
    if (handle.isValid()) {
        return Manager::s_Instance->IsActiveVoice(handle);
    }
    return false;
}

void KillAll() {
    Manager::s_Instance->KillAllSE();
}

void Silent(Handle& handle, f32 rate, Fade fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->Silent(rate, fade);
    }
}

void SetVolume(Handle& handle, f32 vol, Fade fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetVolume(vol, fade);
    }
}

f32 GetVolume(Handle& handle) {
    if (handle.isValid()) {
        return static_cast<Param*>(handle.Get<Voice>())->GetVolume();
    }
    return 0.0f;
}

/** The second volume stage. */
void SetVolumeEx(Handle& handle, f32 vol, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetVolumeEx(vol, fade);
    }
}

void SetPitch(Handle& handle, f32 pitch, Fade fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetPitch(pitch, fade);
    }
}

void SetPan(Handle& handle, f32 pan, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetPan(pan, fade);
    }
}

void SetSpan(Handle& handle, f32 pan, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetSpan(pan, fade);
    }
}

void Mute(Handle& handle, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->Mute(fade, false);
    }
}

/** Makes a muted sound heard again over `fade` milliseconds. */
void ResumeMute(Handle& handle, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->ResumeMute(fade);
    }
}

void Pause(Handle& handle, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->Pause(fade, false);
    }
}

/** Lets a paused sound go on, over `fade` milliseconds. */
void ResumePause(Handle& handle, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->ResumePause(fade);
    }
}

void SetBiquad(Handle& handle, f32 pow, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetBiquad(pow, fade);
    }
}

void SetLpf(Handle& handle, f32 pow, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetLpf(pow, fade);
    }
}

bool IsPrepared(Handle& handle) {
    if (handle.isValid()) {
        return handle.Get<Voice>()->IsPrepared();
    }
    return false;
}

void SetPos(Handle& handle, const fnd::Vec3& pos) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetPos(pos);
    }
}

void SetPos(Handle& handle, f32 x, f32 y, f32 z) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetPos(x, y, z);
    }
}

void GetPos(Handle& handle, fnd::Vec3& pos) {
    if (handle.isValid()) {
        pos = handle.Get<Voice>()->GetPos();
    }
}

f32 GetPlayTime(Handle& handle) {
    if (handle.isValid()) {
        return handle.Get<Voice>()->GetPlayTime(0);
    }
    return 0.0f;
}

}  // namespace se

/**
 * The listener in use (Manager::m_ListenerIndex): released from and held to its position, placed,
 * turned to `angle` degrees, its angle and both at once; SwitchListener uses the other one.
 */
void ResumeListener() { Manager::s_Instance->EnableListener(-1); }

void HoldListener() { Manager::s_Instance->DisableListener(-1); }

/**
 * The listener: its position (its direction is SetListenerAngle above); switches to the other of
 * the two listeners; the surround of the vibration.
 */
void SetListenerPos(f32 x, f32 y, f32 z) { Manager::s_Instance->SetListenerPos(x, y, z, -1); }

/** Turns the listener to face `angle` degrees. */
void SetListenerAngle(f32 angle) {
    f32 x = 0.0f;
    f32 z = 0.0f;
    fnd::AddPolar(1.0f, angle, &x, &z);
    Manager::s_Instance->SetListenerFront(x, 0.0f, z, -1);
}

/** The angle in degrees the listener faces. */
f32 GetListenerAngle() {
    Listener* listener = Manager::s_Instance->GetListenerHandle(-1).Get<Listener>();
    return fnd::Angle(0.0f, 0.0f, listener->m_Front.x, listener->m_Front.z);
}

/** The position of the listener. */
fnd::Vec3 GetListenerPos(Handle& handle) {
    return Manager::s_Instance->GetListenerHandle(-1).Get<Listener>()->GetPos();
}

void SetListener(f32 x, f32 y, f32 z, f32 angle) {
    Manager::s_Instance->SetListenerPos(x, y, z, -1);
    f32 frontX = 0.0f;
    f32 frontZ = 0.0f;
    fnd::AddPolar(1.0f, angle, &frontX, &frontZ);
    Manager::s_Instance->SetListenerFront(frontX, 0.0f, frontZ, -1);
}

/** Where the player is, the centre of the surround set-up and the set-up itself. */
void SetPlayerPos(f32 x, f32 y, f32 z) { Manager::s_Instance->SetListenerOffset(x, y, z); }

void SwitchListener() { Manager::s_Instance->m_ListenerIndex = Manager::s_Instance->m_ListenerIndex == 0; }

/** Handles to the voice and the mixer slot called `name`. */
VoiceHandle GetVoiceHandle(const char* name) {
    return Manager::s_Instance->GetVoiceHandle(name);
}

SlotHandle GetSlotHandle(const char* name) {
    return Manager::s_Instance->GetSlotHandle(name);
}

namespace slot {

namespace {

/** Sets the slot's volume over `fade` milliseconds. */
inline void ApplyVolume(Slot* slot, f32 vol, f32 fade) { slot->SetVolume(vol, Fade(fade)); }

}  // namespace

/**
 * The mixer slot `name`: volume (three stages), silencing, mute, pause, filters and the aux send,
 * each over `fade` milliseconds.
 */
void SetVolume(const char* name, f32 vol, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        ApplyVolume(slot.Get<Slot>(), vol, fade);
    }
}

void SetVolumeEx(const char* name, f32 vol, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetVolumeEx(vol, fade);
    }
}

/** Changes the third volume of the slot `name` over `fade` milliseconds. */
void SetVolumeExEx(const char* name, f32 vol, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetVolumeExEx(vol, fade);
    }
}

f32 GetVolume(const char* name) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        return slot.Get<Slot>()->GetVolume();
    }
    return 0.0f;
}

/** The second volume of the slot `name`, 0 if there is no such slot. */
f32 GetVolumeEx(const char* name) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        return slot.Get<Slot>()->GetVolumeEx();
    }
    return 0.0f;
}

/** The third volume of the slot `name`, 0 if there is no such slot. */
f32 GetVolumeExEx(const char* name) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        return slot.Get<Slot>()->GetVolumeExEx();
    }
    return 0.0f;
}

void Silent(const char* name, f32 rate, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->Silent(rate, fade);
    }
}

void Mute(const char* name, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->Mute(fade, false);
    }
}

/** Makes the muted slot `name` heard again over `fade` milliseconds. */
void ResumeMute(const char* name, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->ResumeMute(fade);
    }
}

void Pause(const char* name, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->Pause(fade);
    }
}

/** Lets the paused slot `name` go on, over `fade` milliseconds. */
void ResumePause(const char* name, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->ResumePause(fade);
    }
}

/** Changes the low-pass filter of the slot `name` over `fade` milliseconds. */
void SetLPF(const char* name, f32 lpf, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetLpf(lpf, fade);
    }
}

/** The second low-pass stage and the low-pass value; no native calls them. */
void SetLPFEx(const char* name, f32 lpf, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetLpfEx(lpf, fade);
    }
}

/** The low-pass filter value of the slot `name`, 0 if there is no such slot. */
f32 GetLPF(const char* name) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        return slot.Get<Slot>()->GetLpf();
    }
    return 0.0f;
}

/** Changes the high-pass filter of the slot `name` over `fade` milliseconds. */
void SetHPF(const char* name, f32 hpf, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetHpf(hpf, fade);
    }
}

/** Changes what the slot `name` sends to the first effect bus over `fade` milliseconds. */
void SetSendAuxA(const char* name, f32 send, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetSendAuxA(send, fade);
    }
}

void SetVolumeAll(f32 vol, f32 fade) { Manager::s_Instance->SetSlotVolume(vol, fade); }

/**
 * The second and third volume stages of every slot but the master's. The second and third volume
 * stages of every slot.
 */
void SetVolumeExAll(f32 vol, f32 fade) { Manager::s_Instance->SetSlotVolumeEx(vol, fade); }

void SetVolumeExExAll(f32 vol, f32 fade) { Manager::s_Instance->SetSlotVolumeExEx(vol, fade); }

void SetLPFAll(f32 lpf, f32 fade) { Manager::s_Instance->SetSlotLpf(lpf, fade); }

void SetSendAuxAAll(f32 send, f32 fade) { Manager::s_Instance->SetSlotSendAuxA(send, fade); }

}  // namespace slot

/** A handle to the actor `name`; gives one back. */
ActorHandle GetActorHandle(const char* name, s32 index) {
    return Manager::s_Instance->GetActorHandle(name, 0, index);
}

void ReleaseActor(Handle& actor) {
    if (actor.isValid()) {
        Manager::s_Instance->ReleaseActor(actor, false);
    }
}

namespace effect {

/** Switches the bus set-up to the one named `id`; the natives pass `mode` 1. */
void Change(const char* id, s32 mode) {
    Manager::s_Instance->m_Effect->Change(mode, id);
}

/** Sets parameter `param` of effect bus `bus`. */
void SetParam(s32 bus, s32 param, f32 value, f32 fade) {
    Manager::s_Instance->m_Effect->SetParam(bus, param, value, fade);
}

/** Sets how much of every voice also goes to effect A (Effect::m_MasterSendAuxA). */
void SetEnvLevel(f32 level) { Manager::s_Instance->m_Effect->m_MasterSendAuxA = level; }

}  // namespace effect

namespace bus {

/** Switches the bus set-up to the one named `id`; the natives pass `mode` 1. */
void Change(const char* id, s32 mode) {
    Manager::s_Instance->m_Bus->Change(mode, id);
}

}  // namespace bus

/** The define data as numbers, 0 if there is none. */
f32 GetDefineFloat(const char* name) {
    const data::DefineData* data = data::GetDefineData(name);
    if (data != nullptr) {
        return data->value.f;
    }
    return 0.0f;
}

/** The value of the constant `name` of the sound data as a whole number, 0 if there is none. */
s32 GetDefineInt(const char* name) {
    const data::DefineData* data = data::GetDefineData(name);
    if (data != nullptr) {
        return static_cast<s32>(data->value.f);
    }
    return 0;
}

/** Moves the point the game measures the distance and the side of sounds from, and turns it to `angle`. */
void SetSurroundCenter(f32 x, f32 y, f32 z, f32 angle) {
    Manager::SurroundCenter center = {x, y, z, angle};
    Manager::s_Instance->SetSurroundCenter(center, -1);
}

void SetSurround(const data::SurroundData* data) { Manager::s_Instance->SetDummySurround(*data); }

/** The sound triggers and sound actions. */
Handle CreateSoundTrigger(const char* name) {
    return Manager::s_Instance->m_TriggerManager->CreateTriggerSet(name, nullptr);
}

void DestroySoundTrigger(Handle& handle) { Manager::s_Instance->m_TriggerManager->DestroyTriggerSet(handle); }

/** Passes the string `str` to the sound trigger `trigger`. */
void SoundTriggerSetString(Handle& handle, const char* str) {
    evt::TriggerSet* set = handle.Get<evt::TriggerSet>();
    if (set != nullptr) {
        set->SetString(str);
    }
}

Handle CreateSoundAction(const char* name) { return Manager::s_Instance->m_ActionManager->CreateActionSet(name, nullptr); }

void DestroySoundAction(Handle& handle) { Manager::s_Instance->m_ActionManager->DestroyActionSet(handle); }

void StopAllSoundAction(f32 fade) { Manager::s_Instance->m_ActionManager->ResetParams(fade); }

namespace evt {

/** Sets and reads the event flag `flag_name`. */
void SetEventValue(const char* flag_name, s32 val) {
    snd::Manager::s_Instance->m_EvtManager->SetEventValue(flag_name, val);
}

s32 GetEventValue(const char* flag_name) {
    return snd::Manager::s_Instance->m_EvtManager->GetEventValue(flag_name);
}

/** Starts the event `event`; the handle names its script. */
EventHandle Run(const char* event) {
    return snd::Manager::s_Instance->m_EvtManager->Run(event);
}

}  // namespace evt

/** Whether the sound data has the label `label`. */
bool IsExistLabel(const char* label) { return Manager::s_Instance->FindData(label) != -1; }

/** Restarts the sequence voice `label`. */
void ResetSeqVoice(const char* label) {
    Manager::s_Instance->ResetSeqVoice(label);
}

}  // namespace snd
