#include "snd/ff.h"

#include "snd/bgm.h"
#include "snd/env.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {

namespace {

FF* s_Instance;

// The time over which Stop gives the music back what the fanfare took.
const f32 RESTORE_FADE = 1000.0f;

}  // namespace

FF::FF() : m_Active(false), m_NoCtrlBGM(false), m_MuteBGM(false), m_SilentBGM(false) {}

void FF::Stop(f32 fade) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    if (!m_NoCtrlBGM) {
        if (m_MuteBGM) {
            bgm::GetInstance()->ResumeMuteForFF(RESTORE_FADE);
        }
        if (m_SilentBGM) {
            bgm::GetInstance()->Silent(1.0f, RESTORE_FADE);
        }
        if (m_MuteBGM) {
            envbgm::GetInstance()->ResumeMute(RESTORE_FADE);
        }
        if (m_SilentBGM) {
            envbgm::GetInstance()->Silent(1.0f, RESTORE_FADE);
        }
    }
    m_Active = false;
    m_NoCtrlBGM = false;
    m_MuteBGM = false;
    m_SilentBGM = false;
}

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

bool IsActive() {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice == nullptr) {
        return false;
    }
    return voice->IsActive();
}

void SetVolume(f32 vol, f32 fade) {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->SetVolume(vol, Fade(fade));
    }
}

void SetPan(f32 pan, f32 fade) {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->SetPan(pan, fade);
    }
}

void SetSurroundPan(f32 pan, f32 fade) {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->SetSpan(pan, fade);
    }
}

void SetLPF(f32 lpf, f32 fade) {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->SetLpf(lpf, fade);
    }
}

}  // namespace ff

}  // namespace snd
