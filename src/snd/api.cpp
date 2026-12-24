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

/**
 * Plays the sound `name` after `dly` milliseconds, at the volume `vol`. `flag_name` names the data
 * to use under a badge or a moon. It starts `skipTime` milliseconds into the sound and is heard by the
 * listener `listenerIndex`; `flags` is only kept, and always the default.
 */
VoiceHandle Play(const char* name, const char* flag_name, Fade fade, f32 dly, f32 vol, s32 skipTime,
                 u32 flags, s32 listenerIndex) {
    PlayParam param(fade, dly, vol, skipTime, flags, listenerIndex);
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, Handle(), param, Handle());
}

/** Plays the sound `name` at `actor`. The other parameters are as for Play without an actor. */
VoiceHandle Play(const char* name, const char* flag_name, const Handle& actor, Fade fade, f32 dly, f32 vol,
                 s32 skipTime, u32 flags, s32 listenerIndex) {
    PlayParam param(fade, dly, vol, skipTime, flags, listenerIndex);
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, actor, param, Handle());
}

/** Plays the sound `name` at a place. The other parameters are as for Play. */
VoiceHandle PlayPos(const char* name, const char* flag_name, f32 x, f32 y, f32 z, Fade fade, f32 dly,
                    f32 vol, s32 skipTime, u32 flags, s32 listenerIndex) {
    PlayParam param(fade, dly, vol, skipTime, flags, listenerIndex);
    return Manager::s_Instance->PlayVoicePos(Handle(), x, y, z, name, flag_name, nullptr, param);
}

/**
 * Loads the sound `name` so that Start can start it without a delay. The parameters are as for
 * Play.
 */
VoiceHandle Prepare(const char* name, const char* flag_name, Fade fade, f32 dly, f32 vol, s32 skipTime,
                    u32 flags, s32 listenerIndex) {
    PlayParam param(fade, dly, vol, skipTime, flags, listenerIndex);
    param.m_Prepare = true;
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, Handle(), param, Handle());
}

/**
 * Loads the sound `name` at a place so that Start can start it without a delay. The parameters are
 * as for Play.
 */
VoiceHandle PreparePos(const char* name, const char* flag_name, f32 x, f32 y, f32 z, Fade fade, f32 dly,
                       f32 vol, s32 skipTime, u32 flags, s32 listenerIndex) {
    // FAKE: an empty asm that stands between two steps; it does nothing.
    FAKE_BARRIER();
    PlayParam param(fade, dly, vol, skipTime, flags, listenerIndex);
    param.m_Prepare = true;
    return Manager::s_Instance->PlayVoicePos(Handle(), x, y, z, name, flag_name, nullptr, param);
}

/** Plays the sound `name` at `pos`. The other parameters are as for Play. */
VoiceHandle PlayPos(const char* name, const char* flag_name, const fnd::Vec3& pos, Fade fade, f32 dly, f32 vol,
                    s32 skipTime, u32 flags, s32 listenerIndex) {
    PlayParam param(fade, dly, vol, skipTime, flags, listenerIndex);
    return Manager::s_Instance->PlayVoicePos(Handle(), name, flag_name, pos, nullptr, param);
}

/**
 * Loads the sound `name` at `pos` so that Start can start it without a delay. The parameters are
 * as for Play.
 */
VoiceHandle PreparePos(const char* name, const char* flag_name, const fnd::Vec3& pos, Fade fade, f32 dly,
                       f32 vol, s32 skipTime, u32 flags, s32 listenerIndex) {
    PlayParam param(fade, dly, vol, skipTime, flags, listenerIndex);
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

/** Starts a sound that Prepare has loaded. */
void Start(Handle& handle) {
    if (handle.isValid()) {
        handle.Get<Voice>()->Start();
    }
}

/** Lets a sound fade out. */
void Stop(Handle& handle, Fade fade) {
    if (handle.isValid()) {
        Manager::s_Instance->StopVoice(handle, fade, Handle(handle.Get<Voice>()->m_Actor.GetPtr()), false);
    }
}

/** Lets a sound fade out in the time of `fade`, without the release its data asks for. */
void StopNoRelease(Handle& handle, Fade fade) {
    if (handle.isValid()) {
        Manager::s_Instance->StopVoice(handle, fade, Handle(handle.Get<Voice>()->m_Actor.GetPtr()), true);
    }
}

/** Ends a sound at once. */
void Kill(Handle& handle) {
    if (handle.isValid()) {
        Manager::s_Instance->KillVoice(handle, Handle(handle.Get<Voice>()->m_Actor.GetPtr()));
    }
}

/** Lets every sound effect fade out. */
void StopAll(Fade fade) {
    Manager::s_Instance->StopAllSE(fade);
}

/** Whether a sound still plays. */
bool IsActive(Handle& handle) {
    if (handle.isValid()) {
        return Manager::s_Instance->IsActiveVoice(handle);
    }
    return false;
}

/** Ends every sound effect at once. */
void KillAll() {
    Manager::s_Instance->KillAllSE();
}

/** Turns a sound down to `rate` of its volume. */
void Silent(Handle& handle, f32 rate, Fade fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->Silent(rate, fade);
    }
}

/** Sets the volume of a sound. */
void SetVolume(Handle& handle, f32 vol, Fade fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetVolume(vol, fade);
    }
}

/** The volume of a sound, 0 once it is gone. */
f32 GetVolume(Handle& handle) {
    if (handle.isValid()) {
        return static_cast<Param*>(handle.Get<Voice>())->GetVolume();
    }
    return 0.0f;
}

/** Sets the second volume stage of a sound, which is multiplied with the first. */
void SetVolumeEx(Handle& handle, f32 vol, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetVolumeEx(vol, fade);
    }
}

/** Changes the pitch of a sound. */
void SetPitch(Handle& handle, f32 pitch, Fade fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetPitch(pitch, fade);
    }
}

/** Moves a sound between left and right. */
void SetPan(Handle& handle, f32 pan, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetPan(pan, fade);
    }
}

/** Moves a sound between front and rear. */
void SetSpan(Handle& handle, f32 pan, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetSpan(pan, fade);
    }
}

/** Mutes a sound over `fade` milliseconds; it plays on unheard. */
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

/** Pauses a sound over `fade` milliseconds. */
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

/** Sets the strength of a sound's extra (biquad) filter. */
void SetBiquad(Handle& handle, f32 pow, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetBiquad(pow, fade);
    }
}

/** Sets the strength of a sound's low-pass filter. */
void SetLpf(Handle& handle, f32 pow, f32 fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetLpf(pow, fade);
    }
}

/** Whether a sound has loaded far enough to start. */
bool IsPrepared(Handle& handle) {
    if (handle.isValid()) {
        return handle.Get<Voice>()->IsPrepared();
    }
    return false;
}

/** Moves a sound to a place. */
void SetPos(Handle& handle, const fnd::Vec3& pos) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetPos(pos);
    }
}

/** Moves a sound to a place. */
void SetPos(Handle& handle, f32 x, f32 y, f32 z) {
    if (handle.isValid()) {
        handle.Get<Voice>()->SetPos(x, y, z);
    }
}

/** The place of a sound; `pos` stays as it is once the sound is gone. */
void GetPos(Handle& handle, fnd::Vec3& pos) {
    if (handle.isValid()) {
        pos = handle.Get<Voice>()->GetPos();
    }
}

/** How many milliseconds a sound has played, 0 once it is gone. */
f32 GetPlayTime(Handle& handle) {
    if (handle.isValid()) {
        return handle.Get<Voice>()->GetPlayTime(0);
    }
    return 0.0f;
}

}  // namespace se

/** Lets the listener hear again after HoldListener. */
void ResumeListener() {
    Manager::s_Instance->EnableListener(-1);
}

/** Switches the listener off: nothing with a position is heard. */
void HoldListener() {
    Manager::s_Instance->DisableListener(-1);
}

/** Puts the listener at a place. */
void SetListenerPos(f32 x, f32 y, f32 z) {
    Manager::s_Instance->SetListenerPos(x, y, z, -1);
}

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

/** The position of the listener. The handle is not used. */
fnd::Vec3 GetListenerPos(Handle& handle) {
    return Manager::s_Instance->GetListenerHandle(-1).Get<Listener>()->GetPos();
}

/** Puts the listener at a place and turns it to face `angle` degrees. */
void SetListener(f32 x, f32 y, f32 z, f32 angle) {
    Manager::s_Instance->SetListenerPos(x, y, z, -1);
    f32 frontX = 0.0f;
    f32 frontZ = 0.0f;
    fnd::AddPolar(1.0f, angle, &frontX, &frontZ);
    Manager::s_Instance->SetListenerFront(frontX, 0.0f, frontZ, -1);
}

/** Tells the sound library where the player is. */
void SetPlayerPos(f32 x, f32 y, f32 z) {
    Manager::s_Instance->SetListenerOffset(x, y, z);
}

/** Switches to the other of the two listeners. */
void SwitchListener() {
    Manager::s_Instance->m_ListenerIndex = Manager::s_Instance->m_ListenerIndex == 0;
}

/** A handle to the voice called `name`. */
VoiceHandle GetVoiceHandle(const char* name) {
    return Manager::s_Instance->GetVoiceHandle(name);
}

/** A handle to the mixer slot called `name`. */
SlotHandle GetSlotHandle(const char* name) {
    return Manager::s_Instance->GetSlotHandle(name);
}

namespace slot {

namespace {

/** Sets the slot's volume over `fade` milliseconds. */
inline void ApplyVolume(Slot* slot, f32 vol, f32 fade) {
    slot->SetVolume(vol, Fade(fade));
}

}  // namespace

/** Sets the volume of the slot `name` over `fade` milliseconds. */
void SetVolume(const char* name, f32 vol, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        ApplyVolume(slot.Get<Slot>(), vol, fade);
    }
}

/** Sets the second volume of the slot `name` over `fade` milliseconds. */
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

/** The volume of the slot `name`, 0 if there is no such slot. */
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

/** Turns every sound in the slot `name` down to `rate` of its volume. */
void Silent(const char* name, f32 rate, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->Silent(rate, fade);
    }
}

/** Mutes the slot `name` over `fade` milliseconds; its sounds play on unheard. */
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

/** Pauses the slot `name` over `fade` milliseconds. */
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

/** Changes the second low-pass setting of the slot `name`. No script function calls it. */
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

/** Sets the volume of every slot but the master. */
void SetVolumeAll(f32 vol, f32 fade) {
    Manager::s_Instance->SetSlotVolume(vol, fade);
}

/** Sets the second volume of every slot but the master. */
void SetVolumeExAll(f32 vol, f32 fade) {
    Manager::s_Instance->SetSlotVolumeEx(vol, fade);
}

/** Sets the third volume of every slot but the master. */
void SetVolumeExExAll(f32 vol, f32 fade) {
    Manager::s_Instance->SetSlotVolumeExEx(vol, fade);
}

/** Sets the low-pass filter of every slot but the master. */
void SetLPFAll(f32 lpf, f32 fade) {
    Manager::s_Instance->SetSlotLpf(lpf, fade);
}

/** Sets what every slot but the master sends to the first effect bus. */
void SetSendAuxAAll(f32 send, f32 fade) {
    Manager::s_Instance->SetSlotSendAuxA(send, fade);
}

}  // namespace slot

/** A handle to the actor called `name`, which is made if there is none. */
ActorHandle GetActorHandle(const char* name, s32 index) {
    return Manager::s_Instance->GetActorHandle(name, 0, index);
}

/** Lets go of an actor. It goes once its sounds have ended. */
void ReleaseActor(Handle& actor) {
    if (actor.isValid()) {
        Manager::s_Instance->ReleaseActor(actor, false);
    }
}

namespace effect {

/** Switches the effects to the set called `id`. The script functions pass `mode` 0. */
void Change(const char* id, s32 mode) {
    Manager::s_Instance->m_Effect->Change(mode, id);
}

/** Sets parameter `param` of effect bus `bus`. */
void SetParam(s32 bus, s32 param, f32 value, f32 fade) {
    Manager::s_Instance->m_Effect->SetParam(bus, param, value, fade);
}

/** Sets how much of every voice also goes to effect A (Effect::m_MasterSendAuxA). */
void SetEnvLevel(f32 level) {
    Manager::s_Instance->m_Effect->m_MasterSendAuxA = level;
}

}  // namespace effect

namespace bus {

/** Switches the effect buses to the set called `id`. The script functions pass `mode` 1. */
void Change(const char* id, s32 mode) {
    Manager::s_Instance->m_Bus->Change(mode, id);
}

}  // namespace bus

/** The value of the constant `name` of the sound data, 0 if there is none. */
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

/** Sets how the vibrations fade with the distance. */
void SetSurround(const data::SurroundData* data) {
    Manager::s_Instance->SetDummySurround(*data);
}

/** Makes the set of sound triggers called `name` in the sound data. */
Handle CreateSoundTrigger(const char* name) {
    return Manager::s_Instance->m_TriggerManager->CreateTriggerSet(name, nullptr);
}

/** Destroys a set of sound triggers. */
void DestroySoundTrigger(Handle& handle) {
    Manager::s_Instance->m_TriggerManager->DestroyTriggerSet(handle);
}

/** Passes the string `str` to the sound trigger `trigger`. */
void SoundTriggerSetString(Handle& handle, const char* str) {
    evt::TriggerSet* set = handle.Get<evt::TriggerSet>();
    if (set != nullptr) {
        set->SetString(str);
    }
}

/** Makes the set of sound actions called `name` in the sound data. */
Handle CreateSoundAction(const char* name) {
    return Manager::s_Instance->m_ActionManager->CreateActionSet(name, nullptr);
}

/** Destroys a set of sound actions. */
void DestroySoundAction(Handle& handle) {
    Manager::s_Instance->m_ActionManager->DestroyActionSet(handle);
}

/** Moves what every sound action has changed back over `fade` milliseconds. */
void StopAllSoundAction(f32 fade) {
    Manager::s_Instance->m_ActionManager->ResetParams(fade);
}

namespace evt {

/** Sets the event flag `flag_name`. */
void SetEventValue(const char* flag_name, s32 val) {
    snd::Manager::s_Instance->m_EvtManager->SetEventValue(flag_name, val);
}

/** The value of the event flag `flag_name`. */
s32 GetEventValue(const char* flag_name) {
    return snd::Manager::s_Instance->m_EvtManager->GetEventValue(flag_name);
}

/** Starts the event `event`. The handle names its script. */
EventHandle Run(const char* event) {
    return snd::Manager::s_Instance->m_EvtManager->Run(event);
}

}  // namespace evt

/** Whether the sound data has the label `label`. */
bool IsExistLabel(const char* label) {
    return Manager::s_Instance->FindData(label) != -1;
}

/** Restarts the sequence voice `label`. */
void ResetSeqVoice(const char* label) {
    Manager::s_Instance->ResetSeqVoice(label);
}

}  // namespace snd
