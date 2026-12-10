// snd::Battle: the battle music. A battle plays up to three tracks of its battle data entry: an
// intro, then the main music and the command music side by side, cross-faded when the command
// menu opens and closes.

#include "snd/battle.h"

#include <stdio.h>
#include <string.h>

#include "pouch/pouch.h"
#include "pouch/switch.h"
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/gogo_s.h"
#include "snd/manager.h"
#include "snd/proxy.h"
#include "snd/snd.h"
#include "snd/voice.h"

namespace snd {

// 0x71007ea110
const BattleData* data::GetBattleData(const char* name) {
    const DataList<BattleData>* list = static_cast<const DataList<BattleData>*>(
        g_BattleElf.DynamicCast<data::DataFile>()->FindFunction("snd::data::s_battleDataList"));
    if (list == nullptr) {
        return nullptr;
    }
    for (s32 i = 0; i < list->num; i++) {
        if (strcmp(list->data[i].name, name) == 0) {
            return &list->data[i];
        }
    }
    return nullptr;
}

Battle::Battle()
    : m_State(STATE_NONE), m_Data(), m_Start(), m_Intro(), m_Main(), m_Command(), m_FanfareWin(),
      m_Fanfare2(), m_StageSuffix(), m_Volume(1.0f), m_VolumeEx(1.0f), m_VolumeExTarget(1.0f), m_Lpf(0.0f),
      m_LpfTarget(0.0f), m_CrossFadeTime(1000.0f), m_StateTime(0), m_RequestCommand(false),
      m_RequestMain(false), m_Unknown2ae(false), m_NormalBGM(false), m_SavedBgmVolume(0.0f),
      m_SavedMonoBgmRate(0.0f), m_SavedMonoBgmLpf(0.0f), m_SavedMonoPeraRate(0.0f), m_SavedMonoPeraLpf(0.0f),
      m_SavedAmbLpf(0.0f) {}

// 0x71007ea2a0
Battle::~Battle() {
    StopAll();
}

void Battle::StopAll() {
    Stop(0.0f);
    if (Voice* voice = m_Fanfare.Get<Voice>()) {
        if (voice->IsActive()) {
            voice->Stop(Fade(0.0f), false);
        }
    }
}

// Marks a prepared track as battle music and keeps it out of the field's pauses.
static void SetupTrack(Handle& handle) {
    if (handle.isValid()) {
        handle.Get<Voice>()->m_Switches[2].m_On = true;
        handle.Get<Voice>()->SetFlags(4);
    }
}

// Sets the volume of a track, fading to it (the fade time is read after the track: a reference).
// FAKE: always_inline, as the game has it inlined at its calls.
__attribute__((always_inline)) static inline void SetTrackVolume(Handle& handle, f32 volume, const f32& frames) {
    static_cast<Param*>(handle.Get<Voice>())->SetVolume(volume, Fade(frames));
}

// 0x71007ea3e8
void Battle::Update() {
    s32 state = m_State;
    while (true) {
        switch (state) {
        case STATE_PREPARE:
            if (m_Intro[0] != '\0') {
                m_IntroVoice = PrepareVariant("btlBGM_Intro", m_Intro);
                SetupTrack(m_IntroVoice);
            }
            if (m_Command[0] != '\0') {
                m_Voice = PrepareVariant("btlBGM_Command", m_Command);
                SetupTrack(m_Voice);
            }
            if (m_Main[0] != '\0') {
                m_SubVoice = PrepareVariant("btlBGM_Main", m_Main);
                SetupTrack(m_SubVoice);
            }
            m_State = STATE_START;
            break;
        case STATE_START:
            // Every track is loaded before any of them starts.
            if (m_IntroVoice.isValid() && !m_IntroVoice.Get<Voice>()->IsPrepared()) {
                break;
            }
            if (m_Voice.isValid() && !m_Voice.Get<Voice>()->IsPrepared()) {
                break;
            }
            if (m_SubVoice.isValid() && !m_SubVoice.Get<Voice>()->IsPrepared()) {
                break;
            }
            if (m_IntroVoice.isValid()) {
                m_IntroVoice.Get<Voice>()->Start();
            }
            if (m_Voice.isValid()) {
                m_Voice.Get<Voice>()->Start();
                SetTrackVolume(m_Voice, 0.0f, 0.0f);
            }
            if (m_SubVoice.isValid()) {
                m_SubVoice.Get<Voice>()->Start();
                SetTrackVolume(m_SubVoice, 1.0f, 0.0f);
                static_cast<Param*>(m_SubVoice.Get<Voice>())->SetVolumeEx(1.0f, 0.0f);
            }
            m_State = STATE_INTRO;
            break;
        case STATE_INTRO:
            if (m_IntroVoice.isValid() && m_IntroVoice.Get<Voice>()->IsActive()) {
                break;
            }
            m_State = STATE_MAIN;
            break;
        case STATE_COMMAND:
            if (!m_RequestMain) {
                break;
            }
            m_Voice.isValid();
            m_RequestMain = false;
            m_State = STATE_TO_MAIN;
            break;
        case STATE_TO_MAIN:
            if (!m_Voice.isValid()) {
                m_SubVoice.isValid();
            } else {
                SetTrackVolume(m_Voice, 0.0f, m_CrossFadeTime);
                if (m_SubVoice.isValid()) {
                    static_cast<Param*>(m_SubVoice.Get<Voice>())->SetVolume(m_VolumeEx, Fade(m_CrossFadeTime));
                }
            }
            m_State = STATE_MAIN;
            break;
        case STATE_MAIN:
            if (m_RequestCommand) {
                m_RequestCommand = false;
                m_State = STATE_TO_COMMAND;
                break;
            }
            if (m_RequestMain) {
                m_RequestMain = false;
            }
            break;
        case STATE_TO_COMMAND: {
            bool main = m_SubVoice.isValid();
            bool command = m_Voice.isValid();
            if (main) {
                if (command) {
                    if (m_SubVoice.isValid()) {
                        SetTrackVolume(m_SubVoice, 0.0f, m_CrossFadeTime);
                    }
                    SetTrackVolume(m_Voice, 1.0f, m_CrossFadeTime);
                }
            } else if (command) {
                SetTrackVolume(m_Voice, 1.0f, m_CrossFadeTime);
            }
            m_State = STATE_COMMAND;
            break;
        }
        default:
            break;
        }
        if (state == m_State) {
            break;
        }
        m_StateTime = 0;
        state = m_State;
    }

    if (g_Proxy->GetOutputMode() != 2) {
        return;
    }
    if (m_VolumeExTarget != m_VolumeEx) {
        m_VolumeEx = m_VolumeExTarget;
        if (m_SubVoice.isValid()) {
            static_cast<Param*>(m_SubVoice.Get<Voice>())->SetVolumeEx(m_VolumeEx, m_CrossFadeTime);
        }
        if (m_Voice.isValid()) {
            static_cast<Param*>(m_Voice.Get<Voice>())->SetVolumeEx(m_VolumeEx, m_CrossFadeTime);
        }
    }
    if (m_LpfTarget != m_Lpf) {
        m_Lpf = m_LpfTarget;
        if (m_SubVoice.isValid()) {
            static_cast<Param*>(m_SubVoice.Get<Voice>())->SetLpf(m_Lpf, m_CrossFadeTime);
        }
        if (m_Voice.isValid()) {
            static_cast<Param*>(m_Voice.Get<Voice>())->SetLpf(m_Lpf, m_CrossFadeTime);
        }
    }
}

// 0x71007eaaf8
void Battle::Stop(f32 fade) {
    if (m_IntroVoice.isValid()) {
        m_IntroVoice.Get<Voice>()->Stop(Fade(fade), false);
    }
    if (m_Voice.isValid()) {
        m_Voice.Get<Voice>()->Stop(Fade(fade), false);
    }
    if (m_SubVoice.isValid()) {
        m_SubVoice.Get<Voice>()->Stop(Fade(fade), false);
    }
    m_IntroVoice.clear();
    m_Voice.clear();
    m_SubVoice.clear();
    m_Data = nullptr;
    m_State = STATE_NONE;
}

// 0x71007eac44
void Battle::Play(const char* flag_name, s32 start) {
    m_FanfareWin[0] = '\0';
    m_RequestCommand = false;
    m_RequestMain = false;
    m_Unknown2ae = false;
    m_NormalBGM = true;
    m_Data = nullptr;
    m_Fanfare2[0] = '\0';
    m_Intro[0] = '\0';
    m_Main[0] = '\0';
    m_Command[0] = '\0';
    m_Volume = 1.0f;
    if (flag_name == nullptr) {
        const char* stage = pouch::g_PouchData->stageName.c_str();
        flag_name = *stage != '\0' ? stage : "TEST";
    }
    const data::DataList<BattleData>* list = static_cast<const data::DataList<BattleData>*>(
        g_BattleElf.DynamicCast<data::DataFile>()->FindFunction("snd::data::s_battleDataList"));
    if (list == nullptr) {
        return;
    }
    for (s32 i = 0; i < list->num; i++) {
        const BattleData* data = &list->data[i];
        if (strcmp(data->name, flag_name) != 0) {
            continue;
        }
        if (strncmp(flag_name, "BGM_BTL_Normal", 14) != 0) {
            m_NormalBGM = false;
        }
        m_Data = data;
        m_Start = start;
        m_Volume = data->volume;
        const char* intro;
        if (start == 1) {
            intro = data->introFirstAttack;
        } else if (start == 0) {
            intro = data->intro;
        } else {
            intro = data->introEnemyFirstAttack;
        }
        if (intro != nullptr) {
            strcpy(m_Intro, intro);
        }
        if (data->main != nullptr) {
            strcpy(m_Main, data->main);
        }
        if (data->command != nullptr) {
            strcpy(m_Command, data->command);
        }
        m_FanfareWin[0] = '\0';
        if (data->fanfare != nullptr) {
            strcpy(m_FanfareWin, data->fanfare);
        }
        m_Fanfare2[0] = '\0';
        if (data->fanfare2 != nullptr) {
            strcpy(m_Fanfare2, data->fanfare2);
        }
        if (data->stageSuffix[0] != nullptr) {
            strcpy(m_StageSuffix[0], data->stageSuffix[0]);
        } else {
            strcpy(m_StageSuffix[0], "_S");
        }
        if (data->stageSuffix[1] != nullptr) {
            strcpy(m_StageSuffix[1], data->stageSuffix[1]);
        } else {
            strcpy(m_StageSuffix[1], "_M");
        }
        if (data->stageSuffix[2] != nullptr) {
            strcpy(m_StageSuffix[2], data->stageSuffix[2]);
        } else {
            strcpy(m_StageSuffix[2], "_L");
        }
        if (data->stageSuffix[3] != nullptr) {
            strcpy(m_StageSuffix[3], data->stageSuffix[3]);
        } else {
            strcpy(m_StageSuffix[3], "_Max");
        }
        f32 cross_fade = data::GetDefineData("BTL_BGM_CROSSFADE_TIME")->value.f;
        m_VolumeEx = 1.0f;
        m_VolumeExTarget = 1.0f;
        m_IntroVoice.clear();
        m_Lpf = 0.0f;
        m_LpfTarget = 0.0f;
        m_Voice.clear();
        m_SubVoice.clear();
        m_State = STATE_PREPARE;
        m_CrossFadeTime = cross_fade;
        return;
    }
}

// By-value Fade gives each call's temporary its own stack slot.
static inline void ApplySilent(Voice* voice, f32 vol, Fade fade) { voice->ApplySilent(vol, fade); }

// 0x71007eaee0
void Battle::SetVolume(f32 vol, f32 fade) {
    if (m_Voice.isValid()) {
        ApplySilent(m_Voice.Get<Voice>(), vol, Fade(fade));
    }
    if (m_SubVoice.isValid()) {
        ApplySilent(m_SubVoice.Get<Voice>(), vol, Fade(fade));
    }
}

// 0x71007eafac
Handle Battle::PlayVariant(const char* slot, const char* name) {
    char variant[0x40];
    switch (static_cast<u16>(pouch::g_PouchData->batStageSet)) {
    case 0:
        sprintf(variant, "%s_%s", name, m_StageSuffix[0]);
        break;
    case 1:
        sprintf(variant, "%s_%s", name, m_StageSuffix[1]);
        break;
    case 2:
        sprintf(variant, "%s_%s", name, m_StageSuffix[2]);
        break;
    case 3:
        sprintf(variant, "%s_%s", name, m_StageSuffix[3]);
        break;
    }
    Handle voice;
    if (g_Manager->FindData(variant) == 0xffffffff) {
        voice = se::Play(slot, name, Fade(0.0f), 0.0f, 1.0f);
    } else {
        voice = se::Play(slot, variant, Fade(0.0f), 0.0f, 1.0f);
    }
    return voice;
}

// 0x71007eb0e8
Handle Battle::PrepareVariant(const char* slot, const char* name) {
    char variant[0x40];
    const char* suffix;
    switch (static_cast<u16>(pouch::g_PouchData->batStageSet)) {
    case 0:
        suffix = m_StageSuffix[0];
        sprintf(variant, "%s_%s", name, suffix);
        break;
    case 1:
        suffix = m_StageSuffix[1];
        sprintf(variant, "%s_%s", name, suffix);
        break;
    case 2:
        suffix = m_StageSuffix[2];
        sprintf(variant, "%s_%s", name, suffix);
        break;
    case 3:
        suffix = m_StageSuffix[3];
        sprintf(variant, "%s_%s", name, suffix);
        break;
    default:
        break;
    }
    Handle handle;
    if (g_Manager->FindData(variant) == 0xffffffff) {
        handle = se::Prepare(slot, name, Fade(0.0f), 0.0f, 1.0f);
        if (handle.isValid()) {
            // The music the player has heard (the sound test's list).
            pouch::g_Switch->setGswf(name, true);
        }
    } else {
        handle = se::Prepare(slot, variant, Fade(0.0f), 0.0f, 1.0f);
        if (handle.isValid()) {
            // The music the player has heard (the sound test's list).
            pouch::g_Switch->setGswf(variant, true);
        }
    }
    return handle;
}

// 0x71007eb280
void Battle::PlayFanfare(const char* name) {
    Battle* battle = g_Battle;
    battle->m_Fanfare = battle->PlayVariant("btlFF", name);
    if (Voice* voice = battle->m_Fanfare.Get<Voice>()) {
        voice->m_Switches[2].m_On = true;
        voice->SetFlags(4);
    }
}

// 0x71007eb310
void Battle::PlayWinFanfare() {
    Battle* battle = g_Battle;
    if (battle->m_FanfareWin[0] != '\0') {
        battle->Stop(100.0f);
        battle->m_Fanfare = battle->PlayVariant("btlFF", battle->m_FanfareWin);
        if (Voice* voice = battle->m_Fanfare.Get<Voice>()) {
            voice->m_Switches[2].m_On = true;
            voice->SetFlags(4);
        }
    }
}

// 0x71007eb3c0
void Battle::PlayFanfare2() {
    Battle* battle = g_Battle;
    if (battle->m_Fanfare2[0] != '\0') {
        battle->Stop(100.0f);
        battle->m_Fanfare = battle->PlayVariant("btlFF", battle->m_Fanfare2);
        if (Voice* voice = battle->m_Fanfare.Get<Voice>()) {
            voice->m_Switches[2].m_On = true;
            voice->SetFlags(4);
        }
    }
}

// 0x71007eb470
void Battle::EnterBattle(f32 fade) {
    Battle* battle = g_Battle;
    f32 bgm_rate = g_GogoS->m_MonoBGM.m_BgmTarget;
    f32 lpf = g_GogoS->m_MonoBGM.m_LpfMax;
    f32 pera_rate = g_GogoS->m_MonoBGM.m_PeraTarget;
    battle->m_SavedBgmVolume = slot::GetVolume("BGM");
    battle->m_SavedMonoBgmRate = bgm_rate;
    battle->m_SavedMonoBgmLpf = lpf;
    battle->m_SavedMonoPeraRate = pera_rate;
    battle->m_SavedMonoPeraLpf = lpf;
    battle->m_SavedAmbLpf = slot::GetLPF("AMB_Master");
    slot::SetVolume("BGM", 1.0f, fade);
    g_GogoS->SetMonoBgmEffectParam(0.0f, 0.0f, fade);
    g_GogoS->SetMonoPeraEffectParam(0.0f, 0.0f, fade);
    slot::SetLPF("AMB_Master", 0.0f, fade);
}

__attribute__((visibility("hidden"))) Handle g_BattleElf;

}  // namespace snd
