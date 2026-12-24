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

/** No music yet; Play starts it. */
Battle::Battle()
    : m_State(STATE_NONE), m_Data(), m_Start(), m_Intro(), m_Main(), m_Command(), m_FanfareWin(),
      m_FanfareWinPartyDown(), m_StageSuffix(), m_Volume(1.0f), m_VolumeEx(1.0f), m_VolumeExTarget(1.0f), m_Lpf(0.0f),
      m_LpfTarget(0.0f), m_CrossFadeTime(1000.0f), m_StateTime(0), m_RequestCommand(false),
      m_RequestMain(false), reserved_2ae(false), m_NormalBGM(false), m_SavedBgmVolume(0.0f),
      m_SavedMonoBgmRate(0.0f), m_SavedMonoBgmLpf(0.0f), m_SavedMonoPeraRate(0.0f), m_SavedMonoPeraLpf(0.0f),
      m_SavedAmbLpf(0.0f) {}

/** Stops the music at once. */
Battle::~Battle() {
    StopAll();
}

/** Stops the music and the fanfare that is playing at once (the destructor's body). */
void Battle::StopAll() {
    Stop(0.0f);
    if (Voice* voice = m_Fanfare.Get<Voice>()) {
        if (voice->IsActive()) {
            voice->Stop(Fade(0.0f), false);
        }
    }
}

/** Marks a prepared track as battle music and keeps it out of the field's pauses. */
static void SetupTrack(Handle& handle) {
    if (handle.isValid()) {
        handle.Get<Voice>()->m_Switches[2].m_On = true;
        handle.Get<Voice>()->SetFlags(VOICE_FLAG_BATTLE);
    }
}

/** Starts the tracks: the intro, the command music silent and the main music at full volume. */
void Battle::StartTracks() {
    if (m_IntroVoice.isValid()) {
        m_IntroVoice.Get<Voice>()->Start();
    }
    if (m_CommandVoice.isValid()) {
        m_CommandVoice.Get<Voice>()->Start();
        static_cast<Param&>(*m_CommandVoice.Get<Voice>()).SetVolume(0.0f, Fade(0.0f));
    }
    if (m_MainVoice.isValid()) {
        m_MainVoice.Get<Voice>()->Start();
        static_cast<Param&>(*m_MainVoice.Get<Voice>()).SetVolume(1.0f, Fade(0.0f));
        static_cast<Param&>(*m_MainVoice.Get<Voice>()).SetVolumeEx(1.0f, 0.0f);
    }
}

/** Fades the command music out, and the main music in. */
void Battle::CrossFadeToMain() {
    if (!m_CommandVoice.isValid()) {
        m_MainVoice.isValid();
    } else {
        static_cast<Param&>(*m_CommandVoice.Get<Voice>()).SetVolume(0.0f, Fade(m_CrossFadeTime));
        if (m_MainVoice.isValid()) {
            static_cast<Param&>(*m_MainVoice.Get<Voice>()).SetVolume(m_VolumeEx, Fade(m_CrossFadeTime));
        }
    }
}

/** Fades the command music in, and the main music out if both are playing. */
void Battle::CrossFadeToCommand() {
    bool main = m_MainVoice.isValid();
    bool command = m_CommandVoice.isValid();
    if (main) {
        if (command) {
            if (m_MainVoice.isValid()) {
                static_cast<Param&>(*m_MainVoice.Get<Voice>()).SetVolume(0.0f, Fade(m_CrossFadeTime));
            }
            static_cast<Param&>(*m_CommandVoice.Get<Voice>()).SetVolume(1.0f, Fade(m_CrossFadeTime));
        }
    } else if (command) {
        Voice* voice = m_CommandVoice.Get<Voice>();
        f32 frames = m_CrossFadeTime;
        static_cast<Param&>(*voice).SetVolume(1.0f, Fade(frames));
    }
}

/** Runs the steps of the battle music from `state` on, until a step does not set another one. */
void Battle::UpdateState(s32 state) {
    while (true) {
        switch (state) {
        case STATE_PREPARE:
            if (m_Intro[0] != '\0') {
                m_IntroVoice = PrepareVariant("btlBGM_Intro", m_Intro);
                SetupTrack(m_IntroVoice);
            }
            if (m_Command[0] != '\0') {
                m_CommandVoice = PrepareVariant("btlBGM_Command", m_Command);
                SetupTrack(m_CommandVoice);
            }
            if (m_Main[0] != '\0') {
                m_MainVoice = PrepareVariant("btlBGM_Main", m_Main);
                SetupTrack(m_MainVoice);
            }
            m_State = STATE_START;
            break;
        case STATE_START:
            // Every track is loaded before any of them starts.
            if (m_IntroVoice.isValid() && !m_IntroVoice.Get<Voice>()->IsPrepared()) {
                break;
            }
            if (m_CommandVoice.isValid() && !m_CommandVoice.Get<Voice>()->IsPrepared()) {
                break;
            }
            if (m_MainVoice.isValid() && !m_MainVoice.Get<Voice>()->IsPrepared()) {
                break;
            }
            StartTracks();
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
            m_CommandVoice.isValid();
            m_RequestMain = false;
            m_State = STATE_TO_MAIN;
            break;
        case STATE_TO_MAIN:
            CrossFadeToMain();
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
        case STATE_TO_COMMAND:
            CrossFadeToCommand();
            m_State = STATE_COMMAND;
            break;
        default:
            break;
        }
        if (state == m_State) {
            break;
        }
        m_StateTime = 0;
        state = m_State;
    }
}

/**
 * The work of a frame: runs the steps of the music, and moves the volume and the filter of the
 * command menu's music.
 */
// FAKE: noinline: the original has it as a function of its own, called from GogoS::Update.
__attribute__((noinline)) void Battle::Update() {
    UpdateState(m_State);

    if (g_Proxy->GetPlayMode() != PLAY_MODE_BATTLE) {
        return;
    }
    if (m_VolumeExTarget != m_VolumeEx) {
        m_VolumeEx = m_VolumeExTarget;
        if (m_MainVoice.isValid()) {
            static_cast<Param&>(*m_MainVoice.Get<Voice>()).SetVolumeEx(m_VolumeEx, m_CrossFadeTime);
        }
        if (m_CommandVoice.isValid()) {
            static_cast<Param&>(*m_CommandVoice.Get<Voice>()).SetVolumeEx(m_VolumeEx, m_CrossFadeTime);
        }
    }
    if (m_LpfTarget != m_Lpf) {
        m_Lpf = m_LpfTarget;
        if (m_MainVoice.isValid()) {
            static_cast<Param&>(*m_MainVoice.Get<Voice>()).SetLpf(m_Lpf, m_CrossFadeTime);
        }
        if (m_CommandVoice.isValid()) {
            static_cast<Param&>(*m_CommandVoice.Get<Voice>()).SetLpf(m_Lpf, m_CrossFadeTime);
        }
    }
}

/** Stops it over `fade` milliseconds. */
void Battle::Stop(f32 fade) {
    if (m_IntroVoice.isValid()) {
        m_IntroVoice.Get<Voice>()->Stop(Fade(fade), false);
    }
    if (m_CommandVoice.isValid()) {
        m_CommandVoice.Get<Voice>()->Stop(Fade(fade), false);
    }
    if (m_MainVoice.isValid()) {
        m_MainVoice.Get<Voice>()->Stop(Fade(fade), false);
    }
    m_IntroVoice.clear();
    m_CommandVoice.clear();
    m_MainVoice.Invalidate();
    m_Data = nullptr;
    m_State = STATE_NONE;
}

/**
 * Plays the battle music `flag_name`, or the stage's when null. `start` (a
 * Start) picks the intro.
 */
void Battle::Play(const char* flag_name, s32 start) {
    m_FanfareWin[0] = '\0';
    m_RequestCommand = false;
    m_RequestMain = false;
    reserved_2ae = false;
    m_NormalBGM = true;
    m_Data = nullptr;
    m_FanfareWinPartyDown[0] = '\0';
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
    if (list->num <= 0) {
        return;
    }
    // FAKE: the annotations hide the two addresses from the optimiser, so that they are taken before the loop.
    char* partyDownBuf = reinterpret_cast<char*>(__builtin_annotation(reinterpret_cast<uintptr_t>(m_FanfareWin) + sizeof(m_FanfareWin), "fake"));
    s64 count = list->num;
    const BattleData* data = list->data;
    const u8* command = reinterpret_cast<const u8*>(__builtin_annotation(reinterpret_cast<uintptr_t>(data) + offsetof(BattleData, command), "fake"));
    // A field of the current entry, reached from the address of its command member.
#define ENTRY_FIELD(type, member) \
    (*reinterpret_cast<type const*>(command + static_cast<s64>(offsetof(BattleData, member) - offsetof(BattleData, command))))
    do {
        if (strcmp(ENTRY_FIELD(const char*, name), flag_name) != 0) {
            ++data;
            --count;
            command += sizeof(BattleData);
            continue;
        }
        if (strncmp(flag_name, "BGM_BTL_Normal", 14) != 0) {
            m_NormalBGM = false;
        }
        m_Data = data;
        m_Start = start;
        m_Volume = ENTRY_FIELD(f32, volume);
        if (start == START_NORMAL) {
            const char* intro = ENTRY_FIELD(const char*, intro);
            if (intro != nullptr) {
                strcpy(m_Intro, intro);
            }
        } else if (start == START_FIRST_ATTACK) {
            const char* intro = ENTRY_FIELD(const char*, introFirstAttack);
            if (intro != nullptr) {
                strcpy(m_Intro, intro);
            }
        } else {
            const char* intro = ENTRY_FIELD(const char*, introEnemyFirstAttack);
            if (intro != nullptr) {
                strcpy(m_Intro, intro);
            }
        }
        const char* mainName = ENTRY_FIELD(const char*, main);
        if (mainName != nullptr) {
            strcpy(m_Main, mainName);
        }
        const char* cmdName = ENTRY_FIELD(const char*, command);
        if (cmdName != nullptr) {
            strcpy(m_Command, cmdName);
        }
        m_FanfareWin[0] = '\0';
        const char* fanfare = ENTRY_FIELD(const char*, fanfare);
        if (fanfare != nullptr) {
            strcpy(m_FanfareWin, fanfare);
        }
        partyDownBuf[0] = '\0';
        const char* fanfarePartyDown = ENTRY_FIELD(const char*, fanfarePartyDown);
        if (fanfarePartyDown != nullptr) {
            strcpy(partyDownBuf, fanfarePartyDown);
        }
        const char* suffix0 = ENTRY_FIELD(const char*, stageSuffix[0]);
        if (suffix0 != nullptr) {
            strcpy(m_StageSuffix[0], suffix0);
        } else {
            strcpy(m_StageSuffix[0], "_S");
        }
        const char* suffix1 = ENTRY_FIELD(const char*, stageSuffix[1]);
        if (suffix1 != nullptr) {
            strcpy(m_StageSuffix[1], suffix1);
        } else {
            strcpy(m_StageSuffix[1], "_M");
        }
        const char* suffix2 = ENTRY_FIELD(const char*, stageSuffix[2]);
        if (suffix2 != nullptr) {
            strcpy(m_StageSuffix[2], suffix2);
        } else {
            strcpy(m_StageSuffix[2], "_L");
        }
        const char* suffix3 = ENTRY_FIELD(const char*, stageSuffix[3]);
        if (suffix3 != nullptr) {
            strcpy(m_StageSuffix[3], suffix3);
        } else {
            strcpy(m_StageSuffix[3], "_Max");
        }
        f32 cross_fade = data::GetDefineData("BTL_BGM_CROSSFADE_TIME")->value.f;
        m_VolumeEx = 1.0f;
        m_VolumeExTarget = 1.0f;
        m_Lpf = 0.0f;
        m_LpfTarget = 0.0f;
        m_IntroVoice.clear();
        m_CommandVoice.clear();
        m_MainVoice.clear();
        m_State = STATE_PREPARE;
        m_CrossFadeTime = cross_fade;
        return;
    } while (count != 0);
#undef ENTRY_FIELD
}

/** Sets the volume of the battle music. */
void Battle::SetVolume(f32 vol, f32 fade) {
    if (m_CommandVoice.isValid()) {
        m_CommandVoice.Get<Voice>()->ApplySilent(vol, Fade(fade));
    }
    if (m_MainVoice.isValid()) {
        m_MainVoice.Get<Voice>()->ApplySilent(vol, Fade(fade));
    }
}

/**
 * Plays the voice `name` in slot `slot`, with the suffix of the battle's stage set when the
 * sound data has that variant.
 */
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

/**
 * Prepares the music `name` for the stage set the battle is on, or the plain one if that set has none,
 * and marks it as heard for the sound test.
 */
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

/** Plays the fanfare `name` beside the battle music. */
void Battle::PlayFanfare(const char* name) {
    Battle* battle = g_Battle;
    battle->m_Fanfare = battle->PlayVariant("btlFF", name);
    if (Voice* voice = battle->m_Fanfare.Get<Voice>()) {
        voice->m_Switches[2].m_On = true;
        voice->SetFlags(VOICE_FLAG_BATTLE);
    }
}

/** Stops the battle music and plays the fanfare of a won battle, if one is set. */
void Battle::PlayWinFanfare() {
    Battle* battle = g_Battle;
    if (battle->m_FanfareWin[0] != '\0') {
        battle->Stop(100.0f);
        battle->m_Fanfare = battle->PlayVariant("btlFF", battle->m_FanfareWin);
        if (Voice* voice = battle->m_Fanfare.Get<Voice>()) {
            voice->m_Switches[2].m_On = true;
            voice->SetFlags(VOICE_FLAG_BATTLE);
        }
    }
}

/**
 * Stops the battle music and plays the fanfare of a battle won while Mario's partner is down, if one is set.
 */
void Battle::PlayWinFanfarePartyDown() {
    Battle* battle = g_Battle;
    if (battle->m_FanfareWinPartyDown[0] != '\0') {
        battle->Stop(100.0f);
        battle->m_Fanfare = battle->PlayVariant("btlFF", battle->m_FanfareWinPartyDown);
        if (Voice* voice = battle->m_Fanfare.Get<Voice>()) {
            voice->m_Switches[2].m_On = true;
            voice->SetFlags(VOICE_FLAG_BATTLE);
        }
    }
}

/** Keeps the field's music and ambience settings and silences them for the battle. */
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

}  // namespace snd
