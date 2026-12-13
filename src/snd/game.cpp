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
// FAKE: FxFinalMix hidden in this unit only (docs/FAKES.md): main's Handle::DynamicCast<FxFinalMix>
// reaches FxFinalMix's type identity directly (adrp/add) and FxBase's through the GOT, while
// fx_final_mix.cpp reaches the same object through the GOT.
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

// The voice flags the field's functions test (Voice::IsFlags), names provisional: voices that
// outlive the field and battle, and the battle's voices.
const u32 VOICE_FLAG_PERSISTENT = 1;
const u32 VOICE_FLAG_BATTLE = 4;
// The flag of a voice's data that keeps it playing when the field is left (Voice::IsDataFlag).
const u32 VOICE_DATA_FLAG_KEEP_ON_EXIT = 14;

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

void WaitGroupLoaded(const Game* game) {
    while (!game->m_GroupCtrl->IsLoaded()) {
        nn::os::SleepThread(nn::TimeSpan::FromMilliSeconds(LOAD_POLL_MSEC));
    }
}

// Calls `func` for every voice of every slot, the slots' three voice lists in turn.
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

// Stops every voice of every slot that `pred` accepts, list by list.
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

// The listener the game moves.
Listener* GetListener() {
    return Manager::s_Instance->GetListenerHandle().Get<Listener>();
}

}  // namespace

// 0x7100085cd0
Game::~Game() {
    Finalize();
}

// 0x7100085d7c
void Game::SetInstance(Game* game) {
    s_Instance = game;
}

// 0x7100085d8c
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

// 0x7100085dfc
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

// 0x7100085e58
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

// 0x7100085f38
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
    m_GroupCtrl->Initialize();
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

// 0x7100086074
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

    // TODO: slot 61 of snd::IProxy (ProxySnd: 0x71003c039c, returns 1.0f); snd/proxy.h does not
    // declare the slots after 32 yet.
    f32 speed = g_Proxy->GetDefaultVolume();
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

// 0x7100086494
void Game::UpdateEnv() {
    if (m_Initialized) {
        m_EnvBGM->Update();
        m_Env->Update();
        m_Wind->Update();
    }
}

// 0x71000864d8
void Game::ExitField(f32 fade) {
    if (m_BGM->IsActiveTimer()) {
        m_BGM->StopTimer(500.0f);
    }
    if (m_CheckStopBGM) {
        m_BGM->Clear(fade);
    }
}

// 0x710008653c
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
        return !voice->IsFlags(VOICE_FLAG_PERSISTENT) && !voice->IsOption(VOICE_DATA_FLAG_KEEP_ON_EXIT);
    });
    for (SoundSignal* signal = Manager::s_Instance->m_ReleasedSignals.Front(); signal != nullptr;
         signal = signal->m_Node.next) {
        SoundSignal::KeepAlive(signal);
    }
}

// 0x7100086760
void Game::KillFieldSounds() {
    if (!m_Initialized) {
        return;
    }
    m_Env->Kill(false);
    m_EnvBGM->Kill();
    m_Wind->Stop(0.0f);
    m_FF->Stop(0.0f);
    ForEachVoice([](Voice* voice) {
        if (!voice->IsFlags(VOICE_FLAG_PERSISTENT) && !voice->IsOption(VOICE_DATA_FLAG_KEEP_ON_EXIT)) {
            voice->Kill();
        }
    });
}

// 0x71000868c4
void Game::StopAllBattleSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) { return voice->IsFlags(VOICE_FLAG_BATTLE); });
}

// 0x7100086a3c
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

// 0x7100086ba0
void Game::PauseFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    ForEachVoice([fade](Voice* voice) {
        if (!voice->IsFlags(VOICE_FLAG_PERSISTENT) && !voice->IsFlags(VOICE_FLAG_BATTLE)) {
            voice->Pause(fade, false);
        }
    });
}

// 0x7100086d14
void Game::StopFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) {
        return !voice->IsFlags(VOICE_FLAG_PERSISTENT) && !voice->IsFlags(VOICE_FLAG_BATTLE) && !voice->IsPaused();
    });
}

// 0x7100086f10
void Game::StopBattleSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) {
        return !voice->IsFlags(VOICE_FLAG_PERSISTENT) && voice->IsFlags(VOICE_FLAG_BATTLE) && !voice->IsPaused();
    });
}

// 0x710008710c
void Game::ResumeFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    ForEachVoice([fade](Voice* voice) {
        if (!voice->IsFlags(VOICE_FLAG_PERSISTENT) && !voice->IsFlags(VOICE_FLAG_BATTLE)) {
            voice->ResumePause(fade);
        }
    });
}

// 0x7100087274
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

// 0x710008763c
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

// 0x7100087730
void Game::SetupEffect(const char* id) {
    WaitGroupLoaded(this);
    if (m_Effect != nullptr && std::strcmp(m_Effect->name, id) == 0) {
        return;
    }
    m_PrevEffect = m_Effect;
    m_Effect = data::GetEffectData(id);
    Manager::s_Instance->m_Effect->SetData(0, m_Effect);
}

// 0x71000877d0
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

// 0x7100087858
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
            // FAKE: branch weight (docs/FAKES.md): main lays the jump arm out as the fall-through.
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

// 0x7100087a28
void Game::SetSubListener(f32 x, f32 y, f32 z, f32 dir) {
    snd::SetSubListener(x, y, z, 360.0f - dir);
}

// 0x7100087a38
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

// 0x7100087c2c
void Game::RestoreEffect() {
    if (m_PrevEffect != nullptr) {
        SetupEffect(m_PrevEffect->name);
        return;
    }
    SetupEffect("None");
}

// 0x7100087c48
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

// 0x7100087d78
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

// 0x7100087ed4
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

// 0x7100087f44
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

// 0x710008847c
// Each list's test is written out with a Stop per arm: main keeps a fade temporary per call
// (six frame slots), where the shared ForEachVoice lambda lets the slots be merged.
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

// 0x71000886a0
void LoadData(const char* name) {
    s32 id = g_Target->GetItemId(name);
    if (id != -1) {
        g_Target->LoadData(id, 0);
    }
}

namespace dispos {

// 0x7100088700
bool IsReadyGroup() {
    return Game::s_Instance->m_GroupCtrl->IsLoaded();
}

// 0x7100088720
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

// 0x7100088790
void PlayBGM(const char* name, f32 fade) {
    Game::s_Instance->PlayBGM(name, fade);
}

// 0x71000887b0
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

// 0x7100088820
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

// 0x71000888a0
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

// 0x7100088910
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

// 0x71000889b0
void SetupAuxBus(const char* name) {
    Game::s_Instance->SetupAuxBus(name);
}

// 0x71000889d0
void SetupSurround(const char* name) {
    Game::s_Instance->SetupSurround(name);
}

// 0x71000889f0
void SetupEvent(const char* name) {
    Game::s_Instance->SetupEvent(name);
}

}  // namespace dispos

// 0x7100088a10
void ExitFieldSE(f32 fade) {
    Game::s_Instance->ExitFieldSE(fade);
}

// 0x7100088a30
void ExitField(f32 fade) {
    Game::s_Instance->ExitField(fade);
}

// 0x7100088a50
void DisableCheckStopBGM() {
    Game::s_Instance->m_CheckStopBGM = false;
}

// 0x7100088a70
void EnableCheckStopBGM() {
    Game::s_Instance->m_CheckStopBGM = true;
}

// 0x7100088a90
void PauseFieldSE(f32 fade) {
    Game::s_Instance->PauseFieldSE(fade);
}

// 0x7100088ab0
void ResumeFieldSE(f32 fade) {
    Game::s_Instance->ResumeFieldSE(fade);
}

// 0x7100088ad0
void EnterField() {}

// 0x7100088ae0
void PrepareField() {
    Game* game = Game::s_Instance;
    game->m_Env->AddGroup(FIELD_CTRL);
    game->m_Env->AddGroup("fieldSub");
    game->m_EnvBGM->AddGroup(FIELD_CTRL);
    game->m_Wind->AddGroup(FIELD_CTRL);
    game->m_DisableCutSceneChangeVolCtrl = false;
}

// 0x7100088b50
void ResetField() {
    Game::s_Instance->ResetField();
}

// 0x7100088b60
void Reset() {
    Game::s_Instance->Reset();
}

// 0x7100088b70
void StartSkipPoint() {
    Game* game = Game::s_Instance;
    game->m_SkipStart = g_VoicePlayCount;
    game->m_SkipPause = 0;
    game->m_SkipResume = 0;
}

// 0x7100088ba0
void PauseSkipPoint() {
    Game* game = Game::s_Instance;
    if (game->m_SkipStart != 0) {
        game->m_SkipPause = g_VoicePlayCount;
    }
}

// 0x7100088bd0
void ResumeSkipPoint() {
    Game* game = Game::s_Instance;
    if (game->m_SkipStart != 0) {
        game->m_SkipResume = g_VoicePlayCount + 1;
    }
}

// 0x7100088c00
void DoneSkip(f32 fade) {
    Game::s_Instance->DoneSkip(fade);
}

// 0x7100088c10
void EnablePitchCtrlBGM() {
    Game::s_Instance->m_PitchCtrlBGM = true;
}

// 0x7100088c30
void DisablePitchCtrlBGM() {
    Game::s_Instance->m_PitchCtrlBGM = false;
}

// 0x7100088c50
void EnablePitchCtrlSE() {
    Game::s_Instance->m_PitchCtrlSE = true;
}

// 0x7100088c70
void DisablePitchCtrlSE() {
    Game::s_Instance->m_PitchCtrlSE = false;
}

// 0x7100088c90
void EnablePitchCtrlFF() {
    Game::s_Instance->m_PitchCtrlFF = true;
}

// 0x7100088cb0
void DisablePitchCtrlFF() {
    Game::s_Instance->m_PitchCtrlFF = false;
}

// 0x7100088cd0
void EnableCutSceneChangeVolCtrl() {
    Game::s_Instance->m_DisableCutSceneChangeVolCtrl = false;
}

// 0x7100088cf0
void DisableCutSceneChangeVolCtrl() {
    Game::s_Instance->m_DisableCutSceneChangeVolCtrl = true;
}

// 0x7100088d10
void CacheLoadCommon(const char* label) {
    data::VoiceInfo* info;
    const data::VoiceData* voice = data::FindVoiceData(label, &info);
    if (voice != nullptr && voice->m_StreamType == 0) {
        Manager::s_Instance->m_FileStreamManager->CacheLoadCommon(voice->m_File);
    }
}

// 0x7100088d70
void CacheUnloadCommonFull() {
    Manager::s_Instance->m_FileStreamManager->CacheUnloadCommonFull();
}

// 0x7100088d90
void CacheLoadField(const char* label) {
    data::VoiceInfo* info;
    const data::VoiceData* voice = data::FindVoiceData(label, &info);
    if (voice != nullptr && voice->m_StreamType == 0) {
        Manager::s_Instance->m_FileStreamManager->CacheLoadField(voice->m_File);
    }
}

// 0x7100088df0
// The original empties the common cache here, not the field's (it calls 0x71000406b4).
void CacheUnloadFieldFull() {
    Manager::s_Instance->m_FileStreamManager->CacheUnloadCommonFull();
}

// 0x7100088e10
void CacheLoadBattle(const char* label) {
    data::VoiceInfo* info;
    const data::VoiceData* voice = data::FindVoiceData(label, &info);
    if (voice != nullptr && voice->m_StreamType == 0) {
        Manager::s_Instance->m_FileStreamManager->CacheLoadBattle(voice->m_File);
    }
}

// 0x7100088e70
void CacheUnloadBattleFull() {
    Manager::s_Instance->m_FileStreamManager->CacheUnloadBattleFull();
}

// 0x7100088e90
bool IsReadyCache() {
    return Manager::s_Instance->m_FileStreamManager->IsReadyCache();
}

// 0x7100088ea4
f32 Game::GetPlaySpeed() {
    return 1.0f;
}

}  // namespace snd
