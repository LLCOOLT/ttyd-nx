#include "snd/env.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<EnvBGM::Group, 0>;
template class FastAlloc<EnvBGM::Element, 0>;
template class FastAlloc<EnvBGM::Pos, 0>;

}  // namespace fnd
}  // namespace snd

#include "snd/snd.h"

namespace snd {

namespace {

EnvBGM* s_Instance;

}  // namespace

namespace envbgm {

EnvBGM* Create() {
    EnvBGM* envBGM = new EnvBGM();
    s_Instance = envBGM;
    return envBGM;
}

void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

EnvBGM* GetInstance() {
    return s_Instance;
}

void Play(const char* flag_name) {
    EnvBGM* envBGM = s_Instance;
    if (const data::EnvBGMData* data = data::GetEnvBGMData(flag_name)) {
        envBGM->Play(data);
    }
}

void Change(const char* flag_name) {
    EnvBGM* envBGM = s_Instance;
    if (const data::EnvBGMData* data = data::GetEnvBGMData(flag_name)) {
        envBGM->Change(data);
    }
}

void Resume() {
    EnvBGM* envBGM = s_Instance;
    if (envBGM->m_Last != nullptr) {
        envBGM->Play(envBGM->m_Last);
    }
}

void Pause(f32 fade) {
    s_Instance->Pause(fade);
}

void ResumePause(f32 fade) {
    s_Instance->ResumePause(fade);
}

void Mute(f32 fade) {
    s_Instance->Mute(fade);
}

void ResumeMute(f32 fade) {
    s_Instance->ResumeMute(fade);
}

void SetVolume(f32 vol, f32 fade) {
    s_Instance->SetVolume(vol, fade);
}

void PlayElement(const char* name, f32 fade) {
    s_Instance->PlayElement(name, fade);
}

void StopElement(const char* name, f32 fade) {
    s_Instance->StopElement(name, fade);
}

void SetVolumeElement(const char* name, f32 vol, f32 fade) {
    s_Instance->SetVolumeElement(name, vol, fade);
}

void SetLPFElement(const char* name, f32 lpf, f32 fade) {
    s_Instance->SetLPFElement(name, lpf, fade);
}

}  // namespace envbgm

}  // namespace snd
