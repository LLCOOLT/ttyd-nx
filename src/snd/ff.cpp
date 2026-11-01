#include "snd/ff.h"

#include "snd/snd.h"

namespace snd {

namespace {

FF* s_Instance;

}  // namespace

FF::FF() : m_Active(false), m_NoCtrlBGM(false), m_MuteBGM(false), m_SilentBGM(false) {}

namespace ff {

void SetInstance(FF* ff) {
    s_Instance = ff;
}

void Create() {
    s_Instance = new FF();
}

void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

void Play(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->Play(flag_name, fade, dly, vol);
}

void PlayMuteBGM(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->PlayMuteBGM(flag_name, fade, dly, vol);
}

void PlaySilentBGM(const char* flag_name, f32 rate, f32 fade, f32 dly, f32 vol) {
    s_Instance->PlaySilentBGM(flag_name, rate, fade, dly, vol);
}

void PlayNoCtrlBGM(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->PlayNoCtrlBGM(flag_name, fade, dly, vol);
}

void Stop(f32 fade) {
    s_Instance->Stop(fade);
}

}  // namespace ff

}  // namespace snd
