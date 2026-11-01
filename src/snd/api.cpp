// The sound library's API functions that forward to snd::Manager and the objects it owns.

#include "snd/data/data.h"
#include "snd/evt/evt.h"
#include "snd/manager.h"
#include "snd/slot.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {

namespace se {

VoiceHandle Play(const char* name, const char* flag_name, const Fade& fade, f32 dly, f32 vol, s32 mode, u32 flags,
                 s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, Handle(), param, Handle());
}

VoiceHandle Play(const char* name, const char* flag_name, const Handle& actor, const Fade& fade, f32 dly, f32 vol,
                 s32 mode, u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, actor, param, Handle());
}

VoiceHandle PlayPos(const char* name, const char* flag_name, f32 x, f32 y, f32 z, const Fade& fade, f32 dly,
                    f32 vol, s32 mode, u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    return Manager::s_Instance->PlayVoicePos(Handle(), x, y, z, name, flag_name, nullptr, param);
}

VoiceHandle Prepare(const char* name, const char* flag_name, const Fade& fade, f32 dly, f32 vol, s32 mode,
                    u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    param.m_Prepare = true;
    return Manager::s_Instance->PlayVoice(Handle(), name, flag_name, nullptr, Handle(), param, Handle());
}

VoiceHandle PreparePos(const char* name, const char* flag_name, f32 x, f32 y, f32 z, const Fade& fade, f32 dly,
                       f32 vol, s32 mode, u32 flags, s32 id) {
    PlayParam param(fade, dly, vol, mode, flags, id);
    param.m_Prepare = true;
    return Manager::s_Instance->PlayVoicePos(Handle(), x, y, z, name, flag_name, nullptr, param);
}

void Start(Handle& handle) {
    if (handle.isValid()) {
        handle.Get<Voice>()->Start();
    }
}

void Stop(Handle& handle, const Fade& fade) {
    if (handle.isValid()) {
        Manager::s_Instance->StopVoice(handle, fade, Handle(handle.Get<Voice>()->m_Actor.GetPtr()), false);
    }
}

void StopNoRelease(Handle& handle, const Fade& fade) {
    if (handle.isValid()) {
        Manager::s_Instance->StopVoice(handle, fade, Handle(handle.Get<Voice>()->m_Actor.GetPtr()), true);
    }
}

void Kill(Handle& handle) {
    if (handle.isValid()) {
        Manager::s_Instance->KillVoice(handle, Handle(handle.Get<Voice>()->m_Actor.GetPtr()));
    }
}

void StopAll(const Fade& fade) {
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

void Silent(Handle& handle, f32 rate, const Fade& fade) {
    if (handle.isValid()) {
        handle.Get<Voice>()->Silent(rate, fade);
    }
}

void SetVolume(Handle& handle, f32 vol, const Fade& fade) {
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

void SetPitch(Handle& handle, f32 pitch, const Fade& fade) {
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
        return handle.Get<Voice>()->GetPlayTime(false);
    }
    return 0.0f;
}

}  // namespace se

VoiceHandle GetVoiceHandle(const char* name) {
    return Manager::s_Instance->GetVoiceHandle(name);
}

SlotHandle GetSlotHandle(const char* name) {
    return Manager::s_Instance->GetSlotHandle(name);
}

namespace slot {

void SetVolume(const char* name, f32 vol, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetVolume(vol, Fade(fade));
    }
}

void SetVolumeEx(const char* name, f32 vol, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetVolumeEx(vol, fade);
    }
}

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

f32 GetVolumeEx(const char* name) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        return slot.Get<Slot>()->GetVolumeEx();
    }
    return 0.0f;
}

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

void ResumePause(const char* name, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->ResumePause(fade);
    }
}

void SetLPF(const char* name, f32 lpf, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetLpf(lpf, fade);
    }
}

void SetLPFEx(const char* name, f32 lpf, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetLpfEx(lpf, fade);
    }
}

f32 GetLPF(const char* name) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        return slot.Get<Slot>()->GetLpf();
    }
    return 0.0f;
}

void SetHPF(const char* name, f32 hpf, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetHpf(hpf, fade);
    }
}

void SetSendAuxA(const char* name, f32 send, f32 fade) {
    SlotHandle slot = Manager::s_Instance->GetSlotHandle(name);
    if (slot.isValid()) {
        slot.Get<Slot>()->SetSendAuxA(send, fade);
    }
}

}  // namespace slot

namespace effect {

void Change(const char* id, s32 mode) {
    Manager::s_Instance->m_Effect->Change(mode, id);
}

void SetParam(s32 bus, s32 param, f32 value, f32 fade) {
    Manager::s_Instance->m_Effect->SetParam(bus, param, value, fade);
}

}  // namespace effect

namespace bus {

void Change(const char* id, s32 mode) {
    Manager::s_Instance->m_Bus->Change(mode, id);
}

}  // namespace bus

f32 GetDefineFloat(const char* name) {
    const data::DefineData* data = data::GetDefineData(name);
    if (data != nullptr) {
        return data->value.f;
    }
    return 0.0f;
}

s32 GetDefineInt(const char* name) {
    const data::DefineData* data = data::GetDefineData(name);
    if (data != nullptr) {
        return static_cast<s32>(data->value.f);
    }
    return 0;
}

namespace evt {

void SetEventValue(const char* flag_name, s32 val) {
    snd::Manager::s_Instance->m_EvtManager->SetEventValue(flag_name, val);
}

s32 GetEventValue(const char* flag_name) {
    return snd::Manager::s_Instance->m_EvtManager->GetEventValue(flag_name);
}

EventHandle Run(const char* event) {
    return snd::Manager::s_Instance->m_EvtManager->Run(event);
}

}  // namespace evt

void ResetSeqVoice(const char* label) {
    Manager::s_Instance->ResetSeqVoice(label);
}

}  // namespace snd
