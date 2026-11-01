// The sound library's API functions that forward to snd::Manager and the objects it owns.

#include "snd/data/data.h"
#include "snd/evt/evt.h"
#include "snd/manager.h"
#include "snd/snd.h"

namespace snd {

namespace se {

void KillAll() {
    Manager::s_Instance->KillAllSE();
}

}  // namespace se

VoiceHandle GetVoiceHandle(const char* name) {
    return Manager::s_Instance->GetVoiceHandle(name);
}

SlotHandle GetSlotHandle(const char* name) {
    return Manager::s_Instance->GetSlotHandle(name);
}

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
