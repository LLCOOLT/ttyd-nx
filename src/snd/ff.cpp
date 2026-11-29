#include "snd/ff.h"

#include "snd/bgm.h"
#include "snd/env.h"
#include "snd/gogo_s.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {

namespace {

FF* s_Instance;

// The time over which Stop gives the music back what the fanfare took.
const f32 RESTORE_FADE = 1000.0f;
// What the Play functions take the music down to, and over how long.
const f32 SILENT_RATE = 0.2f;
const f32 SILENT_FADE = 100.0f;
// The voice flag the fanfare's voice gets.
const u32 FF_VOICE_FLAG = 0x20;

}  // namespace

FF::FF() : m_Active(false), m_NoCtrlBGM(false), m_MuteBGM(false), m_SilentBGM(false) {}

// 0x71000850b4
FF::~FF() {
    Stop(0.0f);
}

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

// 0x7100085294
void FF::Update() {
    CheckStop();
}

// 0x7100085298
void FF::CheckStop() {
    Voice* voice = m_Voice.Get<Voice>();
    if (!m_Active || (voice != nullptr && voice->IsActive())) {
        return;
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
            if (m_SilentBGM) {
                bgm::GetInstance()->SetVolumeTimer(1.0f, RESTORE_FADE);
            }
        }
    }
    m_Active = false;
    m_NoCtrlBGM = false;
    m_MuteBGM = false;
    m_SilentBGM = false;
}

// 0x7100085378
void FF::Play(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    bgm::GetInstance()->Silent(SILENT_RATE, SILENT_FADE);
    bgm::GetInstance()->SetVolumeTimer(SILENT_RATE, SILENT_FADE);
    envbgm::GetInstance()->Silent(SILENT_RATE, SILENT_FADE);
    m_Voice = se::Play(flag_name, flag_name, Fade(fade), 0.0f, 1.0f);
    if (Voice* played = m_Voice.Get<Voice>()) {
        played->SetFlags(FF_VOICE_FLAG);
        OnPlay(played, flag_name);
    }
    m_Active = true;
    m_NoCtrlBGM = false;
    m_MuteBGM = false;
    m_SilentBGM = true;
}

// 0x7100085500
void FF::PlayMuteBGM(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    bgm::GetInstance()->MuteForFF(SILENT_FADE);
    envbgm::GetInstance()->Mute(SILENT_FADE);
    m_Voice = se::Play(flag_name, flag_name, Fade(fade), 0.0f, 1.0f);
    if (Voice* played = m_Voice.Get<Voice>()) {
        played->SetFlags(FF_VOICE_FLAG);
        OnPlay(played, flag_name);
    }
    m_Active = true;
    m_NoCtrlBGM = false;
    m_MuteBGM = true;
    m_SilentBGM = false;
}

// 0x7100085658
void FF::PlaySilentBGM(const char* flag_name, f32 rate, f32 fade, f32 dly, f32 vol) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    bgm::GetInstance()->Silent(rate, SILENT_FADE);
    envbgm::GetInstance()->Silent(rate, SILENT_FADE);
    m_Voice = se::Play(flag_name, flag_name, Fade(fade), 0.0f, 1.0f);
    if (Voice* played = m_Voice.Get<Voice>()) {
        played->SetFlags(FF_VOICE_FLAG);
        OnPlay(played, flag_name);
    }
    m_Active = true;
    m_NoCtrlBGM = false;
    m_MuteBGM = false;
    m_SilentBGM = true;
}

// 0x71000857c8
void FF::PlayNoCtrlBGM(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    m_Voice = se::Play(flag_name, flag_name, Fade(fade), 0.0f, 1.0f);
    if (Voice* played = m_Voice.Get<Voice>()) {
        played->SetFlags(FF_VOICE_FLAG);
        OnPlay(played, flag_name);
    }
    m_Active = true;
    m_NoCtrlBGM = true;
    m_MuteBGM = false;
    m_SilentBGM = false;
}

// 0x7100085bb0
void FF::OnPlay(Voice* voice, const char* flag_name) {}

// 0x7100085bb4
// TODO: it also clears the words at 0x38, 0x40, 0x88, 0xb0 and 0xd8 and the handle at 0x60, and
// sets the byte at 0x79 (true) and the word at 0x1a4 (2); those members are not declared yet
// (include/snd/game.h keeps them as padding).
Game::Game()
    : m_BGM(nullptr), m_EnvBGM(nullptr), m_Wind(nullptr), m_FF(nullptr), m_Env(nullptr), m_GroupCtrl(nullptr),
      m_Initialized(false), m_FinalMix(), m_MuteBGM(false), m_MuteAmb(false), m_MuteSE(false), m_LowerBGM(false),
      m_FinalMixEnabled(false), m_Headphone(false), m_PitchCtrlBGM(false), m_PitchCtrlFF(false),
      m_PitchCtrlSE(false), m_Effect(nullptr), m_AuxBus(nullptr), m_Surround(nullptr), m_VibrationSurround(nullptr),
      m_Group(nullptr), m_PrevEffect(nullptr), m_PrevAuxBus(nullptr), m_PrevSurround(nullptr),
      m_PrevVibrationSurround(nullptr), m_Events(), m_Triggers(), m_ActionSets(), m_CheckStopBGM(true),
      m_AudioDeviceEvent(), m_ListenerPos(), m_ListenerDir(0.0f), m_JumpDist(80.0f), m_JumpFadeIn(500.0f),
      m_JumpVolume(0.1f), m_Jumping(false), m_CutScene(false), m_DisableCutSceneChangeVolCtrl(false),
      m_SkipStart(0), m_SkipPause(0), m_SkipResume(0), m_MasterVolume(1.0f) {}

namespace ff {

void SetInstance(FF* ff) {
    s_Instance = ff;
}

// 0x7100085224
FF* Create() {
    s_Instance = new FF();
    return s_Instance;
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
