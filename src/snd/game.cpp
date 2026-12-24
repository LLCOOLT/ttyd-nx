#include "snd/game.h"

#include <cmath>
#include <cstring>

#include "nn/audio/audio_Device.h"
#include "nn/os/os_Thread.h"
#include "snd/bgm.h"
#include "snd/data/data.h"
#include "snd/env.h"
#include "snd/evt/evt.h"
#include "snd/fade.h"
#include "snd/ff.h"
#include "snd/file_stream_manager.h"
#include "snd/fx/fx_base.h"
#include "snd/fx/final_mix_data.h"
// FAKE: hides FxFinalMix in this file only, so that its type identity is reached directly here and through a pointer
// elsewhere, as in the original.
#pragma GCC visibility push(hidden)
#include "snd/fx/fx_final_mix.h"
#pragma GCC visibility pop
#include "snd/group_ctrl.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/seq_voice.h"
#include "snd/slot.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "snd/vib_voice.h"
#include "snd/target/base.h"
#include "snd/voice.h"
#include "snd/evt/trigger.h"

namespace snd {

Game* Game::s_Instance;

namespace {

// The volume of the music master slot while the music is lowered.
const f32 LOWER_BGM_VOLUME = 0.3f;
// The fade of the volumes of the music a disposition plays, and of the slots when the field's
// set-up is left.
const f32 DISPOS_BGM_FADE = 500.0f;
const f32 RESET_FIELD_FADE = 500.0f;
// The listener jumps that duck the ambience are shorter than this; the ambience goes down over
// JUMP_FADE_OUT milliseconds.
const f32 JUMP_DIST_MAX = 1000.0f;
const f32 JUMP_FADE_OUT = 100.0f;
// The group loads are polled every frame, and given 20 ms to start when everything stops.
const s64 LOAD_POLL_MSEC = 16;
const s64 RESET_WAIT_MSEC = 20;
// The group control the field's dispositions are loaded under.
const char* const FIELD_CTRL = "field";

/** Waits until the group that `game` loads is there. */
void WaitGroupLoaded(const Game* game) {
    while (!game->m_GroupCtrl->IsLoaded()) {
        nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(LOAD_POLL_MSEC));
    }
}

/** Calls `func` for every voice of every slot, the slots' three voice lists in turn. */
template <typename Func>
void ForEachVoice(Func func) {
    for (Slot* slot = Manager::s_Instance->m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        for (Voice* voice = slot->m_Voices.Front(); voice != nullptr; voice = voice->m_SlotNode.next) {
            func(voice);
        }
        for (SeqVoice* voice = slot->m_SeqVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
            func(voice);
        }
        for (VibVoice* voice = slot->m_VibVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
            func(voice);
        }
    }
}

/** Stops every voice of every slot that `pred` accepts, list by list. */
template <typename Pred>
void StopVoicesIf(f32 fade, bool force, Pred pred) {
    for (Slot* slot = Manager::s_Instance->m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        for (Voice* voice = slot->m_Voices.Front(); voice != nullptr; voice = voice->m_SlotNode.next) {
            if (pred(voice)) {
                voice->Stop(Fade(fade), force);
            }
        }
        for (SeqVoice* voice = slot->m_SeqVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
            if (pred(voice)) {
                voice->Stop(Fade(fade), force);
            }
        }
        for (VibVoice* voice = slot->m_VibVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
            if (pred(voice)) {
                voice->Stop(Fade(fade), force);
            }
        }
    }
}

/** The listener the game moves. */
Listener* GetListener() {
    return Manager::s_Instance->GetListenerHandle().Get<Listener>();
}

}  // namespace

/** Stops everything and destroys the players. */
Game::~Game() {
    Finalize();
}

/** Points s_Instance at `game`; GogoS's constructor passes itself, its destructor null. */
void Game::SetInstance(Game* game) {
    s_Instance = game;
}

/**
 * Makes the players of music, fanfares and environment sounds and starts to watch the output
 * device, once.
 */
void Game::Initialize() {
    if (m_Initialized) {
        return;
    }
    m_BGM = bgm::Create();
    m_EnvBGM = envbgm::Create();
    m_Wind = wind::Create();
    m_FF = ff::Create();
    m_Env = env::Create();
    m_GroupCtrl = GroupCtrl::Create();
    nn::audio::AcquireAudioDeviceNotificationForOutput(&m_AudioDeviceEvent);
    m_Initialized = true;
}

/** Stops everything and destroys the players. */
void Game::Finalize() {
    if (m_Initialized) {
        Reset();
        env::Destroy();
        m_Env = nullptr;
        ff::Destroy();
        m_FF = nullptr;
        envbgm::Destroy();
        m_EnvBGM = nullptr;
        wind::Destroy();
        m_Wind = nullptr;
        bgm::Destroy();
        m_BGM = nullptr;
        GroupCtrl::Destroy();
        m_GroupCtrl = nullptr;
        m_Initialized = false;
    }
}

/** Stops everything, waits for the group loads and switches the effects and buses to "None". */
void Game::Reset() {
    if (m_Initialized) {
        Manager::s_Instance->KillAllSE();
        StopAll(0.0f);
        Manager::s_Instance->Update();
        Update();
        nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(RESET_WAIT_MSEC));
        WaitGroupLoaded(this);
        Manager::s_Instance->m_Effect->Change(0, "None");
        Manager::s_Instance->m_Bus->Change(1, "None");
        m_Effect = data::GetEffectData("None");
        m_AuxBus = data::GetAuxBusData("None");
        m_Surround = nullptr;
        m_VibrationSurround = nullptr;
        m_Group = nullptr;
    }
}

/** The work of a frame: the output device, the master volume, the players and the master slots. */
void Game::Update() {
    if (!m_Initialized) {
        return;
    }
    if (m_AudioDeviceEvent.TryWait()) {
        nn::audio::AudioDeviceName name;
        nn::audio::GetActiveAudioDeviceName(&name);
        m_Headphone = std::strcmp(name.name, "AudioStereoJackOutput") == 0;
    }
    if (Manager::s_Instance->GetMasterVolume() != m_MasterVolume) {
        Manager::s_Instance->SetMasterVolume(m_MasterVolume);
    }
    m_FF->Update();
    m_BGM->Update();
    m_GroupCtrl->Initialize();  // empty; the game calls it every frame
    UpdateMasterSlots();
    if (m_FinalMix.DynamicCast<fx::FxFinalMix>() == nullptr) {
        return;
    }
    if (m_FinalMixEnabled) {
        if (!m_Headphone) {
            m_FinalMix.DynamicCast<fx::FxFinalMix>()->Start();
        } else {
            m_FinalMix.DynamicCast<fx::FxFinalMix>()->Stop();
        }
    } else {
        m_FinalMix.DynamicCast<fx::FxFinalMix>()->Stop();
    }
}

/** The volumes and pitches of the master slots. */
void Game::UpdateMasterSlots() {
    Slot* bgm = Manager::s_Instance->GetSlotHandle(GetBGMSlotName()).Get<Slot>();
    Slot* se = Manager::s_Instance->GetSlotHandle(GetSESlotName()).Get<Slot>();
    Slot* amb = Manager::s_Instance->GetSlotHandle(GetAmbSlotName()).Get<Slot>();
    Slot* ff = Manager::s_Instance->GetSlotHandle(GetFFSlotName()).Get<Slot>();

    if (bgm != nullptr) {
        if (m_MuteBGM) {
            bgm->SetVolumeExEx(0.0f, 0.0f);
        } else if (m_LowerBGM) {
            bgm->SetVolumeExEx(LOWER_BGM_VOLUME, 0.0f);
        } else {
            bgm->SetVolumeExEx(1.0f, 0.0f);
        }
    }
    if (amb != nullptr) {
        if (m_MuteAmb) {
            amb->SetVolumeExEx(0.0f, 0.0f);
        } else {
            amb->SetVolumeExEx(1.0f, 0.0f);
        }
    }
    if (se != nullptr) {
        if (m_MuteSE) {
            se->SetVolumeExEx(0.0f, 0.0f);
        } else {
            se->SetVolumeExEx(1.0f, 0.0f);
        }
    }
    if (ff != nullptr) {
        if (m_MuteSE) {
            ff->SetVolumeExEx(0.0f, 0.0f);
        } else {
            ff->SetVolumeExEx(1.0f, 0.0f);
        }
    }

    // The answer is always 1 (ProxySnd::GetPlaySpeed), so the pitch never follows the game's speed.
    f32 speed = g_Proxy->GetPlaySpeed();
    if (speed < 1.0f) {
        f32 pitch = -log2f(1.0f / speed);
        if (bgm != nullptr && m_PitchCtrlBGM) {
            bgm->SetPitch(pitch, Fade(0.0f));
        }
        if (ff != nullptr && m_PitchCtrlFF) {
            ff->SetPitch(pitch, Fade(0.0f));
        }
        if (se != nullptr && m_PitchCtrlSE) {
            se->SetPitch(pitch, Fade(0.0f));
        }
    } else if (speed > 1.0f) {
        f32 pitch = speed - 1.0f;
        if (bgm != nullptr && m_PitchCtrlBGM) {
            bgm->SetPitch(pitch, Fade(0.0f));
        }
        if (ff != nullptr && m_PitchCtrlFF) {
            ff->SetPitch(pitch, Fade(0.0f));
        }
        if (se != nullptr && m_PitchCtrlSE) {
            se->SetPitch(pitch, Fade(0.0f));
        }
    } else {
        if (bgm != nullptr) {
            bgm->SetPitch(0.0f, Fade(0.0f));
        }
        if (ff != nullptr) {
            ff->SetPitch(0.0f, Fade(0.0f));
        }
        if (se != nullptr) {
            se->SetPitch(0.0f, Fade(0.0f));
        }
    }
}

/** Updates the environment music, the environment sounds and the wind. */
void Game::UpdateEnv() {
    if (m_Initialized) {
        m_EnvBGM->Update();
        m_Env->Update();
        m_Wind->Update();
    }
}

/**
 * Stops the music over `fade` milliseconds when the field is left, unless DisableCheckStopBGM
 * keeps it.
 */
void Game::ExitField(f32 fade) {
    if (m_BGM->IsActiveTimer()) {
        m_BGM->StopTimer(500.0f);
    }
    if (m_CheckStopBGM) {
        m_BGM->Clear(fade);
    }
}

/**
 * Ends the field's sounds but its music over `fade` milliseconds. Sound effects whose data keeps
 * them play on.
 */
void Game::ExitFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    m_Env->Stop(fade, false);
    m_EnvBGM->Stop(fade, true);
    m_Wind->Stop(fade);
    m_FF->Stop(fade);
    Manager::s_Instance->m_Effect->SetParamAll(effect::PARAM_RETURN_GAIN, 0.0f, fade);
    StopVoicesIf(fade, true, [](Voice* voice) {
        return !voice->IsFlags(VOICE_FLAG_MUSIC) && !voice->IsOption(data::VoiceBuffer::OPTION_KEEP_ON_EXIT);
    });
    for (SoundSignal* signal = Manager::s_Instance->m_PlayingSignals.Front(); signal != nullptr;
         signal = signal->m_Node.next) {
        SoundSignal::KeepAlive(signal);
    }
}

/** Kills the field's sounds and stops the battle's. */
void Game::KillFieldSounds() {
    if (!m_Initialized) {
        return;
    }
    m_Env->Kill(false);
    m_EnvBGM->Kill();
    m_Wind->Stop(0.0f);
    m_FF->Stop(0.0f);
    ForEachVoice([](Voice* voice) {
        if (!voice->IsFlags(VOICE_FLAG_MUSIC) && !voice->IsOption(data::VoiceBuffer::OPTION_KEEP_ON_EXIT)) {
            voice->Kill();
        }
    });
}

/** Stops every sound of the battle. */
void Game::StopAllBattleSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) { return voice->IsFlags(VOICE_FLAG_BATTLE); });
}

/** Stops every player and every voice over `fade`. */
void Game::StopAll(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    m_Env->Stop(fade, false);
    m_EnvBGM->Stop(fade, false);
    m_Wind->Stop(fade);
    m_FF->Stop(fade);
    m_BGM->Clear(fade);
    StopVoicesIf(fade, false, [](Voice*) { return true; });
}

/** Pauses the field's sound effects while a battle runs. */
void Game::PauseFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    ForEachVoice([fade](Voice* voice) {
        if (!voice->IsFlags(VOICE_FLAG_MUSIC) && !voice->IsFlags(VOICE_FLAG_BATTLE)) {
            voice->Pause(fade, false);
        }
    });
}

/** Stops the field's sound effects that are not paused. */
void Game::StopFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) {
        return !voice->IsFlags(VOICE_FLAG_MUSIC) && !voice->IsFlags(VOICE_FLAG_BATTLE) && !voice->IsPaused();
    });
}

/** Stops the battle's sound effects that are not paused. */
void Game::StopBattleSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) {
        return !voice->IsFlags(VOICE_FLAG_MUSIC) && voice->IsFlags(VOICE_FLAG_BATTLE) && !voice->IsPaused();
    });
}

/** Lets the field's sound effects go on after a battle. */
void Game::ResumeFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    ForEachVoice([fade](Voice* voice) {
        if (!voice->IsFlags(VOICE_FLAG_MUSIC) && !voice->IsFlags(VOICE_FLAG_BATTLE)) {
            voice->ResumePause(fade);
        }
    });
}

/** Leaves the field's set-up: its sounds, its groups, its events and the slot volumes. */
void Game::ResetField() {
    if (!m_Initialized) {
        return;
    }
    KillFieldSounds();
    m_GroupCtrl->Pop(FIELD_CTRL);
    m_Env->RemoveAllGroups();
    m_EnvBGM->RemoveAllGroups();
    m_Wind->RemoveAllGroups();
    for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
        if (m_Events[i].isValid()) {
            Manager::GetInstance()->m_EvtManager->DestroyEvent(m_Events[i]);
            m_Events[i].clear();
        }
    }
    for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
        if (m_Triggers[i].isValid()) {
            Manager::GetInstance()->m_TriggerManager->DestroyTriggerSet(m_Triggers[i]);
            m_Triggers[i].clear();
        }
    }
    for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
        if (m_ActionSets[i].isValid()) {
            Manager::GetInstance()->m_ActionManager->DestroyActionSet(m_ActionSets[i]);
            m_ActionSets[i].clear();
        }
    }

    Manager* manager = Manager::s_Instance;
    manager->m_Effect->m_MasterSendAuxA = 0.0f;
    manager->m_Effect->ResetParams();
    m_Effect = nullptr;
    m_CheckStopBGM = true;
    m_AuxBus = nullptr;
    m_Surround = nullptr;
    m_VibrationSurround = nullptr;
    m_Group = nullptr;
    m_PrevEffect = nullptr;
    m_PrevAuxBus = nullptr;
    m_PrevSurround = nullptr;
    m_PrevVibrationSurround = nullptr;
    SwitchListener();
    Manager::s_Instance->m_FileStreamManager->CacheUnloadFieldFull();
    slot::SetVolumeAll(1.0f, RESET_FIELD_FADE);
    slot::SetVolumeExAll(1.0f, RESET_FIELD_FADE);
    slot::SetVolumeExExAll(1.0f, RESET_FIELD_FADE);
    slot::SetLPFAll(0.0f, RESET_FIELD_FADE);
    slot::SetSendAuxAAll(0.0f, RESET_FIELD_FADE);
    StopAllSoundAction(RESET_FIELD_FADE);
    UpdateMasterSlots();
}

/**
 * Makes the final mix, sets how sounds and vibrations fade with the distance and switches the
 * effects off.
 */
void Game::Setup() {
    if (Manager::s_Instance->IsDisabled()) {
        return;
    }
    m_FinalMix = Manager::s_Instance->CreateFinalMixFx("FxFinalMix", 6, 6, false);
    m_FinalMix.DynamicCast<fx::FxFinalMix>()->SetData("Common");
    GetListener()->SetSurround("DEFAULT_FIELD");
    m_Surround = data::GetSurroundData("DEFAULT_FIELD");
    SetSurround(data::GetSurroundData("VIBRATION_FIELD"));
    m_VibrationSurround = data::GetSurroundData("VIBRATION_FIELD");
    SetupEffect("None");
}

/** Switches the effects to the set called `id`, and remembers the one before. */
void Game::SetupEffect(const char* id) {
    WaitGroupLoaded(this);
    if (m_Effect != nullptr && std::strcmp(m_Effect->name, id) == 0) {
        return;
    }
    m_PrevEffect = m_Effect;
    m_Effect = data::GetEffectData(id);
    Manager::s_Instance->m_Effect->SetData(0, m_Effect);
}

/** Sets the distance settings for the sounds and for the vibrations, and remembers those before. */
void Game::ChangeSurround(const char* surround, const char* vibration) {
    m_PrevSurround = m_Surround;
    m_PrevVibrationSurround = m_VibrationSurround;
    m_Surround = data::GetSurroundData(surround);
    if (m_Surround != nullptr) {
        GetListener()->SetSurround(m_Surround);
    }
    m_VibrationSurround = data::GetSurroundData(vibration);
    if (m_VibrationSurround != nullptr) {
        SetSurround(m_VibrationSurround);
    }
}

/**
 * Moves the listener to a place and turns it to `dir` degrees. When it jumps in a cut scene, the
 * environment sounds go down for a moment first.
 */
void Game::SetListener(f32 x, f32 y, f32 z, f32 dir) {
    if (!m_CutScene || m_DisableCutSceneChangeVolCtrl) {
        SetListenerPos(x, y, z);
        SetListenerAngle(dir);
        return;
    }
    SlotHandle handle = Manager::s_Instance->GetSlotHandle(GetAmbSlotName());
    Slot* amb = handle.Get<Slot>();
    if (amb == nullptr) {
        m_ListenerPos.x = x;
        m_ListenerPos.y = y;
        m_ListenerPos.z = z;
        m_ListenerDir = dir;
    } else {
        if (m_Jumping) {
            if (amb->GetVolumeEx() <= m_JumpVolume) {
                amb->SetVolumeEx(m_JumpVolume, 0.0f);
                amb->SetVolumeEx(1.0f, m_JumpFadeIn);
                m_Jumping = false;
                m_ListenerPos.x = x;
                m_ListenerPos.y = y;
                m_ListenerPos.z = z;
                m_ListenerDir = dir;
            }
        }
        if (!m_Jumping) {
            f32 dist = fnd::Distance(x, y, z, m_ListenerPos.x, m_ListenerPos.y, m_ListenerPos.z);
            // Kept (possibly original): branch hint.
            if (dist < JUMP_DIST_MAX && __builtin_expect(dist >= m_JumpDist, 1)) {
                amb->SetVolumeEx(m_JumpVolume, JUMP_FADE_OUT);
                m_Jumping = true;
            } else {
                m_ListenerPos.x = x;
                m_ListenerPos.y = y;
                m_ListenerPos.z = z;
                m_ListenerDir = dir;
            }
        }
    }
    SetListenerPos(m_ListenerPos.x, m_ListenerPos.y, m_ListenerPos.z);
    SetListenerAngle(m_ListenerDir);
}

/** Moves the point that the left and right of sounds is measured from. */
void Game::SetSurroundCenter(f32 x, f32 y, f32 z, f32 dir) {
    snd::SetSurroundCenter(x, y, z, 360.0f - dir);
}

/** Plays the music of the room `name`. */
void Game::PlayBGM(const char* name, f32 fade) {
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos == nullptr || dispos->bgm[0] == nullptr) {
        return;
    }
    if (dispos->bgm[1] == nullptr) {
        if (m_BGM->Play(dispos->bgm[0], fade, 0.0f, 1.0f, 0)) {
            m_BGM->SetVolume(0, dispos->bgmVolume[0], DISPOS_BGM_FADE);
        } else {
            m_BGM->SetVolume(0, dispos->bgmVolume[0], 0.0f);
        }
        return;
    }
    bgm::NameList list;
    s32 i = 0;
    do {
        list.Add(dispos->bgm[i]);
        i++;
    } while (i < data::DisposData::BGM_COUNT && dispos->bgm[i] != nullptr);
    if (m_BGM->Play(list, fade, 0.0f, 1.0f, 0, 0)) {
        s32 ch = 0;
        do {
            m_BGM->SetVolume(ch, dispos->bgmVolume[ch], DISPOS_BGM_FADE);
            ch++;
        } while (ch < data::DisposData::BGM_COUNT && dispos->bgm[ch] != nullptr);
    } else {
        s32 ch = 0;
        do {
            m_BGM->SetVolume(ch, dispos->bgmVolume[ch], 0.0f);
            ch++;
        } while (ch < data::DisposData::BGM_COUNT && dispos->bgm[ch] != nullptr);
    }
}

/** Goes back to the effect set before the current one. */
void Game::RestoreEffect() {
    if (m_PrevEffect != nullptr) {
        SetupEffect(m_PrevEffect->name);
        return;
    }
    SetupEffect("None");
}

/** Sets the effect bus up as the room `name` asks for. */
void Game::SetupAuxBus(const char* name) {
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos != nullptr && dispos->effect != nullptr) {
        if (m_AuxBus != nullptr && std::strcmp(m_AuxBus->name, dispos->effect) == 0) {
            return;
        }
        m_AuxBus = data::GetAuxBusData(dispos->effect);
        if (m_AuxBus != nullptr) {
            SetupEffect(dispos->effect);
            return;
        }
        if (Manager::s_Instance->IsDisabled()) {
            return;
        }
        WaitGroupLoaded(this);
        m_PrevAuxBus = m_AuxBus;
        m_AuxBus = data::GetAuxBusData("None");
        Manager::s_Instance->m_Bus->Change(1, m_AuxBus);
    } else {
        if (Manager::s_Instance->IsDisabled()) {
            return;
        }
        WaitGroupLoaded(this);
        m_PrevAuxBus = m_AuxBus;
        m_AuxBus = data::GetAuxBusData("None");
        Manager::s_Instance->m_Bus->Change(1, m_AuxBus);
    }
}

/** Sets how the sounds and the vibrations of the room `name` fade with the distance. */
void Game::SetupSurround(const char* name) {
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos != nullptr) {
        if (dispos->surround != nullptr) {
            m_Surround = data::GetSurroundData(dispos->surround);
            if (m_Surround != nullptr) {
                GetListener()->SetSurround(m_Surround);
            }
        }
        if (m_Surround == nullptr) {
            m_Surround = data::GetSurroundData("DEFAULT_FIELD");
            if (m_Surround != nullptr) {
                GetListener()->SetSurround(m_Surround);
            }
        }
        if (dispos->vibrationSurround != nullptr) {
            m_VibrationSurround = data::GetSurroundData(dispos->vibrationSurround);
            if (m_VibrationSurround != nullptr) {
                SetSurround(m_VibrationSurround);
            }
        }
        if (m_VibrationSurround != nullptr) {
            return;
        }
    } else {
        m_Surround = data::GetSurroundData("DEFAULT_FIELD");
        if (m_Surround != nullptr) {
            GetListener()->SetSurround(m_Surround);
        }
    }
    m_VibrationSurround = data::GetSurroundData("VIBRATION_FIELD");
    if (m_VibrationSurround != nullptr) {
        SetSurround(m_VibrationSurround);
    }
}

/** Goes back to the distance settings before the current ones. */
void Game::RestoreSurround() {
    m_Surround = m_PrevSurround;
    m_VibrationSurround = m_PrevVibrationSurround;
    if (m_Surround != nullptr) {
        GetListener()->SetSurround(m_Surround);
    }
    if (m_VibrationSurround != nullptr) {
        SetSurround(m_VibrationSurround);
    }
}

/** Starts the events, triggers and actions of the room `name`; without such a room, ends the old ones. */
void Game::SetupEvent(const char* name) {
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos == nullptr) {
        for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
            if (m_Events[i].isValid()) {
                Manager::GetInstance()->m_EvtManager->DestroyEvent(m_Events[i]);
                m_Events[i].clear();
            }
        }
        for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
            if (m_Triggers[i].isValid()) {
                Manager::GetInstance()->m_TriggerManager->DestroyTriggerSet(m_Triggers[i]);
                m_Triggers[i].clear();
            }
        }
        for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
            if (m_ActionSets[i].isValid()) {
                Manager::GetInstance()->m_ActionManager->DestroyActionSet(m_ActionSets[i]);
                m_ActionSets[i].Invalidate();
            }
        }
        return;
    }
    for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
        if (dispos->events[i] != nullptr) {
            m_Events[i] = Manager::GetInstance()->m_EvtManager->Run(dispos->events[i]);
        }
    }
    for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
        if (dispos->triggers[i] != nullptr) {
            m_Triggers[i] = Manager::GetInstance()->m_TriggerManager->CreateTriggerSet(dispos->triggers[i], nullptr);
        }
    }
    for (s32 i = 0; i < DISPOS_EVENT_COUNT; i++) {
        if (dispos->actionSets[i] != nullptr) {
            m_ActionSets[i] = Manager::GetInstance()->m_ActionManager->CreateActionSet(dispos->actionSets[i], nullptr);
        }
    }
}

/** Stops the sounds that started while the player could skip the scene, over `fade` milliseconds. */
void Game::DoneSkip(f32 fade) {
    if (m_SkipStart == 0) {
        return;
    }
    u64 now = g_VoicePlayCount;
    if (m_SkipPause == 0) {
        m_SkipPause = now;
    }
    if (m_SkipResume == 0) {
        m_SkipResume = now + 1;
    }
    for (Slot* slot = Manager::s_Instance->m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        for (Voice* voice = slot->m_Voices.Front(); voice != nullptr; voice = voice->m_SlotNode.next) {
            u64 count = voice->m_PlayCount;
            if (count > m_SkipStart && count <= m_SkipPause) {
                voice->Stop(Fade(fade), true);
            } else if (count >= m_SkipResume && count <= now) {
                voice->Stop(Fade(fade), true);
            }
        }
        for (SeqVoice* voice = slot->m_SeqVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
            u64 count = voice->m_PlayCount;
            if (count > m_SkipStart && count <= m_SkipPause) {
                voice->Stop(Fade(fade), true);
            } else if (count >= m_SkipResume && count <= now) {
                voice->Stop(Fade(fade), true);
            }
        }
        for (VibVoice* voice = slot->m_VibVoices.Front(); voice != nullptr; voice = voice->m_SlotSubNode.next) {
            u64 count = voice->m_PlayCount;
            if (count > m_SkipStart && count <= m_SkipPause) {
                voice->Stop(Fade(fade), true);
            } else if (count >= m_SkipResume && count <= now) {
                voice->Stop(Fade(fade), true);
            }
        }
    }
    m_SkipPause = 0;
    m_SkipResume = 0;
    m_SkipStart = 0;
}

/** Reads the sound data `name`, which stays loaded. */
void LoadData(const char* name) {
    s32 id = g_Target->GetItemId(name);
    if (id != -1) {
        g_Target->LoadData(id, 0);
    }
}

namespace dispos {

/** Whether the sound groups asked for have loaded. */
bool IsReadyGroup() {
    return Game::s_Instance->m_GroupCtrl->IsLoaded();
}

/** Loads the sound groups of the room `name`. */
void SetupGroup(const char* name) {
    Game* game = Game::s_Instance;
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos == nullptr) {
        game->m_Group = nullptr;
        return;
    }
    if (dispos->group == nullptr) {
        game->m_Group = nullptr;
        game->m_GroupCtrl->Push(FIELD_CTRL, name);
        return;
    }
    game->m_Group = data::GetGroupData(dispos->group);
    game->m_GroupCtrl->Push(FIELD_CTRL, name);
}

/** Plays the music of the room `name`. */
void PlayBGM(const char* name, f32 fade) {
    Game::s_Instance->PlayBGM(name, fade);
}

/** Plays the environment music of the room `name`. */
void PlayEnvBGM(const char* name) {
    Game* game = Game::s_Instance;
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos == nullptr || dispos->envBgm == nullptr) {
        return;
    }
    const data::EnvBGMData* envBgmData = data::GetEnvBGMData(dispos->envBgm);
    if (envBgmData == nullptr) {
        return;
    }
    game->m_EnvBGM->AddGroup(FIELD_CTRL);
    game->m_EnvBGM->Play(envBgmData);
}

/** Plays the environment sounds of the room `name`. */
void PlayEnv(const char* name) {
    Game* game = Game::s_Instance;
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos == nullptr || dispos->env == nullptr) {
        return;
    }
    const data::EnvData* envData = data::GetEnvData(dispos->env);
    if (envData == nullptr) {
        return;
    }
    game->m_Env->AddGroup(FIELD_CTRL);
    game->m_Env->Play(FIELD_CTRL, envData, 0.0f);
}

/** Plays the wind of the room `name`. */
void PlayWind(const char* name) {
    Game* game = Game::s_Instance;
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos == nullptr || dispos->wind == nullptr) {
        return;
    }
    const data::WindData* windData = data::GetWindData(dispos->wind);
    if (windData == nullptr) {
        return;
    }
    game->m_Wind->AddGroup(FIELD_CTRL);
    game->m_Wind->Play(windData);
}

/** Switches the effects to those of the room `name`. */
void SetupEffect(const char* name) {
    Game* game = Game::s_Instance;
    const data::DisposData* dispos = data::GetDisposData(name);
    if (dispos != nullptr && dispos->effect != nullptr) {
        if (game->m_Effect != nullptr && std::strcmp(game->m_Effect->name, dispos->effect) == 0) {
            return;
        }
        if (data::GetEffectData(dispos->effect) != nullptr) {
            game->SetupEffect(dispos->effect);
            return;
        }
    }
    game->SetupEffect("None");
}

/** Sets the effect bus up as the room `name` asks for. */
void SetupAuxBus(const char* name) {
    Game::s_Instance->SetupAuxBus(name);
}

/** Sets how the sounds and the vibrations of the room `name` fade with the distance. */
void SetupSurround(const char* name) {
    Game::s_Instance->SetupSurround(name);
}

/**
 * Starts the events, triggers and actions of the room `name`; without such a room, ends the old
 * ones.
 */
void SetupEvent(const char* name) {
    Game::s_Instance->SetupEvent(name);
}

}  // namespace dispos

/** Ends the field's sounds but its music over `fade` milliseconds. */
void ExitFieldSE(f32 fade) {
    Game::s_Instance->ExitFieldSE(fade);
}

/**
 * Stops the music over `fade` milliseconds when the field is left, unless DisableCheckStopBGM
 * keeps it.
 */
void ExitField(f32 fade) {
    Game::s_Instance->ExitField(fade);
}

/** Keeps the music playing when the field is left. */
void DisableCheckStopBGM() {
    Game::s_Instance->m_CheckStopBGM = false;
}

/** Has the music stop when the field is left. */
void EnableCheckStopBGM() {
    Game::s_Instance->m_CheckStopBGM = true;
}

/** Pauses the field's sound effects when a battle starts. */
void PauseFieldSE(f32 fade) {
    Game::s_Instance->PauseFieldSE(fade);
}

/** Lets the field's sound effects go on after a battle. */
void ResumeFieldSE(f32 fade) {
    Game::s_Instance->ResumeFieldSE(fade);
}

/** Does nothing. */
void EnterField() {}

/** Adds the field's groups of environment sounds, environment music and wind. */
void PrepareField() {
    Game* game = Game::s_Instance;
    game->m_Env->AddGroup(FIELD_CTRL);
    game->m_Env->AddGroup("fieldSub");
    game->m_EnvBGM->AddGroup(FIELD_CTRL);
    game->m_Wind->AddGroup(FIELD_CTRL);
    game->m_DisableCutSceneChangeVolCtrl = false;
}

/** Leaves the set-up of the field: its sounds, groups, events and volumes. */
void ResetField() {
    Game::s_Instance->ResetField();
}

/** Stops everything and takes the effects off. */
void Reset() {
    Game::s_Instance->Reset();
}

/** Starts to remember the sounds that begin while the player can skip the scene. */
void StartSkipPoint() {
    Game* game = Game::s_Instance;
    game->m_SkipStart = g_VoicePlayCount;
    game->m_SkipPause = 0;
    game->m_SkipResume = 0;
}

/** From here on, sounds that start are not stopped by skipping the scene. */
void PauseSkipPoint() {
    Game* game = Game::s_Instance;
    if (game->m_SkipStart != 0) {
        game->m_SkipPause = g_VoicePlayCount;
    }
}

/** From here on, sounds that start are stopped by skipping the scene again. */
void ResumeSkipPoint() {
    Game* game = Game::s_Instance;
    if (game->m_SkipStart != 0) {
        game->m_SkipResume = g_VoicePlayCount + 1;
    }
}

/** Stops the sounds that started while the player could skip the scene. */
void DoneSkip(f32 fade) {
    Game::s_Instance->DoneSkip(fade);
}

/** Lets the game's speed change the pitch of the music. The speed is always 1 here. */
void EnablePitchCtrlBGM() {
    Game::s_Instance->m_PitchCtrlBGM = true;
}

/** Keeps the pitch of the music whatever the speed. */
void DisablePitchCtrlBGM() {
    Game::s_Instance->m_PitchCtrlBGM = false;
}

/** Lets the game's speed change the pitch of the sound effects. */
void EnablePitchCtrlSE() {
    Game::s_Instance->m_PitchCtrlSE = true;
}

/** Keeps the pitch of the sound effects whatever the speed. */
void DisablePitchCtrlSE() {
    Game::s_Instance->m_PitchCtrlSE = false;
}

/** Lets the game's speed change the pitch of the fanfares. */
void EnablePitchCtrlFF() {
    Game::s_Instance->m_PitchCtrlFF = true;
}

/** Keeps the pitch of the fanfares whatever the speed. */
void DisablePitchCtrlFF() {
    Game::s_Instance->m_PitchCtrlFF = false;
}

/** Has the environment sounds go down for a moment when the listener jumps in a cut scene. */
void EnableCutSceneChangeVolCtrl() {
    Game::s_Instance->m_DisableCutSceneChangeVolCtrl = false;
}

/** Keeps the environment sounds at their volume when the listener jumps in a cut scene. */
void DisableCutSceneChangeVolCtrl() {
    Game::s_Instance->m_DisableCutSceneChangeVolCtrl = true;
}

/** Reads the stream of the sound `label` into the cache that is always kept. */
void CacheLoadCommon(const char* label) {
    data::VoiceInfo* info;
    const data::VoiceData* voice = data::FindVoiceData(label, &info);
    if (voice != nullptr && voice->isAlias == 0) {
        Manager::s_Instance->m_FileStreamManager->CacheLoadCommon(voice->soundLabel);
    }
}

/** Empties the cache that is always kept. */
void CacheUnloadCommonFull() {
    Manager::s_Instance->m_FileStreamManager->CacheUnloadCommonFull();
}

/** Reads the stream of the sound `label` into the cache of the field. */
void CacheLoadField(const char* label) {
    data::VoiceInfo* info;
    const data::VoiceData* voice = data::FindVoiceData(label, &info);
    if (voice != nullptr && voice->isAlias == 0) {
        Manager::s_Instance->m_FileStreamManager->CacheLoadField(voice->soundLabel);
    }
}

/** Should empty the cache of the field's streams. */
void CacheUnloadFieldFull() {
    // BUG: this empties the common cache, not the one of the field.
    Manager::s_Instance->m_FileStreamManager->CacheUnloadCommonFull();
}

/** Reads the stream of the sound `label` into the cache of the battle. */
void CacheLoadBattle(const char* label) {
    data::VoiceInfo* info;
    const data::VoiceData* voice = data::FindVoiceData(label, &info);
    if (voice != nullptr && voice->isAlias == 0) {
        Manager::s_Instance->m_FileStreamManager->CacheLoadBattle(voice->soundLabel);
    }
}

/** Empties the cache of the battle. */
void CacheUnloadBattleFull() {
    Manager::s_Instance->m_FileStreamManager->CacheUnloadBattleFull();
}

/** Whether every stream asked for has been read into a cache. */
bool IsReadyCache() {
    return Manager::s_Instance->m_FileStreamManager->IsReadyCache();
}

/** The speed the voices of the master slots play at (1.0f). */
f32 Game::GetPlaySpeed() {
    return 1.0f;
}

}  // namespace snd
