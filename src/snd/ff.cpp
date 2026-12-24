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

/** Starts the fanfare's voice. */
inline void StartVoice(FF* ff, const char* flag_name, f32 fade) {
    ff->m_Voice = se::Play(flag_name, flag_name, Fade(fade), 0.0f, 1.0f);
    if (Voice* played = ff->m_Voice.Get<Voice>()) {
        played->SetFlags(VOICE_FLAG_FANFARE);
        ff->OnPlay(played, flag_name);
    }
}

}  // namespace

/** No fanfare yet. */
FF::FF() : m_Active(false), m_NoCtrlBGM(false), m_MuteBGM(false), m_SilentBGM(false) {}

/** Stops the fanfare and restores the music at once. */
FF::~FF() {
    Stop(0.0f);
}

/** Stops the fanfare and restores the music. */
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

/** Called once a frame: restores the music once the fanfare has ended. */
void FF::Update() {
    CheckStop();
}

/** Once the fanfare has ended, brings the music back the way it was held down. */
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

/** Plays the fanfare `flag_name`; the music fades down to a fifth of its volume meanwhile. */
void FF::Play(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    bgm::GetInstance()->Silent(SILENT_RATE, SILENT_FADE);
    bgm::GetInstance()->SetVolumeTimer(SILENT_RATE, SILENT_FADE);
    envbgm::GetInstance()->Silent(SILENT_RATE, SILENT_FADE);
    StartVoice(this, flag_name, fade);
    m_Active = true;
    m_NoCtrlBGM = false;
    m_MuteBGM = false;
    m_SilentBGM = true;
}

/** Plays a fanfare with the music muted. */
void FF::PlayMuteBGM(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    bgm::GetInstance()->MuteForFF(SILENT_FADE);
    envbgm::GetInstance()->Mute(SILENT_FADE);
    StartVoice(this, flag_name, fade);
    m_Active = true;
    m_NoCtrlBGM = false;
    m_MuteBGM = true;
    m_SilentBGM = false;
}

/** Plays a fanfare with the music lowered to `rate`. */
void FF::PlaySilentBGM(const char* flag_name, f32 rate, f32 fade, f32 dly, f32 vol) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    bgm::GetInstance()->Silent(rate, SILENT_FADE);
    envbgm::GetInstance()->Silent(rate, SILENT_FADE);
    StartVoice(this, flag_name, fade);
    m_Active = true;
    m_NoCtrlBGM = false;
    m_MuteBGM = false;
    m_SilentBGM = true;
}

/** Plays a fanfare and leaves the music alone. */
void FF::PlayNoCtrlBGM(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    Voice* voice = m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->Stop(Fade(fade), false);
    }
    StartVoice(this, flag_name, fade);
    m_Active = true;
    m_NoCtrlBGM = true;
    m_MuteBGM = false;
    m_SilentBGM = false;
}

/**
 * Called with the new voice of a fanfare that started; does nothing here, snd::CustomFF
 * overrides it.
 */
void FF::OnPlay(Voice* voice, const char* flag_name) {}

/** Nothing plays yet; Initialize makes the players. */
Game::Game()
    : m_BGM(nullptr), m_EnvBGM(nullptr), m_Wind(nullptr), m_FF(nullptr), m_Env(nullptr), m_GroupCtrl(nullptr),
      reserved_38(nullptr), reserved_40(nullptr), m_Initialized(false), m_FinalMix(), m_FinalMixFilter(),
      m_MuteBGM(false), m_MuteAmb(false), m_MuteSE(false), m_LowerBGM(false), m_FinalMixEnabled(false),
      m_Headphone(false), m_PitchCtrlBGM(false), m_PitchCtrlFF(false), m_PitchCtrlSE(false),
      m_ContentArchive(true), m_Effect(nullptr), reserved_88(nullptr), m_AuxBus(nullptr), m_Surround(nullptr),
      m_VibrationSurround(nullptr), m_Group(nullptr), m_FinalMixData(nullptr), m_PrevEffect(nullptr),
      m_PrevAuxBus(nullptr), m_PrevSurround(nullptr), m_PrevVibrationSurround(nullptr),
      m_PrevFinalMixData(nullptr), m_Events(), m_Triggers(), m_ActionSets(), m_CheckStopBGM(true),
      m_OutputChannels(2), m_AudioDeviceEvent(), m_ListenerPos(), m_ListenerDir(0.0f), m_JumpDist(80.0f),
      m_JumpFadeIn(500.0f), m_JumpVolume(0.1f), m_Jumping(false), m_CutScene(false),
      m_DisableCutSceneChangeVolCtrl(false), m_SkipStart(0), m_SkipPause(0), m_SkipResume(0),
      m_MasterVolume(1.0f) {}

namespace ff {

/** Puts `ff` in the place of the library's fanfare player. */
void SetInstance(FF* ff) {
    s_Instance = ff;
}

/** Makes the library's fanfare player. */
FF* Create() {
    s_Instance = new FF();
    return s_Instance;
}

/** Deletes the library's fanfare object. */
void Destroy() {
    delete s_Instance;
    s_Instance = nullptr;
}

/** Plays the fanfare `flag_name`; the music fades down to a fifth of its volume meanwhile. */
void Play(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->Play(flag_name, fade, dly, vol);
}

/** Plays the fanfare `flag_name` and mutes the music and the environment music meanwhile. */
void PlayMuteBGM(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->PlayMuteBGM(flag_name, fade, dly, vol);
}

/** Plays the fanfare `flag_name` and turns the music down to `rate` meanwhile. */
void PlaySilentBGM(const char* flag_name, f32 rate, f32 fade, f32 dly, f32 vol) {
    s_Instance->PlaySilentBGM(flag_name, rate, fade, dly, vol);
}

/** Plays the fanfare `flag_name` and leaves the music alone. */
void PlayNoCtrlBGM(const char* flag_name, f32 fade, f32 dly, f32 vol) {
    s_Instance->PlayNoCtrlBGM(flag_name, fade, dly, vol);
}

/** Stops the fanfare over `fade` milliseconds and gives the music back. */
void Stop(f32 fade) {
    s_Instance->Stop(fade);
}

/** Whether a fanfare plays. */
bool IsActive() {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice == nullptr) {
        return false;
    }
    return voice->IsActive();
}

/** Sets the volume of the fanfare. */
void SetVolume(f32 vol, f32 fade) {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->SetVolume(vol, Fade(fade));
    }
}

/** Moves the fanfare between left and right. */
void SetPan(f32 pan, f32 fade) {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->SetPan(pan, fade);
    }
}

/** Moves the fanfare between front and rear. */
void SetSurroundPan(f32 pan, f32 fade) {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->SetSpan(pan, fade);
    }
}

/** Sets the fanfare's low-pass filter. */
void SetLPF(f32 lpf, f32 fade) {
    Voice* voice = s_Instance->m_Voice.Get<Voice>();
    if (voice != nullptr && voice->IsActive()) {
        voice->SetLpf(lpf, fade);
    }
}

}  // namespace ff

}  // namespace snd
