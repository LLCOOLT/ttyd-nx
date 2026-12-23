#include "snd/gogo_s.h"

#include "fake.h"

#include <math.h>
#include <string.h>

#include <algorithm>

#include "as/string.h"
#include "mem/manager.h"
#include "pouch/pouch.h"
#include "snd/battle.h"
#include "snd/custom_bgm.h"
#include "snd/data/data.h"
#include "snd/fade.h"
#include "snd/ff.h"
#include "snd/fx/final_mix_data.h"
#include "snd/fx/fx_eq.h"
#include "snd/fx/fx_fft.h"
#include "snd/fx/fx_final_mix.h"
#include "snd/fx/fx_ms_ctrl.h"
#include "snd/fx/fx_multi_bridge.h"
#include "snd/fx/fx_simple_limiter.h"
#include "snd/gobj.h"
#include "snd/group_ctrl.h"
#include "snd/listener.h"
#include "snd/manager.h"
#include "snd/pending_voice.h"
#include "snd/proxy.h"
#include "snd/slot.h"
#include "snd/snd.h"
#include "snd/sound_signal.h"
#include "snd/voice.h"
#include "sys/time/manager.h"
#include "wld/fld/gmap/gmap.h"
#include "wld/fld/manager.h"
#include "wld/fld/npc/manager.h"
#include "wld/fld/player/manager.h"
#include "wld/fld/player/player.h"
#include "snd/seq_voice.h"
#include "snd/vib_voice.h"
#include "snd/env.h"

namespace snd {

namespace env {
void ClearKeepVoices();
}  // namespace env

// The battle music (0x71025dbb90), made by GogoS::Initialize.
// Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
__attribute__((visibility("hidden"))) Battle* g_Battle;

// The game's other two sound objects (0x71025e13a8, 0x71025e1478), made by GogoS::Initialize.
Gobj* g_Gobj;
GogoSWork* g_GogoSWork;

// The music channels RefreshBGMChannels saved for ChangeBadgeBGM (0x7102546128).
std::vector<GogoS::SavedEntry> g_SavedBGMEntries;

namespace fx {
// The mono effect `handle` names (src/snd/fx/fx_sample.cpp): out of line before the link, so
// Update's handle copies are not its allocas then and its closing SetVolume stays a tail call.
FxSample* GetMonoEffect(Handle& handle);
}  // namespace fx

namespace {

// FIXME: wld::fld::maplink::Manager has no layout declared yet; these are the parts the map
// change reads: its state and the two forms of the name of the map it goes to.
struct MaplinkState {
    u8 pad_000[0x10];
    u32 m_State;  // 0x10
    u8 pad_014[0x448 - 0x14];
    std::string m_NextMapName;  // 0x448
    u8 pad_460[0x5f8 - 0x460];
    as::string m_NextMapId;  // 0x5f8
};

// The map the field changes to, or null: in the states 1, 4 and 5 the map link's id if it has
// one, else (and in the states 2 and 3) its name if it is not empty.
const char* GetNextMapName() {
    const MaplinkState* link =
        reinterpret_cast<const MaplinkState*>(wld::fld::g_Manager->m_MaplinkManager);
    u32 state = link->m_State;
    if (state <= 5) {
        u32 bit = 1u << state;
        if ((bit & 0x32) != 0) {
            if (link->m_NextMapId.c_str_or_null() != nullptr) {
                return link->m_NextMapId.c_str_or_null();
            }
        } else if ((bit & 0xc) == 0) {
            return nullptr;
        }
        const char* name = link->m_NextMapName.c_str();
        return *name != '\0' ? name : nullptr;
    }
    return nullptr;
}

// Runs `func` on every voice, sequence voice and vibration voice of every slot.
template <typename Func>
void ForEachVoice(Func func) {
    for (Slot* slot = Manager::s_Instance->m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        for (Voice* voice = slot->m_Voices.Front(); voice != nullptr; voice = voice->m_SlotNode.next) {
            func(voice);
        }
        for (SeqVoice* voice = slot->m_SeqVoices.Front(); voice != nullptr;
             voice = voice->m_SlotSubNode.next) {
            func(voice);
        }
        for (VibVoice* voice = slot->m_VibVoices.Front(); voice != nullptr;
             voice = voice->m_SlotSubNode.next) {
            func(voice);
        }
    }
}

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

// Runs `func` on every active sound signal.
template <typename Func>
void ForEachSignal(Func func) {
    for (SoundSignal* signal = Manager::s_Instance->m_ReleasedSignals.Front(); signal != nullptr;
         signal = signal->m_Node.next) {
        func(signal);
    }
}

// Moves a ramp by `frames` frames.
void AdvanceRamp(GogoS::Ramp& ramp, f32 frames) {
    if (ramp.m_Step != 0.0f) {
        ramp.m_Value += frames * ramp.m_Step;
        if (ramp.m_Step < 0.0f ? ramp.m_Value < ramp.m_Target : ramp.m_Value > ramp.m_Target) {
            ramp.m_Value = ramp.m_Target;
            ramp.m_Step = 0.0f;
        }
    }
}

// Moves the three ramps of a silence; it ends once none moves.
void AdvanceSilent(GogoS::Silent& silent, f32 frames) {
    AdvanceRamp(silent.m_BGM, frames);
    AdvanceRamp(silent.m_Amb, frames);
    AdvanceRamp(silent.m_SE, frames);
    if (silent.m_BGM.m_Step == 0.0f && silent.m_Amb.m_Step == 0.0f && silent.m_SE.m_Step == 0.0f) {
        silent.m_Active = false;
    }
}

// Starts a ramp to `target` over `fade` milliseconds.
void StartRamp(GogoS::Ramp& ramp, f32 target, f32 fade) {
    ramp.m_Target = target;
    if (fade == 0.0f) {
        ramp.m_Value = target;
        ramp.m_Step = 0.0f;
    } else {
        ramp.m_Step = (target - ramp.m_Value) / (fade / GogoS::FRAME_MSEC);
    }
}

// The mono effect behind `handle`, null when it is not one.
fx::FxSample* GetMonoFx(Handle& handle) {
    Handle copy = handle;
    return copy.DynamicCast<fx::FxSample>();
}

// The back end parameters of a mono effect.
fx::FxSample::Param* GetMonoParam(Handle& handle) {
    Handle copy = handle;
    fx::FxSample* fx = copy.DynamicCast<fx::FxSample>();
    return fx != nullptr ? fx->GetMonoTarget()->m_Param : nullptr;
}

// Sets the low-pass filter of a new mono effect: 4000 Hz, Q 0.1.
void SetupMonoFilter(Handle& handle) {
    fx::FxSample::Param* param = handle.DynamicCast<fx::FxSample>()->GetMonoTarget()->m_Param;
    param->m_Filter->m_Coef->SetType(coef::FILTER_TYPE_LPF);
    coef::Lpf* lpf = static_cast<coef::Lpf*>(param->m_Filter->m_Coef->GetFilter());
    lpf->m_Frequency = 4000;
    lpf->m_Q = 0.1f;
    lpf->m_Bandwidth = 0.0f;
    lpf->m_UseBandwidth = false;
    nn::os::LockMutex(&param->m_Mutex);
    lpf->Calc();
    nn::os::UnlockMutex(&param->m_Mutex);
}

// Both mono effects of the music take the music's rate and filter.
void ApplyMonoBGM(GogoS::Mono& mono, f32 lpf_max, bool rate) {
    Handle& first = g_GogoS->m_FxMonoBGM;
    mono.m_LpfMax = lpf_max;
    if (fx::FxSample* fx = GetMonoFx(first)) {
        if (rate) {
            fx->GetMonoTarget()->m_Param->m_Rate = mono.m_Value;
        }
        fx->GetMonoTarget()->m_Param->m_LpfMax = mono.m_LpfMax;
    }
    if (fx::FxSample* fx = GetMonoFx(g_GogoS->m_FxMonoBGM2)) {
        if (rate) {
            fx->GetMonoTarget()->m_Param->m_Rate = mono.m_Value;
            // FAKE: main's tail (the filter store, shared by both callers' paths) forms fx + 0x8b0
            // from the phi'd fx; without this the rate store's address is reused and the phi is of it.
            FAKE_VALUE(fx);
        }
        fx->GetMonoTarget()->m_Param->m_LpfMax = mono.m_LpfMax;
    }
}

// Whether the first two channels of the entry play the same music (the badge's set plays one
// piece on all of them).
bool IsMergedEntry(BGM::Entry& entry) {
    auto& first = entry.m_Channels[0].m_Voice;
    auto& second = entry.m_Channels[1].m_Voice;
    void* first_voice = first.GetPtr();
    void* second_voice = second.GetPtr();
    if (first_voice == nullptr || second_voice == nullptr) {
        return false;
    }
    const char* first_name = g_Manager->ReplaceName(entry.m_Channels[0].m_FlagName, 0);
    const char* second_name = g_Manager->ReplaceName(entry.m_Channels[1].m_FlagName, 0);
    return strcmp(first_name, second_name) == 0;
}

}  // namespace

void SilentCinemaIn(f32 fade) {
    GogoS* gogo = g_GogoS;
    if (!gogo->m_DisableSilentCinemaIn) {
        GogoS::Silent& silent = gogo->m_SilentCinema;
        silent.m_BGM.m_Target = data::GetDefineData("SND_VOLUME_CINEMA_BGM")->value.f;
        silent.m_Amb.m_Target = data::GetDefineData("SND_VOLUME_CINEMA_AMB")->value.f;
        silent.m_SE.m_Target = data::GetDefineData("SND_VOLUME_CINEMA_SE")->value.f;
        silent.Start(fade);
    }
}

void SilentHouseIn(f32 fade) {
    GogoS::Silent& silent = g_GogoS->m_SilentHouse;
    silent.m_BGM.m_Target = data::GetDefineData("SND_VOLUME_HOUSE_BGM")->value.f;
    silent.m_Amb.m_Target = data::GetDefineData("SND_VOLUME_HOUSE_AMB")->value.f;
    silent.m_SE.m_Target = data::GetDefineData("SND_VOLUME_HOUSE_SE")->value.f;
    silent.Start(fade);
}

// The members' initialisers set the silences, the mono rates and the handles.
// 0x71003c18f4
GogoS::GogoS()
    : m_SilentTalkField{false, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}},
      m_Unk284{0, 0},
      m_SilentTalkDisableBGM(false),
      m_SilentTalkBattle{false, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}},
      m_Unk2b0(),
      m_SilentCinema{false, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}},
      m_DisableSilentCinemaIn(false),
      m_DisableSilentCinemaOut(false),
      m_Unk2de(0),
      m_SilentHouse{false, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}},
      m_Unk308(),
      m_SilentPause{false, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}, {1.0f, 1.0f, 0.0f}},
      m_Unk334(),
      m_BGMVolume(1.0f),
      m_Mono(),
      m_MonoBGM(),
      m_LimiterEnabled(true),
      m_FxMSEnabled(true),
      m_FxMSEQEnabled(true),
      m_BadgeBGMPM2(false),
      m_Flag524(true),
      m_Value528(1.0f),
      m_MapChangeFadeSameCourceMode(false) {
    SetInstance(this);
}

// 0x71003c1b1c
GogoS::~GogoS() {
    delete g_GogoSWork;
    g_GogoSWork = nullptr;
    m_Work = nullptr;
    delete g_Gobj;
    g_Gobj = nullptr;
    m_Gobj = nullptr;
    Battle* battle = m_Battle;
    battle->StopAll();
    delete g_Battle;
    g_Battle = nullptr;
    m_Battle = nullptr;
    Game::s_Instance->m_GroupCtrl->UnloadCommon();
    Game::s_Instance->m_GroupCtrl->UnloadBoot();
    Game::Finalize();
    SetInstance(nullptr);
}

// 0x71003c1cc4
void GogoS::Initialize() {
    Game::Initialize();
    // The game's music player and fanfares take the place of the library's.
    bgm::Destroy();
    CustomBGM* bgm = new CustomBGM;
    bgm::SetInstance(bgm);
    m_BGM = bgm;
    ff::Destroy();
    CustomFF* ff = new CustomFF;
    ff::SetInstance(ff);
    m_FF = ff;
    Game::s_Instance->m_GroupCtrl->LoadBoot();
    g_Battle = new Battle;
    m_Battle = g_Battle;
    g_Gobj = new Gobj;
    m_Gobj = g_Gobj;
    g_GogoSWork = new GogoSWork;
    m_Work = g_GogoSWork;
}

// 0x71003c1edc
void GogoS::Finalize() {
    delete g_GogoSWork;
    g_GogoSWork = nullptr;
    m_Work = nullptr;
    delete g_Gobj;
    g_Gobj = nullptr;
    m_Gobj = nullptr;
    Battle* battle = m_Battle;
    battle->StopAll();
    delete g_Battle;
    g_Battle = nullptr;
    m_Battle = nullptr;
    Game::s_Instance->m_GroupCtrl->UnloadCommon();
    Game::s_Instance->m_GroupCtrl->UnloadBoot();
    Game::Finalize();
}

// Out of line in main (0x71003c2278), called twice from Update; defined below.
template <>
fx::FxSimpleLimiter* Handle::DynamicCast<fx::FxSimpleLimiter>();

// 0x71003c1fec
void GogoS::Update() {
    if (!m_Initialized) {
        return;
    }
    Game::Update();
    if (m_FinalMixLimiter.DynamicCast<fx::FxSimpleLimiter>() != nullptr) {
        bool enabled = m_LimiterEnabled;
        fx::FxSimpleLimiter* limiter = m_FinalMixLimiter.DynamicCast<fx::FxSimpleLimiter>();
        if (enabled) {
            limiter->Start();
        } else {
            limiter->Stop();
        }
    }
    if (fx::FxMS* ms = GetFxMS(m_FxMS)) {
        ms->m_IsBypassed = !m_FxMSEnabled;
    }
    if (fx::FxMSEQ* mseq = GetFxMSEQ(m_FxMSEQ)) {
        mseq->m_IsBypassed = !m_FxMSEQEnabled;
    }
    // The mono ramps move with the time manager's frame step.
    f32 frames = sys::time::g_TimeManager->m_Timers[1].m_Rate;
    if (m_Mono.m_Step != 0.0f) {
        m_Mono.m_Value += frames * m_Mono.m_Step;
        if (m_Mono.m_Step < 0.0f ? m_Mono.m_Value < m_Mono.m_Target : m_Mono.m_Value > m_Mono.m_Target) {
            m_Mono.m_Value = m_Mono.m_Target;
            m_Mono.m_Step = 0.0f;
        }
        if (fx::FxSample* fx = fx::GetMonoEffect(g_GogoS->m_FxMono)) {
            fx->GetMonoTarget()->m_Param->m_Rate = m_Mono.m_Value;
        }
    }
    if (m_MonoBGM.m_Step != 0.0f) {
        m_MonoBGM.m_Value += frames * m_MonoBGM.m_Step;
        if (m_MonoBGM.m_Step < 0.0f ? m_MonoBGM.m_Value < m_MonoBGM.m_Target : m_MonoBGM.m_Value > m_MonoBGM.m_Target) {
            m_MonoBGM.m_Value = m_MonoBGM.m_Target;
            m_MonoBGM.m_Step = 0.0f;
        }
        if (fx::FxSample* fx = fx::GetMonoEffect(g_GogoS->m_FxMonoBGM)) {
            fx->GetMonoTarget()->m_Param->m_Rate = m_MonoBGM.m_Value;
        }
        if (fx::FxSample* fx = fx::GetMonoEffect(g_GogoS->m_FxMonoBGM2)) {
            fx->GetMonoTarget()->m_Param->m_Rate = m_MonoBGM.m_Value;
        }
    }
    m_Battle->Update();
    if (m_Gobj->m_Enabled) {
        m_Gobj->Update();
    }
    m_Work->Update();
    const char* course = pouch::g_PouchData->courseName.c_str();
    m_IsWinCourse = strcmp(course, "win") == 0 || strcmp(course, "mri") == 0;
    // Mario's own voice is silent while he is Shadow Mario (the kagemario mode).
    slot::SetVolume("SE_Voice_Player", pouch::g_PouchData->kagemarioMode ? 0.0f : 1.0f, 0.0f);
}

// 0x71003c259c
void GogoS::UpdateEnv() {
    if (!m_Initialized) {
        return;
    }
    Game::UpdateEnv();
    if (m_SilentPause.m_Active) {
        AdvanceRamp(m_SilentPause.m_BGM, GetPlaySpeed());
        if (m_SilentPause.m_BGM.m_Step == 0.0f) {
            m_SilentPause.m_Active = false;
        }
    }
    if (m_SilentHouse.m_Active) {
        AdvanceSilent(m_SilentHouse, GetPlaySpeed());
    }
    if (m_SilentCinema.m_Active) {
        AdvanceSilent(m_SilentCinema, GetPlaySpeed());
    }
    if (m_SilentTalkField.m_Active) {
        AdvanceSilent(m_SilentTalkField, GetPlaySpeed());
    }
    if (m_SilentTalkBattle.m_Active) {
        AdvanceSilent(m_SilentTalkBattle, GetPlaySpeed());
    }

    wld::fld::Manager* field = wld::fld::g_Manager;
    bool inField = !field->m_InBattle && static_cast<s32>(field->m_NpcManager->m_BattleEntries.size()) <= 0 &&
                   !field->m_BattleStarting && !pouch::g_PouchData->gameoverNoCheck;
    if (inField) {
        // In the field the quietest of the talk, the cinematic, the house and the pause rules.
        f32 bgm = fminf(m_SilentTalkField.m_BGM.m_Value, 1.0f);
        bgm = (bgm > m_SilentCinema.m_BGM.m_Value) ? m_SilentCinema.m_BGM.m_Value : bgm;
        bgm = (bgm > m_SilentHouse.m_BGM.m_Value) ? m_SilentHouse.m_BGM.m_Value : bgm;
        bgm = (bgm > m_SilentPause.m_BGM.m_Value) ? m_SilentPause.m_BGM.m_Value : bgm;
        m_BGMVolume = bgm;
        f32 amb = fminf(m_SilentTalkField.m_Amb.m_Value, 1.0f);
        amb = (amb > m_SilentCinema.m_Amb.m_Value) ? m_SilentCinema.m_Amb.m_Value : amb;
        amb = (amb > m_SilentHouse.m_Amb.m_Value) ? m_SilentHouse.m_Amb.m_Value : amb;
        f32 se = fminf(m_SilentTalkField.m_SE.m_Value, 1.0f);
        se = (se > m_SilentCinema.m_SE.m_Value) ? m_SilentCinema.m_SE.m_Value : se;
        se = (se > m_SilentHouse.m_SE.m_Value) ? m_SilentHouse.m_SE.m_Value : se;
        for (Slot* slot = Manager::s_Instance->m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
            for (Voice* voice = slot->m_Voices.Front(); voice != nullptr; voice = voice->m_SlotNode.next) {
                if (m_SilentPause.m_BGM.m_Value <= m_BGMVolume) {
                    if (voice->IsFlags(1)) {
                        if (strcmp(voice->m_Slot.Get<Slot>()->GetName(), "BGM_Special") != 0) {
                            voice->ApplyPauseVolume(m_SilentPause.m_BGM.m_Value, 0.0f);
                        }
                        continue;
                    }
                    if (!voice->IsOption(0xc)) {
                        continue;
                    }
                    f32 volume;
                    if (voice->IsFlags(8) || voice->IsFlags(0x10)) {
                        volume = amb;
                    } else if (!voice->IsFlags(1) || !m_SilentTalkDisableBGM) {
                        if (strcmp(voice->m_Slot.Get<Slot>()->GetName(), "BGM_Special") == 0) {
                            continue;
                        }
                        volume = se;
                    } else {
                        continue;
                    }
                    voice->ApplyPauseVolume(volume, 0.0f);
                } else {
                    bool opt = voice->IsOption(0xc);
                    bool music = voice->IsFlags(1);
                    if (!opt) {
                        if (music && strcmp(voice->m_Slot.Get<Slot>()->GetName(), "BGM_Special") != 0) {
                            voice->ApplyPauseVolume(m_SilentPause.m_BGM.m_Value, 0.0f);
                        }
                        continue;
                    }
                    f32 volume;
                    if (music) {
                        if (m_SilentTalkDisableBGM ||
                            strcmp(voice->m_Slot.Get<Slot>()->GetName(), "BGM_Special") == 0) {
                            continue;
                        }
                        volume = bgm;
                    } else if (voice->IsFlags(8) || voice->IsFlags(0x10)) {
                        volume = amb;
                    } else {
                        volume = se;
                    }
                    voice->ApplyPauseVolume(volume, 0.0f);
                }
            }
            for (SeqVoice* voice = slot->m_SeqVoices.Front(); voice != nullptr;
                 voice = voice->m_SlotSubNode.next) {
                if (!voice->IsOption(0xc)) {
                    continue;
                }
                f32 volume;
                if (voice->IsFlags(1)) {
                    if (strcmp(voice->m_Slot.Get<Slot>()->GetName(), "BGM_Special") == 0) {
                        continue;
                    }
                    volume = bgm;
                } else if (voice->IsFlags(8) || voice->IsFlags(0x10)) {
                    volume = amb;
                } else {
                    volume = se;
                }
                voice->ApplyPauseVolume(volume, 0.0f);
            }
            for (VibVoice* voice = slot->m_VibVoices.Front(); voice != nullptr;
                 voice = voice->m_SlotSubNode.next) {
                if (!voice->IsOption(0xc)) {
                    continue;
                }
                f32 volume;
                if (voice->IsFlags(1)) {
                    if (strcmp(voice->m_Slot.Get<Slot>()->GetName(), "BGM_Special") == 0) {
                        continue;
                    }
                    volume = bgm;
                } else if (voice->IsFlags(8) || voice->IsFlags(0x10)) {
                    volume = amb;
                } else {
                    volume = se;
                }
                voice->ApplyPauseVolume(volume, 0.0f);
            }
        }
    } else {
        // In a battle only the battle's voices (flag 4) take the battle's talk.
        f32 bgm = m_SilentTalkBattle.m_BGM.m_Value;
        f32 amb = m_SilentTalkBattle.m_Amb.m_Value;
        f32 se = m_SilentTalkBattle.m_SE.m_Value;
        ForEachVoice([&](Voice* voice) {
            if (!voice->IsOption(0xc) || !voice->IsFlags(4)) {
                return;
            }
            f32 volume;
            if (voice->IsFlags(1)) {
                volume = bgm;
            } else if (voice->IsFlags(8) || voice->IsFlags(0x10)) {
                volume = amb;
            } else {
                volume = se;
            }
            voice->ApplyPauseVolume(volume, 0.0f);
        });
    }
}

// 0x71003c31b8
void GogoS::ReleaseMap() {
    m_Gobj->Clear();
    g_Manager->m_MoonMode = 0;
    // The music's and the ambience's slots keep their volume and filter over the field's reset.
    f32 bgmVolume = slot::GetVolume("BGM");
    f32 bgmLpf = slot::GetLPF("BGM");
    f32 outsideVolume = slot::GetVolume("AMB_Room_Outside");
    f32 outsideLpf = slot::GetLPF("AMB_Room_Outside");
    f32 insideVolume = slot::GetVolume("AMB_Room_Inside");
    f32 insideLpf = slot::GetLPF("AMB_Room_Inside");
    f32 distantLpf = slot::GetLPF("DistantView_BGM");
    snd::ResetField();
    m_MapChangeFadeSameCourceMode = false;
    slot::SetVolume("BGM", bgmVolume, 0.0f);
    slot::SetLPF("BGM", bgmLpf, 0.0f);
    slot::SetVolume("AMB_Room_Outside", outsideVolume, 0.0f);
    slot::SetLPF("AMB_Room_Outside", outsideLpf, 0.0f);
    slot::SetVolume("AMB_Room_Inside", insideVolume, 0.0f);
    slot::SetLPF("AMB_Room_Inside", insideLpf, 0.0f);
    slot::SetLPF("DistantView_BGM", distantLpf, 0.0f);
}

// 0x71003c3304
// FAKE: noinline: main keeps it out of line from wld::fld::Manager::exitMap.
__attribute__((noinline)) void GogoS::Reset() {
    GogoSWork* work = m_Work;
    for (GogoSWork::Entry& entry : work->m_Entries) {
        entry.m_State = 0;
    }
    work->m_Count = 0;
    ResumeMenuOut(0.0f);
    ResumeWorldOut(0.0f);
    m_SilentTalkField.SetTargets(1.0f);
    m_SilentTalkDisableBGM = false;
    m_SilentTalkField.Start(0.0f);
    m_SilentTalkBattle.SetTargets(1.0f);
    m_SilentTalkBattle.Start(0.0f);
    m_SilentCinema.SetTargets(1.0f);
    m_DisableSilentCinemaOut = false;
    m_SilentCinema.Start(0.0f);
    m_SilentHouse.m_BGM.m_Target = 1.0f;
    m_SilentHouse.m_BGM.m_Value = 1.0f;
    m_SilentHouse.m_Amb.m_Target = 1.0f;
    m_SilentHouse.m_SE.m_Target = 1.0f;
    m_SilentHouse.m_Amb.m_Value = 1.0f;
    m_SilentHouse.m_SE.m_Value = 1.0f;
    m_SilentHouse.m_BGM.m_Step = 0.0f;
    m_SilentHouse.m_Amb.m_Step = 0.0f;
    m_SilentHouse.m_SE.m_Step = 0.0f;
    m_SilentHouse.m_Active = true;
    env::ClearKeepVoices();
    GetBGM()->m_TrainEnabled = false;
    bgm::DisableTrain();
    ResumeListener();
    m_DisposName.assign("");
}

// 0x71003c3444
void GogoS::ResumeMenuOut(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    ForEachVoice([&](Voice* voice) {
        if (!voice->IsFlags(1)) {
            voice->ResumePause(fade);
        }
    });
    ForEachSignal([](SoundSignal* signal) { SoundSignal::Resume(signal); });
    m_Wind->ResumePause(fade);
    StartRamp(m_SilentPause.m_BGM, 1.0f, fade);
    m_SilentPause.m_Active = true;
}

// 0x71003c35e4
void GogoS::ResumeWorldOut(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    Slot* pauseSlot = m_PauseSlot.Get<Slot>();
    ForEachVoice([&](Voice* voice) {
        if (voice->IsFlags(1) || voice->IsFlags(8) || voice->IsFlags(0x10) || voice->IsFlags(0x20)) {
            return;
        }
        if (voice->m_Slot.Get<Slot>() != pauseSlot) {
            voice->ResumePause(fade);
        }
    });
    ForEachSignal([](SoundSignal* signal) { SoundSignal::Resume(signal); });
    StartRamp(m_SilentPause.m_BGM, 1.0f, fade);
    m_SilentPause.m_Active = true;
}

// 0x71003c38c0
void GogoS::ExitField(f32 fade) {
    if (GetBGM()->IsActiveTimer()) {
        GetBGM()->StopTimer(500.0f);
    }
    if (!m_CheckStopBGM) {
        return;
    }
    // The music goes on when the next map plays the same.
    if (const char* next = GetNextMapName()) {
        const data::DisposData* dispos = data::GetDisposData(next);
        if (dispos != nullptr && dispos->bgm[0] != nullptr) {
            const char* current = GetBGM()->GetCurrentBGM();
            if (current != nullptr && strcmp(dispos->bgm[0], current) == 0) {
                return;
            }
        }
    }
    GetBGM()->Clear(fade);
}

// 0x71003c39d4
void GogoS::ExitFieldSE(f32 fade) {
    // Within one course the ambience changes over its own length in that mode.
    if (m_MapChangeFadeSameCourceMode) {
        if (const char* next = GetNextMapName()) {
            if (const wld::fld::gmap::MapData* map = wld::fld::gmap::FindMapData(next, "")) {
                if (strcmp(pouch::g_PouchData->courseName.c_str(), map->m_CourseId) == 0) {
                    fade = data::GetDefineData("SND_FADE_CHANGEMAP_SAME_AMB")->value.f;
                }
            }
        }
    }
    Game::ExitFieldSE(fade);
    slot::SetVolume("AMB_Outdoor", 0.0f, fade);
    slot::SetVolume("AMB_Indoor", 0.0f, fade);
    slot::SetVolume("SE_Group", 0.0f, fade);
    slot::SetVolume("SE_Vib", 0.0f, fade);
}

// 0x71003c3b2c
void GogoS::PauseFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    ForEachVoice([&](Voice* voice) {
        if (!voice->IsFlags(1) && !voice->IsFlags(4) && !voice->IsOption(0xf)) {
            voice->Pause(fade, false);
        }
    });
    ForEachSignal([](SoundSignal* signal) { SoundSignal::Pause(signal); });
}

// 0x71003c3cf8
void GogoS::StopFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) {
        return !voice->IsFlags(1) && !voice->IsFlags(4) && !voice->IsPaused();
    });
}

// 0x71003c3ef4
void GogoS::StopBattleSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) {
        return !voice->IsFlags(1) && voice->IsFlags(4) && !voice->IsPaused();
    });
}

// 0x71003c40f0
void GogoS::ResumeFieldSE(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    ForEachVoice([&](Voice* voice) {
        if (!voice->IsFlags(1) && !voice->IsFlags(4)) {
            voice->ResumePause(fade);
        }
    });
    ForEachSignal([](SoundSignal* signal) { SoundSignal::Resume(signal); });
}

// Not while a battle runs, NPCs wait to enter one, one starts or the pouch flag at 0x49a5 is set.
// FIXME: 0x49a5 is PouchData::gameoverNoCheck by the current layout; a battle flag seems likelier.
// 0x71003c4280
void GogoS::SetFieldListener(f32 x, f32 y, f32 z, f32 dir) {
    wld::fld::Manager* field = wld::fld::g_Manager;
    if (field == nullptr || field->m_InBattle || static_cast<s32>(field->m_NpcManager->m_BattleEntries.size()) > 0 ||
        field->m_BattleStarting || pouch::g_PouchData->gameoverNoCheck) {
        return;
    }
    Game::SetListener(x, y, z, dir);
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario != nullptr) {
        snd::SetPlayerPos(mario->m_Position.GetX(), mario->m_Position.GetY(), mario->m_Position.GetZ());
    } else {
        snd::SetPlayerPos(x, y, z);
    }
}

// Out of line in main (0x71003c70dc), called from Setup; defined below.
template <>
fx::FxFinalMix* Handle::DynamicCast<fx::FxFinalMix>();

// 0x71003c434c
void GogoS::Setup() {
    if (Manager::s_Instance->IsDisabled()) {
        return;
    }
    m_FinalMixBridge = Manager::s_Instance->CreateFinalMixMultiBridge("FxMultiBridgeFinalMix", 6, 6, 4);
    m_BridgeAuxE = Manager::s_Instance->CreateFxMultiBridge("FxMultiBridgeAuxE", 4, 4, 0, 6, 4);
    m_BridgeAuxD = Manager::s_Instance->CreateFxMultiBridge("FxMultiBridgeAuxD", 4, 3, 0, 6, 4);
    m_BridgeAuxC = Manager::s_Instance->CreateFxMultiBridge("FxMultiBridgeAuxC", 4, 2, 0, 6, 6);
    m_BridgeMain = Manager::s_Instance->CreateAuxFxMultiBridge("FxMultiBridgeMain", 4, 0, 0, 6, 2);
    m_FxMS = Manager::s_Instance->CreateFxMS("FxMS", 4, 2, 0, 6, true);
    m_FxMSCtrl = Manager::s_Instance->CreateFxMSCtrl("FxMSCtrl", m_FxMS, 4, 4, 0, 6, true);
    m_FxMSEQ = Manager::s_Instance->CreateFxMSEQ("FxMSEQ", 4, 3, 0, 6, true);
    m_FxEQ = Manager::s_Instance->CreateFxEQ("FxEQ", 4, 2, 0, 6, true);
    m_FxEQ2 = Manager::s_Instance->CreateFxEQ("FxEQ2", 4, 3, 0, 6, true);
    m_FxFFT = Manager::s_Instance->CreateFxFFT("FxFFT", m_FxEQ, m_FxEQ2, 4, 4, 0, 6, true);
    m_FinalMix = Manager::s_Instance->CreateFinalMixFx("FxFinalMix", 6, 6, true);
    m_FinalMixLimiter = Manager::s_Instance->CreateFinalMixSimpleLimiter("FxSimpleLimiter", 6, 6, true);
    m_FxMuteAuxE = Manager::s_Instance->CreateFxMute("FxMuteAuxE", 4, 4, 0, 6, true);
    m_FxSpeaker = Manager::s_Instance->CreateFxSpeaker("FxSpeaker", 4, 2, 0, 6, true);

    // The three mono effects, each with its low-pass filter at 4000 Hz. The effects are made through
    // the library's instance, the samples get the game's manager pointer (read before each allocation).
    Manager* sampleManager = g_Manager;
    fx::FxSample* mono = new (g_ProxyMem->Alloc(sizeof(fx::FxSample), 0x20)) fx::FxSample(sampleManager, "mono", 4, 6);
    m_FxMono = Manager::s_Instance->AddAuxFx(mono, 0, 0, true);
    SetupMonoFilter(m_FxMono);
    sampleManager = g_Manager;
    mono = new (g_ProxyMem->Alloc(sizeof(fx::FxSample), 0x20)) fx::FxSample(sampleManager, "mono_bgm", 4, 6);
    m_FxMonoBGM = Manager::s_Instance->AddFx(mono, 2, 0, true);
    SetupMonoFilter(m_FxMonoBGM);
    sampleManager = g_Manager;
    mono = new (g_ProxyMem->Alloc(sizeof(fx::FxSample), 0x20)) fx::FxSample(sampleManager, "mono_bgm2", 4, 6);
    m_FxMonoBGM2 = Manager::s_Instance->AddFx(mono, 3, 0, true);
    SetupMonoFilter(m_FxMonoBGM2);

    GetFxMS(m_FxMS)->SetData("FXMS");
    m_FxMSCtrl.DynamicCast<fx::FxMSCtrl>()->SetThreshold(-40);
    GetFxMSEQ(m_FxMSEQ)->SetData("FXMSEQ");
    ChangeFxEQ("FXEQ");
    m_FinalMix.DynamicCast<fx::FxFinalMix>()->SetData("Common");
    Manager::s_Instance->GetListenerHandle(-1).Get<Listener>()->SetSurround("DEFAULT_FIELD");
    m_Surround = data::GetSurroundData("DEFAULT_FIELD");
    SetSurround(data::GetSurroundData("VIBRATION_FIELD"));
    m_VibrationSurround = data::GetSurroundData("VIBRATION_FIELD");
    SetupEffect("None");

    // What each bridge carries.
    m_FinalMixBridge.DynamicCast<fx::FxMultiBridge>()->Add(m_FinalMix);
    m_FinalMixBridge.DynamicCast<fx::FxMultiBridge>()->Add(m_FinalMixLimiter);
    m_BridgeAuxE.DynamicCast<fx::FxMultiBridge>()->Add(m_OtherFx3d0[2]);
    m_BridgeAuxE.DynamicCast<fx::FxMultiBridge>()->Add(m_FxMSCtrl);
    m_BridgeAuxE.DynamicCast<fx::FxMultiBridge>()->Add(m_FxFFT);
    m_BridgeAuxE.DynamicCast<fx::FxMultiBridge>()->Add(m_FxMuteAuxE);
    m_BridgeAuxD.DynamicCast<fx::FxMultiBridge>()->Add(m_FxEQ2);
    m_BridgeAuxD.DynamicCast<fx::FxMultiBridge>()->Add(m_FxMSEQ);
    m_BridgeAuxD.DynamicCast<fx::FxMultiBridge>()->Add(m_FxMonoBGM2);
    m_BridgeAuxC.DynamicCast<fx::FxMultiBridge>()->Add(m_FxEQ);
    m_BridgeAuxC.DynamicCast<fx::FxMultiBridge>()->Add(m_FxMS);
    m_BridgeAuxC.DynamicCast<fx::FxMultiBridge>()->Add(m_FxMonoBGM);
    m_BridgeAuxC.DynamicCast<fx::FxMultiBridge>()->Add(m_FxSpeaker);
    m_BridgeMain.DynamicCast<fx::FxMultiBridge>()->Add(m_FxMono);
}

// 0x71003c4db4
void GogoS::ChangeFxEQ(const char* id) {
    const data::FinalMixData* data = data::FindFinalMixData(id);
    if (data == nullptr) {
        return;
    }
    const data::FinalMixData* prev = m_FinalMixData;
    if (prev == nullptr || strcmp(prev->name, data->name) != 0) {
        m_PrevFinalMixData = prev;
        m_FinalMixData = data;
        m_FxEQ.DynamicCast<fx::FxEQ>()->SetData(id);
        m_FxEQ2.DynamicCast<fx::FxEQ>()->SetData(id);
        m_FxFFT.DynamicCast<fx::FxFFT>()->Apply();
        return;
    }
    m_PrevFinalMixData = prev;
    m_FinalMixData = data;
}

// 0x71003c4f80
void GogoS::SetMonoBgmEffectParam(f32 rate, f32 lpf_max, f32 fade) {
    Mono& mono = m_MonoBGM;
    if (fade == 0.0f) {
        mono.m_Value = rate;
        mono.m_BgmTarget = rate;
        mono.m_Target = rate > mono.m_PeraTarget ? rate : mono.m_PeraTarget;
        mono.m_Step = 0.0f;
        ApplyMonoBGM(mono, lpf_max, true);
    } else {
        mono.m_BgmTarget = rate;
        mono.m_Target = rate > mono.m_PeraTarget ? rate : mono.m_PeraTarget;
        mono.m_Step = (mono.m_Target - mono.m_Value) / (fade / FRAME_MSEC);
        ApplyMonoBGM(mono, lpf_max, false);
    }
}

// 0x71003c50f8
void GogoS::SetMonoPeraEffectParam(f32 rate, f32 lpf_max, f32 fade) {
    Mono& mono = m_MonoBGM;
    if (fade == 0.0f) {
        mono.m_Value = rate;
        mono.m_PeraTarget = rate;
        mono.m_Target = mono.m_BgmTarget > rate ? mono.m_BgmTarget : rate;
        mono.m_Step = 0.0f;
        ApplyMonoBGM(mono, lpf_max, true);
    } else {
        mono.m_PeraTarget = rate;
        mono.m_Target = mono.m_BgmTarget > rate ? mono.m_BgmTarget : rate;
        mono.m_Step = (mono.m_Target - mono.m_Value) / (fade / FRAME_MSEC);
        ApplyMonoBGM(mono, lpf_max, false);
    }
}

static inline BGM::Entry* TopEntry(CustomBGM* bgm);

// 0x71003c5270
void GogoS::SetVolumeForCrossFade(s32 ch, f32 vol, f32 fade) {
    CustomBGM* bgm = GetBGM();
    if (m_BadgeBGMPM2 && bgm->m_Stack.size() != 0) {
        BGM::Entry& entry = *TopEntry(bgm);
        if (IsMergedEntry(entry)) {
            // The first channel plays them all at the loudest volume asked for.
            // FAKE: byte offset from the entry, as in SetTrackVolume: GetChannel(ch) folds into the
            // vector's end pointer where main indexes from the entry's register.
            reinterpret_cast<BGM::Channel*>(reinterpret_cast<u8*>(&entry) + static_cast<u32>(ch) * sizeof(BGM::Channel))->m_Volume = vol;
            f32 loudest = entry.m_Channels[0].m_Voice.GetPtr() != nullptr
                              ? fmaxf(entry.m_Channels[0].m_Volume, 0.0f)
                              : 0.0f;
            for (s32 i = 1; i < BGM::CHANNEL_COUNT; i++) {
                if (Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>()) {
                    loudest = entry.m_Channels[i].m_Volume > loudest ? entry.m_Channels[i].m_Volume : loudest;
                    static_cast<Param*>(voice)->SetVolume(0.0f, Fade(0.0f));
                }
            }
            if (Voice* voice = entry.m_Channels[0].m_Voice.Get<Voice>()) {
                static_cast<Param*>(voice)->SetVolume(loudest, Fade(fade));
            }
            return;
        }
    }
    bgm::SetVolume(ch, vol, fade);
}

// 0x71003c5544
f32 GogoS::GetVolumeForCrossFade(s32 ch) {
    CustomBGM* bgm = GetBGM();
    if (m_BadgeBGMPM2) {
        if (bgm->m_Stack.size() == 0) {
            return 0.0f;
        }
        BGM::Entry& entry = bgm->m_Stack.back();
        if (IsMergedEntry(entry)) {
            return entry.GetChannel(ch).m_Volume;
        }
    }
    return bgm::GetVolume(ch);
}

// 0x71003c560c
void GogoS::MergeChannels(BGM::Entry& entry, f32 fade) {
    if (!IsMergedEntry(entry)) {
        return;
    }
    f32 loudest = entry.m_Channels[0].m_Voice.GetPtr() != nullptr ? fmaxf(entry.m_Channels[0].m_Volume, 0.0f)
                                                                  : 0.0f;
    for (s32 i = 1; i < BGM::CHANNEL_COUNT; i++) {
        if (Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>()) {
            loudest = entry.m_Channels[i].m_Volume > loudest ? entry.m_Channels[i].m_Volume : loudest;
            static_cast<Param*>(voice)->SetVolume(0.0f, Fade(0.0f));
        }
    }
    if (Voice* voice = entry.m_Channels[0].m_Voice.Get<Voice>()) {
        static_cast<Param*>(voice)->SetVolume(loudest, Fade(fade));
    }
}

// The music's top entry as a pointer: a reference from `back()` is dereferenceable, which lets the
// first channel's volume be read before its voice test (a select where main branches).
static inline BGM::Entry* TopEntry(CustomBGM* bgm) {
    return &bgm->m_Stack.back();
}

// 0x71003c5868
void GogoS::SetTrackVolume(s32 ch, f32 vol, f32 fade) {
    // FAKE: register hint: main keeps `ch` in x20 and the second channel in x21.
    FAKE_VALUE(ch);
    if (!m_BadgeBGMPM2 || GetBGM()->m_Stack.size() == 0) {
        GetBGM()->BGM::SetTrackVolume(ch, vol, fade);
        return;
    }
    {
        BGM::Entry& entry = *TopEntry(GetBGM());
        if (IsMergedEntry(entry)) {
            // FAKE: byte offset: main indexes the channel from the entry's register (`umaddl` on x19,
            // `str [x8, #0x58]`); `entry.GetChannel(ch)` folds into the end pointer.
            reinterpret_cast<BGM::Channel*>(reinterpret_cast<u8*>(entry.m_Channels) +
                                            static_cast<u32>(ch) * sizeof(BGM::Channel))
                ->m_TrackVolume = vol;
            f32 loudest = entry.m_Channels[0].m_Voice.GetPtr() != nullptr
                              ? fmaxf(entry.m_Channels[0].m_TrackVolume, 0.0f)
                              : 0.0f;
            for (s32 i = 1; i < BGM::CHANNEL_COUNT; i++) {
                if (Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>()) {
                    loudest = entry.m_Channels[i].m_TrackVolume > loudest ? entry.m_Channels[i].m_TrackVolume : loudest;
                    static_cast<Param*>(voice)->SetVolumeEx(0.0f, 0.0f);
                }
            }
            if (Voice* voice = entry.m_Channels[0].m_Voice.Get<Voice>()) {
                static_cast<Param*>(voice)->SetVolumeEx(loudest, fade);
            }
            return;
        }
    }
    // Main reads the BGM again here (after the merge test's calls, and on the paths without them).
    GetBGM()->BGM::SetTrackVolume(ch, vol, fade);
}

// 0x71003c5ac0
void GogoS::PauseMenuIn(f32 fade, f32 bgm_vol) {
    if (!m_Initialized) {
        return;
    }
    ForEachVoice([&](Voice* voice) {
        if (!voice->IsFlags(1)) {
            voice->Pause(fade, false);
        }
    });
    ForEachSignal([](SoundSignal* signal) { SoundSignal::Pause(signal); });
    m_Wind->Pause(fade);
    StartRamp(m_SilentPause.m_BGM, bgm_vol, fade);
    m_SilentPause.m_Active = true;
}

// 0x71003c5c68
void GogoS::PauseWorldIn(f32 fade, f32 bgm_vol, f32 bgm_fade) {
    if (!m_Initialized) {
        return;
    }
    Slot* pauseSlot = m_PauseSlot.Get<Slot>();
    ForEachVoice([&](Voice* voice) {
        if (voice->IsFlags(1) || voice->IsFlags(8) || voice->IsFlags(0x10) || voice->IsFlags(0x20)) {
            return;
        }
        if (voice->m_Slot.Get<Slot>() != pauseSlot) {
            voice->Pause(fade, false);
        }
    });
    ForEachSignal([](SoundSignal* signal) { SoundSignal::Pause(signal); });
    StartRamp(m_SilentPause.m_BGM, bgm_vol, bgm_fade);
    m_SilentPause.m_Active = true;
}

// 0x71003c5f58
void GogoS::StopAfterSkip(f32 fade) {
    if (!m_Initialized) {
        return;
    }
    StopVoicesIf(fade, false, [](Voice* voice) {
        return !voice->IsFlags(1) && !voice->IsFlags(8) && !voice->IsFlags(0x10);
    });
}

// 0x71003c6160
void GogoS::RefreshBGMChannels() {
    CustomBGM* bgm = GetBGM();
    if (bgm->m_Stack.size() == 0) {
        return;
    }
    // Keep every entry of the music's stack: its channels' music, volumes and filters.
    g_SavedBGMEntries.clear();
    g_SavedBGMEntries.shrink_to_fit();
    for (BGM::Entry& entry : bgm->m_Stack) {
        SavedEntry saved;
        for (s32 i = 0; i < BGM::CHANNEL_COUNT; i++) {
            BGM::Channel& channel = entry.m_Channels[i];
            SavedChannel& out = saved.m_Channels[i];
            strcpy(out.m_FlagName, channel.m_FlagName);
            Voice* voice = channel.m_Voice.Get<Voice>();
            if (voice != nullptr) {
                out.m_Volume = channel.m_Volume;
                out.m_TrackVolume = channel.m_TrackVolume;
                out.m_Lpf = static_cast<Param*>(voice)->GetLpf();
                out.m_Active = true;
            } else {
                out.m_Active = false;
            }
        }
        saved.m_Muted = entry.m_IsMutedForFF || entry.m_IsMuted;
        saved.m_Paused = entry.m_IsPaused || entry.m_IsPaused2;
        g_SavedBGMEntries.push_back(saved);
    }
    // The playing voices pause out.
    f32 fade = data::GetDefineData("SND_FADE_CHANGE_BADGE_BGM_OUT")->value.f;
    for (BGM::Entry& entry : bgm->m_Stack) {
        for (s32 i = 0; i < BGM::CHANNEL_COUNT; i++) {
            Voice* voice = entry.m_Channels[i].m_Voice.Get<Voice>();
            if (voice != nullptr && !voice->IsMuted() && !voice->IsPaused()) {
                voice->Pause(fade, false);
            }
        }
    }
}

// 0x71003c6828
void GogoS::ChangeBadgeBGM() {
    CustomBGM* bgm = GetBGM();
    if (bgm->m_Stack.size() == 0) {
        return;
    }
    f32 fade = data::GetDefineData("SND_FADE_CHANGE_BADGE_BGM")->value.f;
    s32 index = 0;
    for (BGM::Entry& entry : bgm->m_Stack) {
        SavedEntry& saved = g_SavedBGMEntries[index];
        for (s32 i = 0; i < BGM::CHANNEL_COUNT; i++) {
            SavedChannel& channel = saved.m_Channels[i];
            Handle& handle = entry.m_Channels[i].m_Voice;
            if (!channel.m_Active) {
                continue;
            }
            // The music is prepared again under the badge's names, in the channel's place.
            if (handle.isValid()) {
                handle.Get<Voice>()->Kill();
            }
            handle = se::Prepare("BGM", channel.m_FlagName, Fade(fade), 0.0f, 1.0f, 0, 0x10001, 0);
            Voice* voice = handle.Get<Voice>();
            if (voice == nullptr) {
                continue;
            }
            voice->SetFlags(1);
            static_cast<Param*>(voice)->SetVolume(channel.m_Volume, Fade(0.0f));
            static_cast<Param*>(voice)->SetVolumeEx(channel.m_TrackVolume, 0.0f);
            static_cast<Param*>(voice)->SetLpf(channel.m_Lpf, 0.0f);
            if (saved.m_Muted) {
                voice->Mute(0.0f, false);
            } else if (saved.m_Paused) {
                voice->Pause(0.0f, false);
            }
            // GetBGM() again: main reloads the music player for the list.
            PushPendingVoice(GetBGM()->m_PendingVoices, voice, channel.m_FlagName);
        }
        MergeChannels(entry, fade);
        entry.m_StartOnPrepared = true;
        index++;
    }
}

// 0x71003c30bc
void GogoS::PrepareField() {
    snd::PrepareField();
    m_Gobj->Prepare();
    // Mario takes the sound trigger and action set of the map's disposition.
    wld::fld::player::Player* mario = wld::fld::g_Manager->m_PlayerManager->find("mario");
    if (mario != nullptr) {
        const char* map = pouch::g_PouchData->mapName.c_str();
        const data::DisposData* dispos = map != nullptr ? data::GetDisposData(map) : nullptr;
        if (dispos != nullptr) {
            if (dispos->playerTrigger != nullptr) {
                mario->m_SoundTrigger = CreateSoundTrigger(dispos->playerTrigger);
            }
            if (dispos->playerActionSet != nullptr) {
                mario->m_SoundAction = CreateSoundAction(dispos->playerActionSet);
            }
        }
    }
    m_PauseSlot = g_Manager->GetSlotHandle("SE_Special");
}

// 0x71003c6e84
const char* Game::GetBGMSlotName() { return "BGM_Master"; }

// 0x71003c6e90
const char* Game::GetFFSlotName() { return "FF_Master"; }

// 0x71003c6e9c
const char* Game::GetSESlotName() { return "SE_Master"; }

// 0x71003c6ea8
const char* Game::GetAmbSlotName() { return "AMB_Master"; }

// 0x71003c2278
template <>
fx::FxSimpleLimiter* Handle::DynamicCast<fx::FxSimpleLimiter>() {
    if (GetPtr() == nullptr) {
        return nullptr;
    }
    if (!Get<fx::FxSimpleLimiter>()->GetRuntimeTypeInfo()->IsDerivedFrom(fx::FxSimpleLimiter::GetRuntimeTypeInfoStatic())) {
        return nullptr;
    }
    return Get<fx::FxSimpleLimiter>();
}

// 0x71003c70dc
template <>
fx::FxFinalMix* Handle::DynamicCast<fx::FxFinalMix>() {
    if (GetPtr() == nullptr) {
        return nullptr;
    }
    if (!Get<fx::FxFinalMix>()->GetRuntimeTypeInfo()->IsDerivedFrom(fx::FxFinalMix::GetRuntimeTypeInfoStatic())) {
        return nullptr;
    }
    return Get<fx::FxFinalMix>();
}

// 0x71003c2384
fx::FxMS* GogoS::GetFxMS(Handle& handle) {
    if (handle.GetPtr() == nullptr) {
        return nullptr;
    }
    if (!handle.Get<fx::FxMS>()->GetRuntimeTypeInfo()->IsDerivedFrom(fx::FxMS::GetRuntimeTypeInfoStatic())) {
        return nullptr;
    }
    return handle.Get<fx::FxMS>();
}

// 0x71003c2490
fx::FxMSEQ* GogoS::GetFxMSEQ(Handle& handle) {
    if (handle.GetPtr() == nullptr) {
        return nullptr;
    }
    if (!handle.Get<fx::FxMSEQ>()->GetRuntimeTypeInfo()->IsDerivedFrom(fx::FxMSEQ::GetRuntimeTypeInfoStatic())) {
        return nullptr;
    }
    return handle.Get<fx::FxMSEQ>();
}

// 0x71003c30a8
f32 GogoS::GetPlaySpeed() { return sys::time::g_TimeManager->m_Timers[1].m_Rate; }

// 0x71003c6b08
void GogoS::ResetBadgeBGM() {
    if (m_BadgeBGMPM2) {
        g_Manager->m_BadgeBGMMode = 0;
        ChangeBadgeBGM();
        if (fx::FxMSEQ* fx = GetFxMSEQ(m_FxMSEQ)) {
            fx->SetData("FXMSEQ");
        }
        m_BadgeBGMPM2 = false;
    }
}

// 0x71003c6b5c
void GogoS::StopMusicBox(f32 fade) {
    Handle& handle = GetBGM()->m_MusicBox;
    if (handle.isValid()) {
        handle.Get<Voice>()->Stop(Fade(fade), false);
    }
}

// 0x71003c6bdc
void GogoS::PauseMusicBox(f32 fade) {
    Handle& handle = GetBGM()->m_MusicBox;
    if (handle.isValid()) {
        handle.Get<Voice>()->Pause(fade, false);
    }
}

// 0x71003c6c48
void GogoS::ResumeMusicBox(f32 fade) {
    Handle& handle = GetBGM()->m_MusicBox;
    if (handle.isValid()) {
        handle.Get<Voice>()->ResumePause(fade);
    }
}

}  // namespace snd
