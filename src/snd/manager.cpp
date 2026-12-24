#include "snd/manager.h"

#include <new>
#include <string.h>

#include "fake.h"
#include "nn/util/util_MathEst.h"
#include "snd/actor.h"
#include "snd/data/data.h"
#include "snd/effect_signal.h"
#include "snd/evt/evt.h"
#include "snd/evt/trigger.h"
#include "snd/file_manager.h"
#include "snd/fnd/crc32.h"
#include "snd/fnd/crc32_list.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/fnd/math.h"
#include "snd/fx/fx_base.h"
#include "snd/fx/fx_compressor.h"
#include "snd/fx/fx_cpu_delay.h"
#include "snd/fx/fx_cpu_i3dl2_reverb.h"
#include "snd/fx/fx_cpu_light_limiter.h"
#include "snd/fx/fx_cpu_limiter.h"
#include "snd/fx/fx_cpu_reverb.h"
#include "snd/fx/fx_delay.h"
#include "snd/fx/fx_eq.h"
#include "snd/fx/fx_fft.h"
#include "snd/fx/fx_final_mix.h"
#include "snd/fx/fx_i3dl2_reverb.h"
#include "snd/fx/fx_lfe.h"
#include "snd/fx/fx_light_limiter.h"
#include "snd/fx/fx_ms.h"
#include "snd/fx/fx_ms_ctrl.h"
#include "snd/fx/fx_mseq.h"
#include "snd/fx/fx_multi_bridge.h"
#include "snd/fx/fx_mute.h"
#include "snd/fx/fx_none.h"
#include "snd/fx/fx_reverb.h"
#include "snd/fx/fx_simple_limiter.h"
#include "snd/fx/fx_speaker.h"
#include "snd/fx/fx_spectrum.h"
#include "snd/fx/fx_surround.h"
#include "snd/fx/fx_vib.h"
#include "snd/fx/fx_waveform.h"
#include "snd/group.h"
#include "snd/listener.h"
#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/seq_voice.h"
#include "snd/slot.h"
#include "snd/sound_signal.h"
#include "snd/target/base.h"
#include "snd/target/base_nx.h"
#include "snd/vib_voice.h"
#include "snd/voice.h"
#include "snd/archive.h"
#include "snd/vibration_group.h"

namespace snd {
namespace fnd {

// The manager's pools.
// Kept (possibly original): instantiated here, the file that has the code in the original.
template class FastAlloc<Manager::PlayList, 0>;
template class FastAlloc<data::VibrationBuffer, 0>;
template class FastAlloc<data::SeqVoiceBuffer, 0>;
template class FastAlloc<data::VoiceBuffer, 0>;
template class FastAlloc<EffectSignal, 0>;
template class FastAlloc<SoundSignal, 0>;
template class FastAlloc<VibVoice, 0>;
template class FastAlloc<SeqVoice, 0>;
template class FastAlloc<Voice, 0>;
template class FastAlloc<Actor, 0>;
template class FastAlloc<Listener, 0>;
template class FastAlloc<Slot, 0>;

// Kept (possibly original): the creation of the effect signals and the play lists, for the same reason.
template EffectSignal* FastAlloc<EffectSignal, 0>::Create<Manager*, IEffectSignal*, const char*, s32>(
    Manager*, IEffectSignal*, const char*, s32);
template Manager::PlayList* FastAlloc<Manager::PlayList, 0>::Create<const char*, bool, bool, bool>(const char*, bool,
                                                                                                   bool, bool);

}  // namespace fnd

Manager* Manager::s_Instance;
static Manager* s_Created;

// The data of the slot that every voice without one plays through, made by Initialize and again by
// RemoveArchive.
static data::SlotData s_SystemSlotData;
static data::SlotData s_SystemSlotDataReset;

// The buffers the signal names are printed into.
static char s_SoundSignalName[0x100];
static char s_SoundSignalLoopName[0x100];
static char s_SoundSignalShortName[0x100];
static char s_EffectSignalShortName[0x100];
static char s_EffectSignalName[0x100];

/** Makes room for as many objects of each kind as the game asks for. */
Manager::Manager()
    : m_Finalized(true), m_Slots(0x8a0), m_Actors(0x8a0), m_ReleasedActors(0x8a0), m_Listeners(0x8a0), m_PlayingSignals(0x8a0), m_IdleSignals(0x8a0), m_StoppedSignals(0x8a0), m_PlayingEffectSignals(0x8a0), m_IdleEffectSignals(0x8a0), m_StoppedEffectSignals(0x8a0), m_FinalMixFx(0x8a0), m_Group(nullptr), m_Archive(nullptr), m_FileManager(nullptr), m_FileStreamManager(nullptr), m_Effect(nullptr), m_Bus(nullptr), m_VibrationGroup(nullptr), m_EvtManager(nullptr), m_TriggerManager(nullptr), m_ActionManager(nullptr), m_Setting(), m_DefaultMaxDistance(), m_ListenerIndex(0), m_BadgeBGMMode(0), m_MoonMode(0), m_ListenerOffset(), m_UseListenerOffset(false), m_MasterVolume(1.0f), m_DummySurround(), m_SurroundCenters(), m_PlayHistory() {
    f32* interiorSize = &m_DummySurround.interiorSize;
    ClearHandles();
    // The pools take their sizes from the memory proxy (as 16-bit counts); the voice buffers serve
    // the three kinds of voice.
    m_SlotPool.Setup(static_cast<u16>(g_ProxyMem->GetSlotCount()));
    m_ListenerPool.Setup(static_cast<u16>(g_ProxyMem->GetListenerCount()));
    m_ActorPool.Setup(static_cast<u16>(g_ProxyMem->GetActorCount()));
    m_VoicePool.Setup(static_cast<u16>(g_ProxyMem->GetVoiceCount()));
    m_SeqVoicePool.Setup(static_cast<u16>(g_ProxyMem->GetSeqVoiceCount()));
    m_VibVoicePool.Setup(static_cast<u16>(g_ProxyMem->GetVibVoiceCount()));
    m_SoundSignalPool.Setup(static_cast<u16>(g_ProxyMem->GetSoundSignalCount()));
    m_EffectSignalPool.Setup(static_cast<u16>(g_ProxyMem->GetEffectSignalCount()));
    m_VoiceBuffers.Setup(static_cast<u16>(g_ProxyMem->GetVoiceCount() * 2 + g_ProxyMem->GetSeqVoiceCount() +
                                          g_ProxyMem->GetVibVoiceCount()));
    m_SeqVoiceBufferAlloc.Setup(static_cast<u16>(g_ProxyMem->GetSeqVoiceCount()));
    m_VibrationBuffers.Setup(static_cast<u16>(g_ProxyMem->GetVibVoiceCount()));
    m_PlayListPool.Setup(0x80);
    g_FlagNames.Initialize(g_ProxyMem->GetPlayListCount());
    target::g_Target = target::BaseNX::Create(this);
    m_DummySurround.name = "Dummy";
    *interiorSize = 1.0f;
    m_DummySurround.sonicVelocity = 340.0f;
    m_DummySurround.maxVolumeDistance = 1.0f;
    m_DummySurround.unitDistance = 20.0f;
    memset(m_SurroundCenters, 0, sizeof(m_SurroundCenters));
    // The history is cleared from an empty copy.
    PlayList* emptyHistory[PLAY_HISTORY_COUNT] = {};
    memcpy(m_PlayHistory, emptyHistory, sizeof(m_PlayHistory));
}

/** Destroys the back end and frees the pools. */
Manager::~Manager() {
    target::BaseNX::Destroy();
    target::g_Target = nullptr;
    m_SlotPool.Finalize();
    m_ListenerPool.Finalize();
    m_ActorPool.Finalize();
    m_VoicePool.Finalize();
    m_SeqVoicePool.Finalize();
    m_VibVoicePool.Finalize();
    m_SoundSignalPool.Finalize();
    m_EffectSignalPool.Finalize();
    m_VoiceBuffers.Finalize();
    m_SeqVoiceBufferAlloc.Finalize();
    m_VibrationBuffers.Finalize();
    m_PlayListPool.Finalize();
    g_FlagNames.Finalize();
}

/** Makes the manager and returns it. */
Manager* Manager::Create() {
    Manager* manager = new (Alloc(sizeof(Manager), ALLOC_ALIGNMENT)) Manager();
    s_Created = manager;
    return manager;
}

/** The sound library's manager. */
Manager* Manager::GetInstance() {
    return s_Created;
}

/** Makes the library's own managers and the back end. */
void Manager::Initialize() {
    s_SystemSlotData.parentName = nullptr;
    s_SystemSlotData.name = "__SystemSlot";
    s_SystemSlotData.voiceLimit = -1;
    s_Instance = this;
    s_SystemSlotData.volume = 1.0f;
    s_SystemSlotData.lpf = 0.0f;
    Slot* slot = m_SlotPool.Create(this, static_cast<const data::SlotData*>(&s_SystemSlotData));
    s_Created->m_Mutex.Lock();
    m_Slots.PushBack(slot);
    s_Created->m_Mutex.Unlock();
    m_SystemSlot = Handle(slot);
    target::g_Target->Initialize();
    m_Group = Group::Create(this);
    m_Group->Initialize();
    m_Archive = Archive::Create(this);
    m_Archive->Initialize();
    m_FileManager = FileManager::Create(this);
    m_FileManager->Initialize();
    m_FileStreamManager = FileStreamManager::Create(this);
    m_Bus = Bus::Create(this);
    m_Effect = Effect::Create(this);
    m_VibrationGroup = VibrationGroup::Create(this);
    m_VibrationGroup->Initialize();
    m_EvtManager = evt::Manager::Create(this);
    m_EvtManager->Initialize();
    m_TriggerManager = evt::TriggerManager::Create(this);
    m_TriggerManager->Initialize();
    m_ActionManager = evt::ActionManager::Create(this);
    m_ActionManager->Initialize();
    target::g_Target->Start();
}

/** Whether the back end runs without sound. */
bool Manager::IsDisabled() {
    return static_cast<target::BaseNX*>(target::g_Target)->m_Finalized;
}

/**
 * The library's frame: the back end, the files, caches, buses, effects, events, groups and
 * objects.
 */
void Manager::Update() {
    target::g_Target->UpdateFrameTime();
    m_FileManager->Finalize();
    m_FileStreamManager->Update();
    m_Bus->Initialize();
    m_Effect->Update();
    m_EvtManager->Update();
    m_ActionManager->ResetExecuted();
    m_TriggerManager->Collect();
    m_ActionManager->Update();
    m_VibrationGroup->Update();
    m_Archive->Update();
    m_Group->Finalize();
    for (SoundSignal* signal = m_PlayingSignals.Front(); signal != nullptr;) {
        SoundSignal* next = signal->m_Node.next;
        signal->Update();
        signal = next;
    }
    s_Created->m_Mutex.Lock();
    for (SoundSignal* signal = m_StoppedSignals.Front(); signal != nullptr;) {
        SoundSignal* next = signal->m_Node.next;
        signal->Release();
        signal = next;
    }
    s_Created->m_Mutex.Unlock();
    for (EffectSignal* signal = m_PlayingEffectSignals.Front(); signal != nullptr;) {
        EffectSignal* next = signal->m_Node.next;
        signal->Update();
        signal = next;
    }
    s_Created->m_Mutex.Lock();
    for (EffectSignal* signal = m_StoppedEffectSignals.Front(); signal != nullptr;) {
        EffectSignal* next = signal->m_Node.next;
        signal->Release();
        signal = next;
    }
    s_Created->m_Mutex.Unlock();
    target::g_Target->Update();
    s_Created->m_Mutex.Lock();
    // The released actors whose voices are gone are released; the others wait for their slot.
    Actor* actor = m_ReleasedActors.Front();
    while (actor != nullptr) {
        Actor* next = actor->m_Node.next;
        bool owned = false;
        for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
            if (slot->IsActiveFrom(actor)) {
                owned = true;
                break;
            }
        }
        if (!owned) {
            actor->Release();
        }
        actor = next;
    }
    s_Created->m_Mutex.Unlock();
    s_Created->m_Mutex.Lock();
    for (Slot* slot = m_Slots.Front(); slot != nullptr;) {
        Slot* next = slot->m_Node.next;
        slot->ReleaseStoppedVoices();
        slot = next;
    }
    s_Created->m_Mutex.Unlock();
}

/**
 * The frame's work: the objects' Update, the slots' back-end update, the parameters by `frames`
 * and applying them.
 */
void Manager::UpdateObjects() {
    for (s32 ch = 0; ch < FX_CHANNEL_COUNT; ch++) {
        for (s32 i = 0; i < FX_LIST_COUNT; i++) {
            for (fx::FxBase* fx = m_Fx[ch][i].Front(); fx != nullptr;) {
                fx::FxBase* next = fx->m_Node.next;
                fx->Update();
                fx = next;
            }
        }
    }
    for (fx::FxBase* fx = m_FinalMixFx.Front(); fx != nullptr;) {
        fx::FxBase* next = fx->m_Node.next;
        fx->Update();
        fx = next;
    }
    for (Listener* listener = m_Listeners.Front(); listener != nullptr;) {
        Listener* next = listener->m_Node.next;
        listener->Update();
        listener = next;
    }
    for (Actor* actor = m_Actors.Front(); actor != nullptr;) {
        Actor* next = actor->m_Node.next;
        actor->Update();
        actor = next;
    }
    for (Slot* slot = m_Slots.Front(); slot != nullptr;) {
        Slot* next = slot->m_Node.next;
        slot->Update();
        slot->UpdateVoices();
        slot->UpdateVibVoices();
        slot = next;
    }
}

/** Updates the sequences of every slot. */
void Manager::UpdateSlots() {
    for (Slot* slot = m_Slots.Front(); slot != nullptr;) {
        Slot* next = slot->m_Node.next;
        slot->UpdateSeqVoices();
        slot = next;
    }
}

/** Moves everything that fades by `frames`: effects, triggers, actions, listeners, actors, slots and voices. */
void Manager::UpdateParams(f32 frames) {
    if (!m_Group->m_Mutex.TryLock()) {
        return;
    }
    for (s32 ch = 0; ch < FX_CHANNEL_COUNT; ch++) {
        for (s32 i = 0; i < FX_LIST_COUNT; i++) {
            for (fx::FxBase* fx = m_Fx[ch][i].Front(); fx != nullptr;) {
                fx::FxBase* next = fx->m_Node.next;
                fx->UpdateTime(frames);
                fx = next;
            }
        }
    }
    for (fx::FxBase* fx = m_FinalMixFx.Front(); fx != nullptr;) {
        fx::FxBase* next = fx->m_Node.next;
        fx->UpdateTime(frames);
        fx = next;
    }
    m_TriggerManager->Update(frames);
    m_ActionManager->UpdateTime(frames);
    for (Listener* listener = m_Listeners.Front(); listener != nullptr;) {
        Listener* next = listener->m_Node.next;
        listener->UpdateParam(frames);
        listener = next;
    }
    for (Actor* actor = m_Actors.Front(); actor != nullptr;) {
        Actor* next = actor->m_Node.next;
        actor->UpdateActor(frames);
        actor = next;
    }
    for (Slot* slot = m_Slots.Front(); slot != nullptr;) {
        Slot* next = slot->m_Node.next;
        slot->UpdateParam(frames);
        slot->UpdateSeqVoiceParam(frames);
        slot->UpdateVoiceParam(frames);
        slot->UpdateVibVoiceParam(frames);
        slot = next;
    }
    m_Group->m_Mutex.Unlock();
}

/** Gives the listeners, the actors and the voices to the back end. */
void Manager::Apply() {
    if (!m_Group->m_Mutex.TryLock()) {
        return;
    }
    for (Listener* listener = m_Listeners.Front(); listener != nullptr;) {
        Listener* next = listener->m_Node.next;
        listener->Apply();
        listener = next;
    }
    for (Actor* actor = m_Actors.Front(); actor != nullptr;) {
        Actor* next = actor->m_Node.next;
        actor->UpdateTarget();
        actor = next;
    }
    for (Slot* slot = m_Slots.Front(); slot != nullptr;) {
        Slot* next = slot->m_Node.next;
        slot->RequestUpdateVoices();
        slot = next;
    }
    m_Group->m_Mutex.Unlock();
}

/** Copies the setting data into m_Setting. */
inline void Manager::CopySetting() {
    m_Setting = *data::GetSettingData();
}

/**
 * Adds a sound archive. The first one brings the sound data, from which the slots, the scripts and
 * the listeners are made.
 */
void Manager::AddArchive(const void* info, const char* path, bool content) {
    s_Created->m_Mutex.Lock();
    CopySetting();
    target::g_Target->AddArchive(info, path, content);
    if (target::g_Target->GetArchiveCount() == 1) {
        data::InitializeCategoryData();
        data::InitializeSlotData();
        data::InitializeVoiceData();
        data::InitializeSeqVoiceData();
        data::InitializeSoundSignalData();
        data::InitializeEffectSignalData();
        data::InitializeVibrationData();
        data::InitializeReplaceFlagData();
        data::LinkVoiceInfo();
        s32 count = data::GetSlotDataNum();
        for (s32 i = 0; i < count; i++) {
            Slot* slot = m_SlotPool.Create(this, data::GetSlotData(i));
            s_Created->m_Mutex.Lock();
            m_Slots.PushBack(slot);
            s_Created->m_Mutex.Unlock();
        }
        count = data::GetEventFlagDataNum();
        for (s32 i = 0; i < count; i++) {
            const data::EventFlagData* flag = data::GetEventFlagData(i);
            m_EvtManager->CreateFlag(flag);
        }
        count = data::GetEventDataNum();
        for (s32 i = 0; i < count; i++) {
            const data::EventData* event = data::GetEventData(i);
            if (event->script != nullptr) {
                // Each event with a script gets a script of its name, parsed from the data.
                Handle handle = m_EvtManager->CreateScript(event->name);
                evt::Script::FromHandlePtr(handle.GetPtr())->Parse(event->script);
            }
        }
    } else {
        data::FinalizeVoiceData();
        data::FinalizeSeqVoiceData();
        data::InitializeVoiceData();
        data::InitializeSeqVoiceData();
        data::LinkVoiceInfo();
    }
    for (s32 index = 0; index < 2; index++) {
        s32 type = target::g_Target->IsSubArchive(path);
        Listener* listener = m_ListenerPool.Create(this, path, type, index);
        m_Listeners.PushBack(listener);
        if (target::g_Target->GetArchiveCount() != 1) {
            // Both handles are built index first.
            Listener* first = index == 0 ? m_Listeners.Front() : m_Listeners.Back();
            Handle follow;
            follow.Invalidate();
            if (first != nullptr) {
                follow.Set(first);
            }
            Listener* owner = follow.Get<Listener>();
            Handle added;
            added.Invalidate();
            if (listener != nullptr) {
                added.Set(listener);
            }
            owner->m_Follow = added;
        }
    }
    m_Finalized = false;
    s_Created->m_Mutex.Unlock();
}

/** The listener number `index`, or the current one for -1. */
Handle Manager::GetListenerHandle(s32 index) {
    s32 which = index != -1 ? index : m_ListenerIndex;
    if (which == 0) {
        return Handle(m_Listeners.Front());
    }
    if (which == 1) {
        return Handle(m_Listeners.Back());
    }
    return Handle();
}

/**
 * Removes the archive `name`. With the last one the slots, the listeners and the sound data go
 * too.
 */
void Manager::RemoveArchive(const char* name) {
    if (m_Finalized) {
        return;
    }
    const char* archive = name != nullptr ? name : "noname";
    s_Created->m_Mutex.Lock();
    if (target::g_Target->GetArchiveCount() == 1) {
        m_Finalized = true;
        for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
            slot->KillAll();
        }
        data::FinalizeCategoryData();
        data::FinalizeSlotData();
        data::FinalizeVoiceData();
        data::FinalizeSeqVoiceData();
        data::FinalizeSoundSignalData();
        data::FinalizeEffectSignalData();
        data::FinalizeVibrationData();
        data::FinalizeReplaceFlagData();
    } else {
        data::FinalizeVoiceData();
        data::FinalizeSeqVoiceData();
        data::InitializeVoiceData();
        data::InitializeSeqVoiceData();
        data::LinkVoiceInfo();
    }
    while (m_PlayingSignals.Back() != nullptr) {
        DestroySoundSignal(m_PlayingSignals.Back());
    }
    while (m_IdleSignals.Back() != nullptr) {
        DestroyIdleSoundSignal(m_IdleSignals.Back());
    }
    while (m_StoppedSignals.Back() != nullptr) {
        DestroyStoppedSoundSignal(m_StoppedSignals.Back());
    }
    while (m_PlayingEffectSignals.Back() != nullptr) {
        DestroyEffectSignal(m_PlayingEffectSignals.Back());
    }
    while (m_IdleEffectSignals.Back() != nullptr) {
        DestroyIdleEffectSignal(m_IdleEffectSignals.Back());
    }
    while (m_StoppedEffectSignals.Back() != nullptr) {
        DestroyStoppedEffectSignal(m_StoppedEffectSignals.Back());
    }
    while (m_Actors.Back() != nullptr) {
        DestroyActor(m_Actors.Back(), true);
    }
    while (m_ReleasedActors.Back() != nullptr) {
        DestroyReleasedActor(m_ReleasedActors.Back());
    }
    Listener* listener = m_Listeners.Front();
    while (listener != nullptr) {
        Listener* next = listener->m_Node.next;
        if (strcmp(listener->GetName(), archive) == 0) {
            ReleaseListener(listener);
            break;
        }
        listener = next;
    }
    if (target::g_Target->GetArchiveCount() == 1) {
        while (m_Slots.Back() != nullptr) {
            ReleaseSlot(m_Slots.Back());
        }
        while (m_Listeners.Back() != nullptr) {
            ReleaseListener(m_Listeners.Back());
        }
        if (!g_Proxy->IsAuxBusEnabled()) {
            for (s32 bus = 0; bus < 11; bus++) {
                ReleaseBusFx(bus, 0);
            }
        } else {
            for (s32 ch = 0; ch < g_Proxy->GetSubMixCount(); ch++) {
                for (s32 bus = 0; bus < FX_LIST_COUNT; bus++) {
                    ReleaseFxList(bus, ch);
                }
            }
        }
        while (m_FinalMixFx.Front() != nullptr) {
            ReleaseFinalMixFx(m_FinalMixFx.Front());
        }
        m_EvtManager->DestroyAllFlags();
        m_EvtManager->DestroyAllEvents();
        m_EvtManager->DestroyAllScripts();
        m_TriggerManager->DestroyAllTriggerSets();
        m_TriggerManager->DestroyAllTriggers();
        m_ActionManager->DestroyAllActionSets();
        m_ActionManager->DestroyAllActions();
        s_SystemSlotDataReset.name = "__SystemSlot";
        s_SystemSlotDataReset.parentName = nullptr;
        s_SystemSlotDataReset.voiceLimit = -1;
        s_SystemSlotDataReset.volume = 1.0f;
        s_SystemSlotDataReset.lpf = 0.0f;
        Slot* slot = m_SlotPool.Create(this, static_cast<const data::SlotData*>(&s_SystemSlotDataReset));
        s_Created->m_Mutex.Lock();
        m_Slots.PushBack(slot);
        s_Created->m_Mutex.Unlock();
        m_SystemSlot = Handle(slot);
    }
    s_Created->m_Mutex.Unlock();
    target::g_Target->RemoveArchive(archive);
}

/** Kills every sound effect. */
void Manager::KillAllSE() {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->KillAll();
    }
}

/** Destroys a sound signal, whichever list it is in. */
void Manager::DestroySoundSignal(SoundSignal* signal) {
    if (signal->m_State == SIGNAL_STOPPED) {
        s_Created->m_Mutex.Lock();
        m_StoppedSignals.Erase(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
        m_SoundSignalPool.FreeIndexFirst(signal);
        return;
    }
    if (signal->m_State == SIGNAL_PLAYING) {
        s_Created->m_Mutex.Lock();
        m_PlayingSignals.Erase(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
        m_SoundSignalPool.FreeIndexFirst(signal);
        return;
    }
    if (signal->m_State == SIGNAL_IDLE) {
        s_Created->m_Mutex.Lock();
        m_IdleSignals.Erase(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
        m_SoundSignalPool.FreeIndexFirst(signal);
    }
}

/** Gives an idle sound signal back to its pool. */
void Manager::DestroyIdleSoundSignal(SoundSignal* signal) {
    s_Created->m_Mutex.Lock();
    m_IdleSignals.Erase(signal);
    signal->m_State = SIGNAL_STOPPED;
    s_Created->m_Mutex.Unlock();
    m_SoundSignalPool.Free(signal);
}

/** Gives a stopped sound signal back to its pool. */
void Manager::DestroyStoppedSoundSignal(SoundSignal* signal) {
    s_Created->m_Mutex.Lock();
    m_StoppedSignals.Erase(signal);
    signal->m_State = SIGNAL_STOPPED;
    s_Created->m_Mutex.Unlock();
    m_SoundSignalPool.Free(signal);
}

/** Gives an effect signal back to its pool, whichever list it is in. */
void Manager::DestroyEffectSignal(EffectSignal* signal) {
    for (EffectSignal* it = m_StoppedEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_StoppedEffectSignals.Erase(signal);
            s_Created->m_Mutex.Unlock();
            m_EffectSignalPool.FreeIndexFirst(signal);
            return;
        }
    }
    for (EffectSignal* it = m_IdleEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_IdleEffectSignals.Erase(signal);
            s_Created->m_Mutex.Unlock();
            m_EffectSignalPool.FreeIndexFirst(signal);
            return;
        }
    }
    for (EffectSignal* it = m_PlayingEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_PlayingEffectSignals.Erase(signal);
            s_Created->m_Mutex.Unlock();
            m_EffectSignalPool.FreeIndexFirst(signal);
            return;
        }
    }
}

/** Gives an idle effect signal back to its pool. */
void Manager::DestroyIdleEffectSignal(EffectSignal* signal) {
    s_Created->m_Mutex.Lock();
    m_IdleEffectSignals.Erase(signal);
    s_Created->m_Mutex.Unlock();
    m_EffectSignalPool.Free(signal);
}

/** Gives a stopped effect signal back to its pool. */
void Manager::DestroyStoppedEffectSignal(EffectSignal* signal) {
    s_Created->m_Mutex.Lock();
    m_StoppedEffectSignals.Erase(signal);
    s_Created->m_Mutex.Unlock();
    m_EffectSignalPool.Free(signal);
}

/** Ends the sounds of an actor and destroys it if `now` is set; else only detaches it. */
void Manager::DestroyActor(Actor* actor, bool now) {
    if (!now) {
        actor->Detach();
        return;
    }
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->KillAllFrom(actor);
    }
    s_Created->m_Mutex.Lock();
    m_Actors.Erase(actor);
    s_Created->m_Mutex.Unlock();
    m_ActorPool.Free(actor);
}

/** Ends the sounds of a released actor and destroys it. */
void Manager::DestroyReleasedActor(Actor* actor) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->KillAllFrom(actor);
    }
    s_Created->m_Mutex.Lock();
    m_ReleasedActors.Erase(actor);
    s_Created->m_Mutex.Unlock();
    m_ActorPool.Free(actor);
}

/** Destroys a listener. */
void Manager::ReleaseListener(Listener* listener) {
    s_Created->m_Mutex.Lock();
    m_Listeners.Erase(listener);
    s_Created->m_Mutex.Unlock();
    m_ListenerPool.Free(listener);
}

/** Destroys a mixer slot. */
void Manager::ReleaseSlot(Slot* slot) {
    s_Created->m_Mutex.Lock();
    m_Slots.Erase(slot);
    s_Created->m_Mutex.Unlock();
    m_SlotPool.Free(slot);
}

/** Releases the effects of effect list `list` on channel `ch`. */
void Manager::ReleaseFxList(s32 list, s32 ch) {
    s64 channel = ch;
    switch (list) {
    case 0:
        while (m_Fx[channel][0].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][0].Back());
        }
        break;
    case 1:
        while (m_Fx[channel][1].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][1].Back());
        }
        break;
    case 2:
        while (m_Fx[channel][2].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][2].Back());
        }
        break;
    case 3:
        while (m_Fx[channel][3].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][3].Back());
        }
        break;
    case 4:
        while (m_Fx[channel][4].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][4].Back());
        }
        break;
    case 5:
        while (m_Fx[channel][5].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][5].Back());
        }
        break;
    case 6:
        while (m_Fx[channel][6].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][6].Back());
        }
        break;
    case 7:
        while (m_Fx[channel][7].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][7].Back());
        }
        break;
    case 8:
        while (m_Fx[channel][8].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][8].Back());
        }
        break;
    case 9:
        while (m_Fx[channel][9].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][9].Back());
        }
        break;
    case 10:
        while (m_Fx[channel][10].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][10].Back());
        }
        break;
    case 11:
        while (m_Fx[channel][11].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][11].Back());
        }
        break;
    }
}

/** Destroys every effect on channel `ch` of a bus. */
void Manager::ReleaseBusFx(s32 bus, s32 ch) {
    s64 channel = ch;
    switch (bus) {
    case 0:
        while (m_Fx[channel][1].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][1].Back());
        }
        break;
    case 1:
        while (m_Fx[channel][2].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][2].Back());
        }
        break;
    case 2:
        while (m_Fx[channel][3].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][3].Back());
        }
        break;
    case 3:
        while (m_Fx[channel][4].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][4].Back());
        }
        break;
    case 4:
        while (m_Fx[channel][5].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][5].Back());
        }
        break;
    case 5:
        while (m_Fx[channel][6].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][6].Back());
        }
        break;
    case 6:
        while (m_Fx[channel][7].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][7].Back());
        }
        break;
    case 7:
        while (m_Fx[channel][8].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][8].Back());
        }
        break;
    case 8:
        while (m_Fx[channel][9].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][9].Back());
        }
        break;
    case 9:
        while (m_Fx[channel][10].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][10].Back());
        }
        break;
    case 10:
        while (m_Fx[channel][11].Back() != nullptr) {
            ReleaseFx(m_Fx[channel][11].Back());
        }
        break;
    }
}

/** Adds the archive `data` to the archive `name`, as `addon`. */
void Manager::AddAddonArchive(const char* name, const void* data, size_t size, const char* addon) {
    s_Created->m_Mutex.Lock();
    CopySetting();
    target::g_Target->AddAddonArchive(name, data, size, addon);
    s_Created->m_Mutex.Unlock();
}

/** Takes an added sound archive out of the archive `name`. */
void Manager::RemoveAddonArchive(const char* name, const char* addon) {
    s_Created->m_Mutex.Lock();
    target::g_Target->RemoveAddonArchive(name, addon);
    s_Created->m_Mutex.Unlock();
}

/** Opens the sound archive at `path` as `name`. */
void Manager::LoadArchive(const char* name, const char* path, bool content) {
    m_Archive->Open(path, name, content);
}

/** Sets the volume of everything. */
void Manager::SetMasterVolume(f32 volume) {
    m_MasterVolume = volume;
    target::g_Target->SetMasterVolume(volume);
}

/** The volume of everything. */
f32 Manager::GetMasterVolume() const {
    return m_MasterVolume;
}

/** Hands the 3D engine of an archive to the back end. */
void Manager::SetSound3DEngine(target::Sound3DEngineNX* engine, s32 archive, s32 index) {
    target::g_Target->SetSound3DEngine(engine, archive, index);
}

/**
 * Plays the sound `name` in the slot `owner`. `flag_name` names the data to use, `sub` overrides
 * values of it, and `parent` is the voice the new one plays under.
 */
VoiceHandle Manager::PlayVoice(const Handle& owner, const char* name, const char* flag_name, const data::VoiceBuffer* sub,
                               const Handle& actor, const PlayParam& param, const Handle& parent) {
    return PlayVoice(owner, name, flag_name, fnd::CalcCrc32(flag_name, 0), sub, actor, param, parent);
}

/**
 * Plays the sound data called `flag_name` in the slot `owner`, as a voice called `name`. The data
 * can also be given by its number or as a copy.
 */
VoiceHandle Manager::PlayVoice(const Handle& owner, const char* name, const char* flag_name, u32 flag_hash,
                               const data::VoiceBuffer* sub, const Handle& actor, const PlayParam& param,
                               const Handle& parent) {
    if (m_Finalized) {
        VoiceHandle handle;
        return handle;
    }
    s_Created->m_Mutex.Lock();
    CheckVoicePools();
    u32 id = FindData(flag_name, flag_hash);
    Voice* voice = nullptr;
    if (id == static_cast<u32>(-1)) {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, flag_name, flag_hash,
                                   sub, const_cast<Handle&>(actor).Get<Actor>(), param,
                                   const_cast<Handle&>(parent).Get<VoiceBase>());
    }
    // The play state of the data, whichever of the three kinds it is.
    union {
        data::SeqVoiceInfo* seq;
        data::VibrationInfo* vib;
        data::VoiceInfo* voice;
    } info;
    if (id == static_cast<u32>(-1)) {
    } else if ((id & DATA_SEQ_VOICE) != 0) {
        const data::SeqVoiceData* data = data::GetSeqVoiceData(id, &info.seq, false);
        voice = m_SeqVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info.seq,
                                      sub,
                                      const_cast<Handle&>(actor).Get<Actor>(), param,
                                      const_cast<Handle&>(parent).Get<VoiceBase>());
    } else if ((id & DATA_VIBRATION) != 0) {
        const data::VibrationData* data = data::GetVibrationData(id, &info.vib, false);
        voice = m_VibVoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info.vib, nullptr,
                                            sub, const_cast<Handle&>(actor).Get<Actor>(), param,
                                            const_cast<Handle&>(parent).Get<VoiceBase>());
    } else if ((id & DATA_VOICE) != 0) {
        const data::VoiceData* data = data::GetVoiceData(id, &info.voice, false);
        if (data->isAlias != 0) {
            const_cast<PlayParam&>(param).m_Count++;
            if (sub != nullptr) {
                const_cast<data::VoiceBuffer*>(sub)->SetDefaults(data);
                VoiceHandle handle = PlayVoice(owner, name, data->soundLabel, data->soundHash, sub, actor,
                                               param, parent);
                s_Created->m_Mutex.Unlock();
                return handle;
            } else {
                data::VoiceBuffer* buf = m_VoiceBuffers.Create();
                buf->SetLabels(data);
                VoiceHandle handle = PlayVoice(owner, name, data->soundLabel, data->soundHash,
                                               buf, actor, param, parent);
                m_VoiceBuffers.FreeIndexFirst(buf);
                s_Created->m_Mutex.Unlock();
                return handle;
            }
        }
        data::VibrationInfo* vibInfo;
        const data::VibrationData* vibData = data::FindVibrationData(data->soundLabel, &vibInfo);
        if (vibData != nullptr) {
            voice = m_VibVoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, vibData, vibInfo, data,
                                       sub, const_cast<Handle&>(actor).Get<Actor>(), param,
                                       const_cast<Handle&>(parent).Get<VoiceBase>());
        } else {
            voice = m_VoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info.voice, sub,
                                    const_cast<Handle&>(actor).Get<Actor>(), param,
                                    const_cast<Handle&>(parent).Get<VoiceBase>());
        }
    } else {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, flag_name, flag_hash,
                                   sub, const_cast<Handle&>(actor).Get<Actor>(), param,
                                   const_cast<Handle&>(parent).Get<VoiceBase>());
    }
    if (param.m_Prepare) {
        static_cast<Voice*>(voice)->WaitStart();
    }
    if (!voice->UpdateVoice(true)) {
        m_DefaultMaxDistance = voice->GetMaxDistance();
        if (!voice->m_Invalid) {
            voice->Release();
            VoiceHandle handle;
            s_Created->m_Mutex.Unlock();
            return handle;
        }
    }
    {
        VoiceHandle handle;
        handle.Set(voice);
        s_Created->m_Mutex.Unlock();
        return handle;
    }
}

namespace {
/** Copies a name; none becomes an empty one. */
inline void CopyLabel(char* dst, const char* src) {
    if (src != nullptr) {
        strcpy(dst, src);
    } else {
        dst[0] = '\0';
    }
}
}  // namespace

/**
 * Copies the names and values of `data`, and takes every value left unset (below -9999) from
 * it.
 */
void data::VoiceBuffer::SetLabels(const VoiceData* data) {
    CopyLabel(m_Name, data->name);
    m_Hash = data->hash;
    CopyLabel(m_LabelName, data->name);
    m_LabelHash = data->hash;
    CopyLabel(m_SlotName, data->slotName);
    CopyLabel(m_SubSlotName, data->subSlotName);
    CopyLabel(m_SubSlot2Name, data->subSlot2Name);
    CopyLabel(m_PlayerName, data->playerName);
    CopyLabel(m_SoundLabel, data->soundLabel);
    m_SoundHash = data->soundHash;
    m_SeqLoop = data->seqLoop;
    m_NoSound = data->noSound;
    m_Loop = data->loop;
    m_Volume = data->volume;
    m_ModeVolume[0] = data->modeVolume[0];
    m_ModeVolume[1] = data->modeVolume[1];
    m_OutputVolume[0] = data->outputVolume[0];
    m_OutputVolume[1] = data->outputVolume[1];
    m_OutputVolume[2] = data->outputVolume[2];
    m_PositionVolume = data->positionVolume;
    m_SlotLimit = data->slotLimit;
    CopyLabel(m_FlagName, data->flagName);
    m_FlagId = data->flagId;
    m_Priority = data->priority;
    m_KeepOldest = data->keepOldest;
    m_UseSwitch = data->useSwitch;
    m_DecimationTime = data->decimationTime;
    m_DecimationRange = data->decimationRange;
    m_DecimationVolume = data->decimationVolume;
    m_DecimationLpf = data->decimationLpf;
    m_IsAlias = data->isAlias;
    m_IntervalType = data->intervalType;
    m_PlayInterval = data->playInterval;
    m_Pitch = data->pitch;
    m_Pan = data->pan;
    m_Span = data->span;
    m_Delay = data->delay;
    m_StartOffset = data->startOffset;
    m_RandomOffset = data->randomOffset;
    m_MaxTime = data->maxTime;
    for (s32 i = 0; i < 5; i++) {
        m_Envelope[i] = data->envelope[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomVolume[i] = data->randomVolume[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomPitch[i] = data->randomPitch[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomPan[i] = data->randomPan[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomSpan[i] = data->randomSpan[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomDelay[i] = data->randomDelay[i];
    }
    for (s32 i = 0; i < 4; i++) {
        m_VolumeSwing[i] = data->volumeSwing[i];
    }
    for (s32 i = 0; i < 4; i++) {
        m_PitchSwing[i] = data->pitchSwing[i];
    }
    for (s32 i = 0; i < 4; i++) {
        m_SpanSwing[i] = data->spanSwing[i];
    }
    m_Lpf = data->lpf;
    m_BiquadType = data->biquadType;
    m_Biquad = data->biquad;
    m_OutputScale = data->outputScale;
    m_SendAuxA = data->sendAuxA;
    m_SendAuxB = data->sendAuxB;
    m_SendAuxC = data->sendAuxC;
    m_SubMixSendA = data->subMixSendA;
    m_SubMixSendB = data->subMixSendB;
    m_3DVolume = data->volume3D;
    m_3DPan = data->pan3D;
    m_3DSpan = data->span3D;
    m_3DBiquad = data->biquad3D;
    m_3DPriority = data->priority3D;
    m_DecayCurve = data->decayCurve;
    m_DecayRatio[0] = data->decayRatio[0];
    m_DecayRatio[1] = data->decayRatio[1];
    m_DopplerFactor = data->dopplerFactor;
    m_3DFlags = data->flags3D;
    m_ActorScale[0] = data->actorScale[0];
    m_ActorScale[1] = data->actorScale[1];
    CopyLabel(m_TriggerSetName, data->triggerSetName);
    m_TriggerSetId = data->triggerSetId;
    CopyLabel(m_ActionSetName, data->actionSetName);
    m_ActionSetId = data->actionSetId;
    CopyLabel(m_EventFlagName, data->eventFlagName);
    m_EventFlagValue = data->eventFlagValue;
    m_EventFlagMode = data->eventFlagMode;
    memcpy(m_Options, data->options, sizeof(m_Options));
}

/** Takes every value that is left unset from `data`. */
void data::VoiceBuffer::SetDefaults(const VoiceData* data) {
    if (m_SeqLoop <= -10000) {
        m_SeqLoop = data->seqLoop;
    }
    if (m_NoSound <= -10000) {
        m_NoSound = data->noSound;
    }
    if (m_Loop <= -10000) {
        m_Loop = data->loop;
    }
    if (m_Volume <= UNSET_VALUE) {
        m_Volume = data->volume;
    }
    if (m_ModeVolume[0] <= UNSET_VALUE) {
        m_ModeVolume[0] = data->modeVolume[0];
    }
    if (m_ModeVolume[1] <= UNSET_VALUE) {
        m_ModeVolume[1] = data->modeVolume[1];
    }
    for (s32 i = 0; i < 3; i++) {
        if (m_OutputVolume[i] <= UNSET_VALUE) {
            m_OutputVolume[i] = data->outputVolume[i];
        }
    }
    if (m_PositionVolume <= UNSET_VALUE) {
        m_PositionVolume = data->positionVolume;
    }
    if (m_SlotLimit <= -10000) {
        m_SlotLimit = data->slotLimit;
    }
    if (m_Priority <= -10000) {
        m_Priority = data->priority;
    }
    if (m_KeepOldest <= -10000) {
        m_KeepOldest = data->keepOldest;
    }
    if (m_UseSwitch <= -10000) {
        m_UseSwitch = data->useSwitch;
    }
    if (m_DecimationTime <= UNSET_VALUE) {
        m_DecimationTime = data->decimationTime;
    }
    if (m_DecimationRange <= UNSET_VALUE) {
        m_DecimationRange = data->decimationRange;
    }
    if (m_DecimationVolume <= UNSET_VALUE) {
        m_DecimationVolume = data->decimationVolume;
    }
    if (m_DecimationLpf <= UNSET_VALUE) {
        m_DecimationLpf = data->decimationLpf;
    }
    if (m_IntervalType <= -10000) {
        m_IntervalType = data->intervalType;
    }
    if (m_PlayInterval <= UNSET_VALUE) {
        m_PlayInterval = data->playInterval;
    }
    if (m_Pitch <= UNSET_VALUE) {
        m_Pitch = data->pitch;
    }
    if (m_Pan <= UNSET_VALUE) {
        m_Pan = data->pan;
    }
    if (m_Span <= UNSET_VALUE) {
        m_Span = data->span;
    }
    if (m_Delay <= UNSET_VALUE) {
        m_Delay = data->delay;
    }
    if (m_StartOffset <= UNSET_VALUE) {
        m_StartOffset = data->startOffset;
    }
    if (m_RandomOffset <= UNSET_VALUE) {
        m_RandomOffset = data->randomOffset;
    }
    if (m_MaxTime <= UNSET_VALUE) {
        m_MaxTime = data->maxTime;
    }
    for (s32 i = 0; i < 5; i++) {
        if (m_Envelope[i] <= UNSET_VALUE) {
            m_Envelope[i] = data->envelope[i];
        }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomVolume[i] <= UNSET_VALUE) {
            m_RandomVolume[i] = data->randomVolume[i];
        }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomPitch[i] <= UNSET_VALUE) {
            m_RandomPitch[i] = data->randomPitch[i];
        }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomPan[i] <= UNSET_VALUE) {
            m_RandomPan[i] = data->randomPan[i];
        }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomSpan[i] <= UNSET_VALUE) {
            m_RandomSpan[i] = data->randomSpan[i];
        }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomDelay[i] <= UNSET_VALUE) {
            m_RandomDelay[i] = data->randomDelay[i];
        }
    }
    for (s32 i = 0; i < 4; i++) {
        if (m_VolumeSwing[i] <= UNSET_VALUE) {
            m_VolumeSwing[i] = data->volumeSwing[i];
        }
    }
    for (s32 i = 0; i < 4; i++) {
        if (m_PitchSwing[i] <= UNSET_VALUE) {
            m_PitchSwing[i] = data->pitchSwing[i];
        }
    }
    for (s32 i = 0; i < 4; i++) {
        if (m_SpanSwing[i] <= UNSET_VALUE) {
            m_SpanSwing[i] = data->spanSwing[i];
        }
    }
    if (m_Lpf <= UNSET_VALUE) {
        m_Lpf = data->lpf;
    }
    if (m_BiquadType <= -10000) {
        m_BiquadType = data->biquadType;
    }
    if (m_Biquad <= UNSET_VALUE) {
        m_Biquad = data->biquad;
    }
    if (m_OutputScale <= UNSET_VALUE) {
        m_OutputScale = data->outputScale;
    }
    if (m_SendAuxA <= UNSET_VALUE) {
        m_SendAuxA = data->sendAuxA;
    }
    if (m_SendAuxB <= UNSET_VALUE) {
        m_SendAuxB = data->sendAuxB;
    }
    if (m_SendAuxC <= UNSET_VALUE) {
        m_SendAuxC = data->sendAuxC;
    }
    if (m_SubMixSendA <= UNSET_VALUE) {
        m_SubMixSendA = data->subMixSendA;
    }
    if (m_SubMixSendB <= UNSET_VALUE) {
        m_SubMixSendB = data->subMixSendB;
    }
    if (m_3DVolume <= -10000) {
        m_3DVolume = data->volume3D;
    }
    if (m_3DPan <= -10000) {
        m_3DPan = data->pan3D;
    }
    if (m_3DSpan <= -10000) {
        m_3DSpan = data->span3D;
    }
    if (m_3DBiquad <= -10000) {
        m_3DBiquad = data->biquad3D;
    }
    if (m_3DPriority <= -10000) {
        m_3DPriority = data->priority3D;
    }
    if (m_DecayCurve <= -10000) {
        m_DecayCurve = data->decayCurve;
    }
    if (m_DecayRatio[0] <= UNSET_VALUE) {
        m_DecayRatio[0] = data->decayRatio[0];
    }
    if (m_DecayRatio[1] <= UNSET_VALUE) {
        m_DecayRatio[1] = data->decayRatio[1];
    }
    if (m_DopplerFactor <= -10000) {
        m_DopplerFactor = data->dopplerFactor;
    }
    if (m_3DFlags <= -10000) {
        m_3DFlags = data->flags3D;
    }
    if (m_ActorScale[0] <= UNSET_VALUE) {
        m_ActorScale[0] = data->actorScale[0];
    }
    if (m_ActorScale[1] <= UNSET_VALUE) {
        m_ActorScale[1] = data->actorScale[1];
    }
    if (m_TriggerSetName[0] == '\0') {
        CopyLabel(m_TriggerSetName, data->triggerSetName);
        m_TriggerSetId = data->triggerSetId;
    }
    if (m_ActionSetName[0] == '\0') {
        CopyLabel(m_ActionSetName, data->actionSetName);
        m_ActionSetId = data->actionSetId;
    }
    if (m_EventFlagName[0] == '\0') {
        CopyLabel(m_EventFlagName, data->eventFlagName);
    }
    if (m_EventFlagValue <= -10000) {
        m_EventFlagValue = data->eventFlagValue;
    }
    if (m_EventFlagMode <= -10000) {
        m_EventFlagMode = data->eventFlagMode;
    }
    if (m_Options[0] <= -10000) {
        m_Options[0] = data->options[0];
    }
    if (m_Options[1] <= -10000) {
        m_Options[1] = data->options[1];
    }
    if (m_Options[2] <= -10000) {
        m_Options[2] = data->options[2];
    }
    if (m_Options[3] <= -10000) {
        m_Options[3] = data->options[3];
    }
    if (m_Options[4] <= -10000) {
        m_Options[4] = data->options[4];
    }
    if (m_Options[5] <= -10000) {
        m_Options[5] = data->options[5];
    }
    if (m_Options[6] <= -10000) {
        m_Options[6] = data->options[6];
    }
    if (m_Options[7] <= -10000) {
        m_Options[7] = data->options[7];
    }
    if (m_Options[8] <= -10000) {
        m_Options[8] = data->options[8];
    }
    if (m_Options[9] <= -10000) {
        m_Options[9] = data->options[9];
    }
    if (m_Options[10] <= -10000) {
        m_Options[10] = data->options[10];
    }
    if (m_Options[11] <= -10000) {
        m_Options[11] = data->options[11];
    }
    if (m_Options[12] <= -10000) {
        m_Options[12] = data->options[12];
    }
    if (m_Options[13] <= -10000) {
        m_Options[13] = data->options[13];
    }
    if (m_Options[14] <= -10000) {
        m_Options[14] = data->options[14];
    }
    if (m_Options[15] <= -10000) {
        m_Options[15] = data->options[15];
    }
    if (m_Options[16] <= -10000) {
        m_Options[16] = data->options[16];
    }
    if (m_Options[17] <= -10000) {
        m_Options[17] = data->options[17];
    }
    if (m_Options[18] <= -10000) {
        m_Options[18] = data->options[18];
    }
    if (m_Options[19] <= -10000) {
        m_Options[19] = data->options[19];
    }
}

/** Frees the stopped voices when a voice pool is full. */
void Manager::CheckVoicePools() {
    s_Created->m_Mutex.Lock();
    bool voiceFull = m_VoicePool.IsFull();
    bool seqFull = m_SeqVoicePool.IsFull();
    bool vibFull = m_VibVoicePool.IsFull();
    if (voiceFull || seqFull || vibFull) {
        s_Created->m_Mutex.Lock();
        for (Slot* slot = m_Slots.Front(); slot != nullptr;) {
            Slot* next = slot->m_Node.next;
            slot->ReleaseStoppedVoices();
            slot = next;
        }
        s_Created->m_Mutex.Unlock();
    }
    s_Created->m_Mutex.Unlock();
}

/** The number of the sound data called `label`, or of its replacement under a badge or the moon. */
u32 Manager::FindData(const char* label, u32 hash) {
    if (m_MoonMode != 0) {
        const data::ReplaceFlagData* replace = data::FindReplaceFlagData(label, hash, 1);
        if (replace != nullptr && replace->names[m_MoonMode - 1] != nullptr) {
            hash = replace->hashes[m_MoonMode - 1];
            label = replace->names[m_MoonMode - 1];
        }
    }
    if (m_BadgeBGMMode != 0) {
        const data::ReplaceFlagData* replace = data::FindReplaceFlagData(label, hash, 0);
        if (replace != nullptr && replace->names[m_BadgeBGMMode - 1] != nullptr) {
            hash = replace->hashes[m_BadgeBGMMode - 1];
            label = replace->names[m_BadgeBGMMode - 1];
        }
    }
    u32 index = data::GetSeqVoiceDataIndex(label, hash);
    if (index != 0xffffffff) {
        return index | DATA_SEQ_VOICE;
    }
    index = data::GetVibrationDataIndex(label, hash);
    if (index != 0xffffffff) {
        return index | DATA_VIBRATION;
    }
    return data::GetVoiceDataIndex(label, hash) | DATA_VOICE;
}

/** Plays the voice number `index` of the data. */
VoiceHandle Manager::PlayVoiceIndex(const Handle& owner, const char* name, u32 index, const data::VoiceBuffer* sub,
                                    const Handle& actor, const PlayParam& param) {
    if (m_Finalized) {
        VoiceHandle handle;
        return handle;
    }
    s_Created->m_Mutex.Lock();
    CheckVoicePools();
    Voice* voice = nullptr;
    if (index == static_cast<u32>(-1)) {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, index, sub,
                                   const_cast<Handle&>(actor).Get<Actor>(), param);
    } else if ((index & DATA_SEQ_VOICE) != 0) {
        data::SeqVoiceInfo* info;
        const data::SeqVoiceData* data = data::GetSeqVoiceData(index, &info, false);
        voice = m_SeqVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                      sub,
                                      const_cast<Handle&>(actor).Get<Actor>(), param);
    } else if ((index & DATA_VIBRATION) != 0) {
        data::VibrationInfo* info;
        const data::VibrationData* data = data::GetVibrationData(index, &info, false);
        voice = m_VibVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info, nullptr,
                                      sub, const_cast<Handle&>(actor).Get<Actor>(), param);
    } else if ((index & DATA_VOICE) != 0) {
        data::VoiceInfo* info;
        const data::VoiceData* data = data::GetVoiceData(index, &info, false);
        if (data->isAlias != 0) {
            const_cast<PlayParam&>(param).m_Count++;
            if (sub != nullptr) {
                const_cast<data::VoiceBuffer*>(sub)->SetDefaults(data);
                VoiceHandle handle = PlayVoice(owner, name, data->soundLabel, data->soundHash, sub, actor,
                                               param, Handle());
                s_Created->m_Mutex.Unlock();
                return handle;
            } else {
                data::VoiceBuffer* buf = m_VoiceBuffers.Create();
                buf->SetLabels(data);
                VoiceHandle handle = PlayVoice(owner, name, data->soundLabel, data->soundHash,
                                               buf, actor, param, Handle());
                m_VoiceBuffers.FreeIndexFirst(buf);
                s_Created->m_Mutex.Unlock();
                return handle;
            }
        }
        data::VibrationInfo* vibInfo;
        const data::VibrationData* vibData = data::FindVibrationData(data->soundLabel, &vibInfo);
        if (vibData != nullptr) {
            voice = m_VibVoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, vibData, vibInfo, data,
                                       sub, const_cast<Handle&>(actor).Get<Actor>(), param,
                                       static_cast<VoiceBase*>(nullptr));
        } else {
            voice = m_VoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, data,
                                    static_cast<const data::VoiceInfo*>(info), sub,
                                    const_cast<Handle&>(actor).Get<Actor>(), param, static_cast<VoiceBase*>(nullptr));
        }
    } else {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, index, sub,
                                   const_cast<Handle&>(actor).Get<Actor>(), param);
    }
    if (param.m_Prepare) {
        voice->WaitStart();
    }
    if (!voice->UpdateVoice(true)) {
        m_DefaultMaxDistance = voice->GetMaxDistance();
        if (!voice->m_Invalid) {
            voice->Release();
            VoiceHandle handle;
            s_Created->m_Mutex.Unlock();
            return handle;
        }
    }
    {
        VoiceHandle handle;
        handle.Set(voice);
        s_Created->m_Mutex.Unlock();
        return handle;
    }
}

namespace {
/** Makes an object in `pool`; null when the pool is full. */
template <typename T, typename... Args>
T* TryCreate(fnd::FastAlloc<T, 0>& pool, Args... args) {
    if (!pool.HasFree()) {
        return nullptr;
    }
    return pool.template CreateInline<Args&...>(args...);
}

/** Holds the manager's mutex as long as the object lives. */
struct ManagerLock {
    ManagerLock() { s_Created->m_Mutex.Lock(); }
    ~ManagerLock() { s_Created->m_Mutex.Unlock(); }
};
}  // namespace

/** Plays a voice from its data. */
VoiceHandle Manager::PlayVoiceData(const Handle& owner, const char* name, const data::VoiceBuffer* data,
                                   const data::VoiceInfo* info, const Handle& actor, const PlayParam& param,
                                   const Handle& parent) {
    if (m_Finalized) {
        VoiceHandle handle;
        return handle;
    }
    ManagerLock lock;
    CheckVoicePools();
    u32 id = FindData(data->m_SoundLabel, data->m_SoundHash);
    Voice* voice = nullptr;
    if (id == static_cast<u32>(-1)) {
        if (data->m_IsAlias != 0) {
            voice = TryCreate(m_VoicePool, this, const_cast<Handle&>(owner).Get<Slot>(), name, data->m_SoundLabel,
                              data->m_SoundHash, data, const_cast<Handle&>(actor).Get<Actor>(), param,
                              const_cast<Handle&>(parent).Get<VoiceBase>());
        } else {
            voice = TryCreate(m_VoicePool, this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                              const_cast<Handle&>(actor).Get<Actor>(), param,
                              const_cast<Handle&>(parent).Get<VoiceBase>());
        }
    } else if ((id & DATA_SEQ_VOICE) != 0) {
        data::SeqVoiceInfo* seqInfo;
        const data::SeqVoiceData* seqData = data::GetSeqVoiceData(id, &seqInfo, false);
        if (data->m_IsAlias != 0) {
            voice = m_SeqVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, seqData, seqInfo, data,
                                          const_cast<Handle&>(actor).Get<Actor>(), param,
                                          const_cast<Handle&>(parent).Get<VoiceBase>());
        } else {
            voice = m_VoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                             const_cast<Handle&>(actor).Get<Actor>(), param,
                                             const_cast<Handle&>(parent).Get<VoiceBase>());
        }
    } else if ((id & DATA_VIBRATION) != 0) {
        data::VibrationInfo* vibInfo;
        const data::VibrationData* vibData = data::GetVibrationData(id, &vibInfo, false);
        voice = m_VibVoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, vibData, vibInfo, nullptr,
                                            data, const_cast<Handle&>(actor).Get<Actor>(), param,
                                            const_cast<Handle&>(parent).Get<VoiceBase>());
    } else if ((id & DATA_VOICE) != 0) {
        if (data->m_IsAlias != 0) {
            const_cast<PlayParam&>(param).m_Count++;
            VoiceHandle handle =
                PlayVoice(owner, name, data->m_SoundLabel, data->m_SoundHash, data, actor, param, parent);
            return handle;
        }
        data::VibrationInfo* vibInfo;
        const data::VibrationData* vibData = data::FindVibrationData(data->m_SoundLabel, &vibInfo);
        if (vibData != nullptr) {
            voice = m_VibVoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, vibData, vibInfo, nullptr,
                                       data, const_cast<Handle&>(actor).Get<Actor>(), param,
                                       const_cast<Handle&>(parent).Get<VoiceBase>());
        } else {
            voice = m_VoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                    const_cast<Handle&>(actor).Get<Actor>(), param,
                                    const_cast<Handle&>(parent).Get<VoiceBase>());
        }
    } else {
        voice = m_VoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                         const_cast<Handle&>(actor).Get<Actor>(), param,
                                         const_cast<Handle&>(parent).Get<VoiceBase>());
    }
    if (voice != nullptr) {
        if (param.m_Prepare) {
            voice->WaitStart();
        }
        if (!voice->UpdateVoice(true)) {
            m_DefaultMaxDistance = voice->GetMaxDistance();
            if (!voice->m_Invalid) {
                voice->Release();
                VoiceHandle handle;
                return handle;
            }
        }
        {
            VoiceHandle handle;
            handle.Set(voice);
            return handle;
        }
    }
    {
        VoiceHandle handle;
        return handle;
    }
}

/** Plays a voice at a place. */
VoiceHandle Manager::PlayVoicePos(const Handle& owner, f32 x, f32 y, f32 z, const char* name, const char* flag_name,
                                  const data::VoiceBuffer* sub, const PlayParam& param) {
    return PlayVoicePos(owner, name, flag_name, fnd::CalcCrc32(flag_name, 0), x, y, z, sub, param);
}

/** Makes a vibration at a place in the memory `mem`. */
static inline VibVoice* ConstructVibVoicePos(Manager* mgr, Slot* slot, const char* name,
                                             const data::VibrationData* vibData, data::VibrationInfo* vibInfo,
                                             const data::VoiceData* data, const data::VoiceBuffer* sub, PlayParam param,
                                             VoiceBase* parent, f32 x, f32 y, f32 z, VibVoice* mem) {
    return new (mem) VibVoice(mgr, slot, name, vibData, vibInfo, data, sub, x, y, z, param, parent);
}

/** Makes a voice at a place in the memory `mem`. */
static inline Voice* ConstructVoicePos(f32 x, f32 y, f32 z, Manager* mgr, Slot* slot, const char* name,
                                       const data::VoiceData* data, const data::VoiceInfo* info, const data::VoiceBuffer* sub,
                                       PlayParam param, VoiceBase* parent, Voice* mem) {
    return new (mem) Voice(x, y, z, mgr, slot, name, data, info, sub, param, parent);
}

/** Plays a voice at a place. */
VoiceHandle Manager::PlayVoicePos(const Handle& owner, const char* name, const char* flag_name, u32 flag_hash,
                                  f32 x, f32 y, f32 z, const data::VoiceBuffer* sub, const PlayParam& param) {
    if (m_Finalized) {
        VoiceHandle handle;
        return handle;
    }
    s_Created->m_Mutex.Lock();
    CheckVoicePools();
    u32 id = FindData(flag_name, flag_hash);
    Voice* voice = nullptr;
    if (id == static_cast<u32>(-1)) {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, flag_name, flag_hash,
                                   x, y, z, sub, param);
    } else if ((id & DATA_SEQ_VOICE) != 0) {
        data::SeqVoiceInfo* info;
        const data::SeqVoiceData* data = data::GetSeqVoiceData(id, &info, false);
        voice = m_SeqVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                      sub, x, y, z, param);
    } else if ((id & DATA_VIBRATION) != 0) {
        data::VibrationInfo* info;
        const data::VibrationData* data = data::GetVibrationData(id, &info, false);
        voice = m_VibVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                      nullptr, sub, x, y, z, param);
    } else if ((id & DATA_VOICE) != 0) {
        data::VoiceInfo* info;
        const data::VoiceData* data = data::GetVoiceData(id, &info, false);
        if (data->isAlias != 0) {
            const_cast<PlayParam&>(param).m_Count++;
            if (sub != nullptr) {
                const_cast<data::VoiceBuffer*>(sub)->SetDefaults(data);
                VoiceHandle handle = PlayVoicePos(owner, name, data->soundLabel, data->soundHash, x, y, z, sub,
                                                  param);
                s_Created->m_Mutex.Unlock();
                return handle;
            } else {
                data::VoiceBuffer* buf = m_VoiceBuffers.Create();
                buf->SetLabels(data);
                VoiceHandle handle = PlayVoicePos(owner, name, data->soundLabel, data->soundHash, x, y, z,
                                                  buf, param);
                m_VoiceBuffers.FreeIndexFirst(buf);
                s_Created->m_Mutex.Unlock();
                return handle;
            }
        }
        data::VibrationInfo* vibInfo;
        const data::VibrationData* vibData = data::FindVibrationData(data->soundLabel, &vibInfo);
        Slot* slot = const_cast<Handle&>(owner).Get<Slot>();
        if (vibData != nullptr) {
            voice = ConstructVibVoicePos(this, slot, name, vibData, vibInfo, data, sub, param, nullptr, x, y, z,
                                         m_VibVoicePool.m_List.Take());
        } else {
            voice = ConstructVoicePos(x, y, z, this, slot, name, data, info, sub, param, nullptr,
                                      m_VoicePool.m_List.Take());
        }
    } else {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, flag_name, flag_hash,
                                   x, y, z, sub, param);
    }
    if (param.m_Prepare) {
        voice->WaitStart();
    }
    if (!voice->UpdateVoice(true)) {
        m_DefaultMaxDistance = voice->GetMaxDistance();
        if (!voice->m_Invalid) {
            voice->Release();
            VoiceHandle handle;
            s_Created->m_Mutex.Unlock();
            return handle;
        }
    }
    {
        VoiceHandle handle;
        handle.Set(voice);
        s_Created->m_Mutex.Unlock();
        return handle;
    }
}

/** Plays a voice at a place. */
VoiceHandle Manager::PlayVoicePos(const Handle& owner, const char* name, const char* flag_name, const fnd::Vec3& pos,
                                  const data::VoiceBuffer* sub, const PlayParam& param) {
    f32 x = pos.x;
    f32 y = pos.y;
    f32 z = pos.z;
    return PlayVoicePos(owner, name, flag_name, fnd::CalcCrc32(flag_name, 0), x, y, z, sub, param);
}

/** Lets the voice of `actor` fade out, without its data's release if `noRelease`. */
void Manager::StopVoice(Handle& voice, Fade fade, Handle actor, bool noRelease) {
    if (!voice.isValid()) {
        return;
    }
    Voice* target = voice.Get<Voice>();
    target->StopFrom(Fade(fade), actor.Get<Actor>(), noRelease);
}

/** Stops the sound effects of `actor`. */
void Manager::StopAllSE(Fade fade, Handle actor) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->StopAllFrom(Fade(fade), actor.Get<Actor>());
    }
}

/** Lets every sound effect fade out. */
void Manager::StopAllSE(Fade fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->StopAll(Fade(fade));
    }
    for (SoundSignal* signal = m_PlayingSignals.Front(); signal != nullptr; signal = signal->m_Node.next) {
        signal->ClearPause();
    }
    for (EffectSignal* signal = m_PlayingEffectSignals.Front(); signal != nullptr;
         signal = signal->m_Node.next) {
        signal->EnableTrigger();
    }
}

/** Ends the voice of `actor` at once. */
void Manager::KillVoice(Handle& voice, Handle actor) {
    if (!voice.isValid()) {
        return;
    }
    voice.Get<Voice>()->KillFrom(actor.Get<Actor>());
}

/** Whether a voice still plays. */
bool Manager::IsActiveVoice(Handle& voice) {
    if (!voice.isValid()) {
        return false;
    }
    if (voice.Get<Voice>()->IsStopped()) {
        return false;
    }
    return voice.Get<Voice>()->IsActive();
}

/** Restarts the sequence voice `label`. */
void Manager::ResetSeqVoice(const char* label) {
    u32 id = FindData(label, fnd::CalcCrc32(label, 0));
    if ((id & DATA_SEQ_VOICE) != 0) {
        data::SeqVoiceInfo* info;
        const data::SeqVoiceData* voice = data::GetSeqVoiceData(id, &info, false);
        data::ResetSeqVoiceInfo(voice, info);
    }
}

/** How many voices called `name` play. */
s32 Manager::CountVoice(const char* name) {
    s32 count = 0;
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        count += slot->CountVoice(name);
    }
    return count;
}

/** The listener number `index`, or the current one for -1. */
Listener* Manager::GetListener(s32 index) {
    s32 which = index != -1 ? index : m_ListenerIndex;
    return which == 0 ? m_Listeners.Front() : m_Listeners.Back();
}

/** Lets a listener hear again. */
void Manager::EnableListener(s32 index) {
    GetListenerHandle(index).Get<Listener>()->Enable();
}

/** Switches a listener off. */
void Manager::DisableListener(s32 index) {
    GetListenerHandle(index).Get<Listener>()->Disable();
}

/** Puts a listener at a place. */
void Manager::SetListenerPos(f32 x, f32 y, f32 z, s32 index) {
    GetListenerHandle(index).Get<Listener>()->SetPos(x, y, z);
}

/** Sets the direction a listener faces. */
void Manager::SetListenerFront(f32 x, f32 y, f32 z, s32 index) {
    GetListenerHandle(index).Get<Listener>()->SetFront(x, y, z);
}

/** The offset added to the listeners. */
void Manager::SetListenerOffset(f32 x, f32 y, f32 z) {
    m_ListenerOffset.x = x;
    m_ListenerOffset.y = y;
    m_ListenerOffset.z = z;
    m_UseListenerOffset = true;
}

/** Whether the listeners have an offset. */
bool Manager::IsListenerOffset() const {
    return m_UseListenerOffset;
}

/** The offset added to the listeners. */
fnd::Vec3 Manager::GetListenerOffset() const {
    return m_ListenerOffset;
}

/** A handle to the actor `name`; the sound signals take the default one. */
ActorHandle Manager::GetActorHandle(const char* name, s32 group, s32 index) {
    if (m_Finalized) {
        ActorHandle none;
        return none;
    }
    s32 listener = index != -1 ? index : m_ListenerIndex;
    Actor* actor = m_ActorPool.Create(this, name, group, listener);
    s_Created->m_Mutex.Lock();
    m_Actors.PushBack(actor);
    s_Created->m_Mutex.Unlock();
    actor->Update();
    return ActorHandle(actor);
}

/** Releases an actor now or once its voices end, or moves it to the released actors. */
void Manager::ReleaseActor(Handle& actor, bool now) {
    DestroyActor(actor.Get<Actor>(), now);
}

/** The slot `name`, an empty handle if there is none. */
SlotHandle Manager::GetSlotHandle(const char* name) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        if (strcmp(slot->m_Data.m_Name, name) == 0) {
            SlotHandle handle;
            handle.Set(slot);
            return handle;
        }
    }
    SlotHandle handle;
    return handle;
}

/** The slot called `name`. */
Slot* Manager::FindSlot(const char* name) {
    Slot* slot = m_Slots.Front();
    while (slot != nullptr && strcmp(slot->m_Data.m_Name, name) != 0) {
        slot = slot->m_Node.next;
    }
    return slot;
}

/** A handle to the voice called `name` that `actor` plays. */
VoiceHandle Manager::GetVoiceHandle(const char* name, Handle& actor) {
    Actor* owner = actor.Get<Actor>();
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Voice* voice = slot->FindVoice(name, owner);
        if (voice != nullptr) {
            VoiceHandle handle;
            handle.Set(voice);
            return handle;
        }
    }
    VoiceHandle handle;
    return handle;
}

/** A handle to the voice called `name`, whoever plays it. */
VoiceHandle Manager::GetVoiceHandle(const char* name) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Voice* voice = slot->FindVoice(name);
        if (voice != nullptr) {
            VoiceHandle handle;
            handle.Set(voice);
            return handle;
        }
    }
    VoiceHandle handle;
    return handle;
}

/** Sets the volume of every slot but the master. */
void Manager::SetSlotVolume(f32 vol, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetVolume(vol, Fade(fade));
        }
    }
}

/** Changes the second volume of every slot but the master. */
void Manager::SetSlotVolumeEx(f32 vol, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetVolumeEx(vol, fade);
        }
    }
}

/** Changes the third volume of every slot but the master. */
void Manager::SetSlotVolumeExEx(f32 vol, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetVolumeExEx(vol, fade);
        }
    }
}

/** Changes the low-pass filter of every slot but the master. */
void Manager::SetSlotLpf(f32 lpf, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetLpf(lpf, fade);
        }
    }
}

/** Changes what every slot but the master sends to the first effect bus. */
void Manager::SetSlotSendAuxA(f32 send, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetSendAuxA(send, fade);
        }
    }
}

/** Puts an effect in its effect list. */
void Manager::RegisterFx(fx::FxBase* fx) {
    s64 ch = fx->GetChannel();
    if (fx->IsAux()) {
        switch (fx->GetAuxBus()) {
        case 0:
            m_Fx[ch][0].PushBack(fx);
            break;
        case 1:
            m_Fx[ch][1].PushBack(fx);
            break;
        case 2:
            m_Fx[ch][2].PushBack(fx);
            break;
        case 3:
            m_Fx[ch][3].PushBack(fx);
            break;
        case 4:
            m_Fx[ch][4].PushBack(fx);
            break;
        case 5:
            m_Fx[ch][5].PushBack(fx);
            break;
        case 6:
            m_Fx[ch][6].PushBack(fx);
            break;
        case 7:
            m_Fx[ch][7].PushBack(fx);
            break;
        case 8:
            m_Fx[ch][8].PushBack(fx);
            break;
        case 9:
            m_Fx[ch][9].PushBack(fx);
            break;
        case 10:
            m_Fx[ch][10].PushBack(fx);
            break;
        case 11:
            m_Fx[ch][11].PushBack(fx);
            break;
        }
    } else {
        switch (fx->GetBus()) {
        case 0:
            m_Fx[ch][1].PushBack(fx);
            break;
        case 1:
            m_Fx[ch][2].PushBack(fx);
            break;
        case 2:
            m_Fx[ch][3].PushBack(fx);
            break;
        case 3:
            m_Fx[ch][4].PushBack(fx);
            break;
        case 4:
            m_Fx[ch][5].PushBack(fx);
            break;
        case 5:
            m_Fx[ch][6].PushBack(fx);
            break;
        case 6:
            m_Fx[ch][7].PushBack(fx);
            break;
        case 7:
            m_Fx[ch][8].PushBack(fx);
            break;
        case 8:
            m_Fx[ch][9].PushBack(fx);
            break;
        case 9:
            m_Fx[ch][10].PushBack(fx);
            break;
        case 10:
            m_Fx[ch][11].PushBack(fx);
            break;
        }
    }
}

// The effects of one bus: made by the back end, put on `bus` channel `channel` and registered.
// The ones below differ only in the back end's function and its parameters; the Cpu ones are made
// with a priority and are left off the bus and the list when they are a part of another effect.

/** Makes a reverb on `channel` of `bus`. */
Handle Manager::CreateFxReverb(const char* name, s32 option, const fx::ReverbParam* param, s32 channel, s32 bus) {
    fx::FxBase* fx = target::g_Target->CreateFxReverb(name, option, param);
    target::g_Target->AppendEffect(channel, fx, bus);
    fx->SetBus(channel, bus);
    RegisterFx(fx);
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a reverb computed by the processor on `channel` of `bus`. A `child` is only a part of
 * another effect and does not go on the bus.
 */
Handle Manager::CreateFxCpuReverb(const char* name, s32 option, const fx::ReverbParam* param, s32 channel, s32 bus,
                                  s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxCpuReverb(name, option, param, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/** Makes an I3DL2 reverb on `channel` of `bus`. */
Handle Manager::CreateFxI3dl2Reverb(const char* name, s32 option, const fx::I3dl2ReverbParam* param, s32 channel, s32 bus) {
    fx::FxBase* fx = target::g_Target->CreateFxI3dl2Reverb(name, option, param);
    target::g_Target->AppendEffect(channel, fx, bus);
    fx->SetBus(channel, bus);
    RegisterFx(fx);
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes an I3DL2 reverb computed by the processor on `channel` of `bus`. A `child` is only a part
 * of another effect and does not go on the bus.
 */
Handle Manager::CreateFxCpuI3dl2Reverb(const char* name, s32 option, const fx::I3dl2ReverbParam* param, s32 channel, s32 bus,
                                       s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxCpuI3dl2Reverb(name, option, param, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/** Makes a delay on `channel` of `bus`. */
Handle Manager::CreateFxDelay(const char* name, s32 option, const fx::DelayParam* param, s32 channel, s32 bus) {
    fx::FxBase* fx = target::g_Target->CreateFxDelay(name, option, param);
    target::g_Target->AppendEffect(channel, fx, bus);
    fx->SetBus(channel, bus);
    RegisterFx(fx);
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a delay computed by the processor on `channel` of `bus`. A `child` is only a part of
 * another effect and does not go on the bus.
 */
Handle Manager::CreateFxCpuDelay(const char* name, s32 option, const fx::DelayParam* param, s32 channel, s32 bus,
                                 s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxCpuDelay(name, option, param, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a limiter computed by the processor on `channel` of `bus`. A `child` is only a part of
 * another effect and does not go on the bus.
 */
Handle Manager::CreateFxCpuLimiter(const char* name, s32 option, const fx::LimiterParam* param, s32 channel, s32 bus,
                                   s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxCpuLimiter(name, option, param, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/** Makes a light limiter on `channel` of `bus`. */
Handle Manager::CreateFxLightLimiter(const char* name, s32 option, const fx::LightLimiterParam* param, s32 channel, s32 bus) {
    fx::FxBase* fx = target::g_Target->CreateFxLightLimiter(name, option, param);
    target::g_Target->AppendEffect(channel, fx, bus);
    fx->SetBus(channel, bus);
    RegisterFx(fx);
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/** Makes a compressor on `channel` of `bus`. */
Handle Manager::CreateFxCompressor(const char* name, s32 option, const fx::CompressorParam* param, s32 channel, s32 bus) {
    fx::FxBase* fx = target::g_Target->CreateFxCompressor(name, option, param);
    target::g_Target->AppendEffect(channel, fx, bus);
    fx->SetBus(channel, bus);
    RegisterFx(fx);
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a frequency analysis on `channel` of `bus` that drives the equaliser `eq`. A `child` is
 * only a part of another effect and does not go on the bus.
 */
Handle Manager::CreateFxFFT(const char* name, Handle eq, s32 option, s32 channel, s32 bus, s32 priority,
                            bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxFFT(name, eq, option, priority);
    fx->SetBus(channel, bus);
    fx->Apply();
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a frequency analysis on `channel` of `bus` that drives two equalisers. A `child` is only a
 * part of another effect and does not go on the bus.
 */
Handle Manager::CreateFxFFT(const char* name, Handle eq, Handle eq2, s32 option, s32 channel, s32 bus,
                            s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxFFT(name, eq, eq2, option, priority);
    fx->SetBus(channel, bus);
    fx->Apply();
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes the control of the mid-side effect `ms` on `channel` of `bus`. A `child` is only a part of
 * another effect and does not go on the bus.
 */
Handle Manager::CreateFxMSCtrl(const char* name, Handle ms, s32 option, s32 channel, s32 bus, s32 priority,
                               bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxMSCtrl(name, ms, option, priority);
    fx->SetBus(channel, bus);
    fx->Apply();
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes an equaliser on `channel` of `bus`. A `child` is only a part of another effect and does
 * not go on the bus.
 */
Handle Manager::CreateFxEQ(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxEQ(name, option, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a mid-side filter on `channel` of `bus`. A `child` is only a part of another effect and
 * does not go on the bus.
 */
Handle Manager::CreateFxMS(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxMS(name, option, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a mid-side equaliser on `channel` of `bus`. A `child` is only a part of another effect and
 * does not go on the bus.
 */
Handle Manager::CreateFxMSEQ(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxMSEQ(name, option, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a spectrum meter on `channel` of `bus`. A `child` is only a part of another effect and
 * does not go on the bus.
 */
Handle Manager::CreateFxSpectrum(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxSpectrum(name, option, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a muting effect on `channel` of `bus`. A `child` is only a part of another effect and does
 * not go on the bus.
 */
Handle Manager::CreateFxMute(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxMute(name, option, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes an empty effect on `channel` of `bus`. A `child` is only a part of another effect and does
 * not go on the bus.
 */
Handle Manager::CreateFxNone(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxNone(name, option, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a waveform recorder on `channel` of `bus`. A `child` is only a part of another effect and
 * does not go on the bus.
 */
Handle Manager::CreateFxWaveform(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxWaveform(name, option, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/**
 * Makes a speaker filter on `channel` of `bus`. A `child` is only a part of another effect and
 * does not go on the bus.
 */
Handle Manager::CreateFxSpeaker(const char* name, s32 option, s32 channel, s32 bus, s32 priority, bool child) {
    fx::FxBase* fx = target::g_Target->CreateFxSpeaker(name, option, priority);
    fx->SetBus(channel, bus);
    if (!child) {
        target::g_Target->AppendEffect(channel, fx, bus);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/** Makes a bridge of `count` effects on `channel` of `bus`. */
Handle Manager::CreateFxMultiBridge(const char* name, s32 option, s32 channel, s32 bus, s32 priority, s32 count) {
    fx::FxBase* fx = target::g_Target->CreateFxMultiBridge(name, option, priority, count);
    target::g_Target->AppendEffect(channel, fx, bus);
    fx->SetBus(channel, bus);
    RegisterFx(fx);
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/** Makes a bridge of `count` effects on an effect bus of the back end's sub mix. */
Handle Manager::CreateAuxFxMultiBridge(const char* name, s32 type, s32 bus, s32 ch, s32 option, s32 count) {
    fx::FxBase* fx = target::g_Target->CreateFxMultiBridge(name, type, option, count);
    target::g_Target->AppendSubMixEffect(bus, fx, ch);
    fx->SetAuxBus(bus, ch);
    RegisterFx(fx);
    return Handle(fx);
}

/** Puts `fx` on a bus (not in the back end's list when `detached`) and registers it. */
Handle Manager::AddFx(fx::FxBase* fx, s32 bus, s32 ch, bool detached) {
    fx->SetBus(bus, ch);
    if (!detached) {
        target::g_Target->AppendEffect(bus, fx, ch);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/** Registers a made effect on an effect bus; a detached one is only told its bus. */
Handle Manager::AddAuxFx(fx::FxBase* fx, s32 bus, s32 ch, bool detached) {
    fx->SetAuxBus(bus, ch);
    if (!detached) {
        target::g_Target->AppendSubMixEffect(bus, fx, ch);
        RegisterFx(fx);
    }
    Handle handle;
    if (fx != nullptr) {
        handle.Set(fx);
    }
    return handle;
}

/** Takes back an effect it made. */
void Manager::ReleaseFx(fx::FxBase* fx) {
    fx->Disable();
    s32 i = 101;
    while (--i > 0) {
        if (fx->IsRemovable()) {
            break;
        }
        target::g_Target->Sleep(1);
    }
    if (i == 0) {
        g_Proxy->Print("#SoundLibrary warning : Effect remove time out from bus : %s\n", fx->GetName());
    }
    s_Created->m_Mutex.Lock();
    if (fx->IsAux()) {
        target::g_Target->RemoveSubMixEffect(fx->GetAuxBus(), fx, fx->GetChannel());
    } else {
        target::g_Target->RemoveEffect(fx->GetBus(), fx, fx->GetChannel());
    }
    target::g_Target->Sleep(5);
    s64 ch = fx->GetChannel();
    if (fx->IsAux()) {
        switch (fx->GetAuxBus()) {
        case 0:
            m_Fx[ch][0].Erase(fx);
            break;
        case 1:
            m_Fx[ch][1].Erase(fx);
            break;
        case 2:
            m_Fx[ch][2].Erase(fx);
            break;
        case 3:
            m_Fx[ch][3].Erase(fx);
            break;
        case 4:
            m_Fx[ch][4].Erase(fx);
            break;
        case 5:
            m_Fx[ch][5].Erase(fx);
            break;
        case 6:
            m_Fx[ch][6].Erase(fx);
            break;
        case 7:
            m_Fx[ch][7].Erase(fx);
            break;
        case 8:
            m_Fx[ch][8].Erase(fx);
            break;
        case 9:
            m_Fx[ch][9].Erase(fx);
            break;
        case 10:
            m_Fx[ch][10].Erase(fx);
            break;
        case 11:
            m_Fx[ch][11].Erase(fx);
            break;
        }
    } else {
        switch (fx->GetBus()) {
        case 0:
            m_Fx[ch][1].Erase(fx);
            break;
        case 1:
            m_Fx[ch][2].Erase(fx);
            break;
        case 2:
            m_Fx[ch][3].Erase(fx);
            break;
        case 3:
            m_Fx[ch][4].Erase(fx);
            break;
        case 4:
            m_Fx[ch][5].Erase(fx);
            break;
        case 5:
            m_Fx[ch][6].Erase(fx);
            break;
        case 6:
            m_Fx[ch][7].Erase(fx);
            break;
        case 7:
            m_Fx[ch][8].Erase(fx);
            break;
        case 8:
            m_Fx[ch][9].Erase(fx);
            break;
        case 9:
            m_Fx[ch][10].Erase(fx);
            break;
        case 10:
            m_Fx[ch][11].Erase(fx);
            break;
        }
    }
    s_Created->m_Mutex.Unlock();
    fx->~FxBase();
    Free(fx);
}

/** Makes the filter effect of the final mix. */
Handle Manager::CreateFinalMixFx(const char* name, s32 type, s32 option, bool detached) {
    fx::FxBase* fx = target::g_Target->CreateFxFinalMix(name, type, option);
    if (!detached) {
        target::g_Target->AppendFinalMixEffect(fx);
        m_FinalMixFx.PushBack(fx);
    }
    return Handle(fx);
}

/** Makes a simple limiter on the final mix. */
Handle Manager::CreateFinalMixSimpleLimiter(const char* name, s32 type, s32 option, bool detached) {
    fx::FxBase* fx = target::g_Target->CreateFxSimpleLimiter(name, type, option);
    if (!detached) {
        target::g_Target->AppendFinalMixEffect(fx);
        m_FinalMixFx.PushBack(fx);
    }
    return Handle(fx);
}

/** Makes a bridge of `count` effects on the final mix. */
Handle Manager::CreateFinalMixMultiBridge(const char* name, s32 type, s32 option, s32 count) {
    fx::FxBase* fx = target::g_Target->CreateFxMultiBridge(name, type, option, count);
    target::g_Target->AppendFinalMixEffect(fx);
    m_FinalMixFx.PushBack(fx);
    return Handle(fx);
}

/** Takes an effect of the final mix back. */
void Manager::ReleaseFinalMixFx(fx::FxBase* fx) {
    fx->Disable();
    s32 i = 101;
    while (--i > 0) {
        if (fx->IsRemovable()) {
            break;
        }
        target::g_Target->Sleep(1);
    }
    if (i == 0) {
        g_Proxy->Print("#SoundLibrary warning : Effect remove time out from FinalMix : %s\n", fx->GetName());
    }
    s_Created->m_Mutex.Lock();
    target::g_Target->RemoveFinalMixEffect(fx);
    target::g_Target->Sleep(5);
    m_FinalMixFx.Erase(fx);
    s_Created->m_Mutex.Unlock();
    fx->~FxBase();
    Free(fx);
}

/** Makes a sound signal called `name`. */
Handle Manager::CreateSoundSignal(const char* name, s32 group, s32 index) {
    if (m_Finalized) {
        return Handle();
    }
    SoundSignal* signal = m_SoundSignalPool.Create(this, name, group, index);
    s_Created->m_Mutex.Lock();
    m_IdleSignals.PushBack(signal);
    signal->m_State = SIGNAL_IDLE;
    s_Created->m_Mutex.Unlock();
    signal->Update();
    return Handle(signal);
}

/** Takes back the sound signal a handle names. */
void Manager::ReleaseSoundSignal(Handle& signal) {
    DestroySoundSignal(signal.Get<SoundSignal>());
}

/** Makes an effect signal with `channelNum` channels, whose effects `factory` makes. */
Handle Manager::CreateEffectSignal(IEffectSignal* factory, const char* name, s32 channelNum) {
    if (m_Finalized) {
        return Handle();
    }
    EffectSignal* signal = m_EffectSignalPool.Create(this, factory, name, channelNum);
    s_Created->m_Mutex.Lock();
    m_IdleEffectSignals.PushBack(signal);
    s_Created->m_Mutex.Unlock();
    signal->Update();
    return Handle(signal);
}

/** Destroys the effect signal behind a handle. */
void Manager::ReleaseEffectSignal(Handle& signal) {
    DestroyEffectSignal(signal.Get<EffectSignal>());
}

/** The number of the sound data called `label`, or of its replacement under a badge or the moon. */
u32 Manager::FindData(const char* label) {
    return FindData(label, fnd::CalcCrc32(label, 0));
}

/** The number of the sound signal data called `label`. */
u32 Manager::FindSoundSignalData(const char* label) {
    return data::GetSoundSignalDataIndex(label, fnd::CalcCrc32(label, 0)) | DATA_SIGNAL;
}

/** The number of the effect signal data called `label`. */
u32 Manager::FindEffectSignalData(const char* label) {
    return data::GetEffectSignalDataIndex(label, fnd::CalcCrc32(label, 0)) | DATA_SIGNAL;
}

/** The label of the sound signal for animation `name` of `type`. It is kept until the next call. */
const char* Manager::MakeSoundSignalName(const char* type, const char* name, s32 index) {
    char* buf = s_SoundSignalName;
    if (index >= 0) {
        Sprintf(buf, sizeof(s_SoundSignalName), "SSE_%s_%s_%d", type, name, index);
    } else {
        Sprintf(buf, sizeof(s_SoundSignalName), "SSE_%s_%s", type, name);
    }
    return buf;
}

/** The label of the looped sound signal for animation `name` of `type`. */
const char* Manager::MakeSoundSignalLoopName(const char* type, const char* name, s32 index) {
    char* buf = s_SoundSignalLoopName;
    if (index >= 0) {
        Sprintf(buf, sizeof(s_SoundSignalLoopName), "SSEL_%s_%s_%d", type, name, index);
    } else {
        Sprintf(buf, sizeof(s_SoundSignalLoopName), "SSEL_%s_%s", type, name);
    }
    return buf;
}

/** The label of the sound signal for `name`, without a type. It is kept until the next call. */
const char* Manager::MakeSoundSignalName(const char* name) {
    Sprintf(s_SoundSignalShortName, sizeof(s_SoundSignalShortName), "SSE_%s", name);
    return s_SoundSignalShortName;
}

/** The label of the effect signal for `name`. */
const char* Manager::MakeEffectSignalName(const char* name) {
    Sprintf(s_EffectSignalShortName, sizeof(s_EffectSignalShortName), "SSE_%s", name);
    return s_EffectSignalShortName;
}

/** The label of the effect signal for animation `name` of `type`. */
const char* Manager::MakeEffectSignalName(const char* type, const char* name, s32 index) {
    char* buf = s_EffectSignalName;
    if (index >= 0) {
        Sprintf(buf, sizeof(s_EffectSignalName), "SSE_%s_%s_%d", type, name, index);
    } else {
        Sprintf(buf, sizeof(s_EffectSignalName), "SSE_%s_%s", type, name);
    }
    return buf;
}

/** How the vibrations fade with the distance, and the point that distance is measured from. */
void Manager::SetDummySurround(const data::SurroundData& data) {
    s_Created->m_PlayMutex.Lock();
    m_DummySurround = data;
    s_Created->m_PlayMutex.Unlock();
}

/** The distance settings SetDummySurround left. */
data::SurroundData Manager::GetDummySurround() {
    s_Created->m_PlayMutex.Lock();
    data::SurroundData data = m_DummySurround;
    s_Created->m_PlayMutex.Unlock();
    return data;
}

/** The current surround center; the number asked for is not used. */
Manager::SurroundCenter Manager::GetSurroundCenter([[maybe_unused]] s32 index) {
    s_Created->m_PlayMutex.Lock();
    SurroundCenter center = m_SurroundCenters[m_ListenerIndex];
    s_Created->m_PlayMutex.Unlock();
    return center;
}

/** Sets the surround center `index`, or the current one for -1. */
void Manager::SetSurroundCenter(const SurroundCenter& center, s32 index) {
    s_Created->m_PlayMutex.Lock();
    s32 which = index != -1 ? index : m_ListenerIndex;
    m_SurroundCenters[which] = center;
    s_Created->m_PlayMutex.Unlock();
}

/**
 * What plays in place of the sound `name`: under a music badge (`type` 0) or for the moon (1). `name` itself if
 * nothing does.
 */
const char* Manager::ReplaceName(const char* name, s32 type) {
    const s32* mode = &(&m_BadgeBGMMode)[type];
    if (*mode != 0) {
        const data::ReplaceFlagData* replace = data::FindReplaceFlagData(name, type);
        if (replace != nullptr) {
            // The name and the replacements are one run of pointers; the mode picks from it.
            // FAKE: hides the mode from the optimiser, so that it is added to the address in a step of its own.
            FAKE_VALUE(mode);
            const char* replaced = (&replace->name)[*mode];
            if (replaced != nullptr) {
                name = replaced;
            }
        }
    }
    return name;
}

/** Moves an actor to the released ones, which go once their voices have ended. */
void Manager::ReleaseActor(Actor* actor) {
    s_Created->m_Mutex.Lock();
    m_Actors.Erase(actor);
    m_ReleasedActors.PushBack(actor);
    s_Created->m_Mutex.Unlock();
}

/** Marks a sound signal to be destroyed at the next update. */
void Manager::StopSoundSignal(SoundSignal* signal) {
    if (signal->m_State == SIGNAL_IDLE) {
        s_Created->m_Mutex.Lock();
        m_IdleSignals.Erase(signal);
        m_StoppedSignals.PushBack(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
        return;
    }
    if (signal->m_State == SIGNAL_PLAYING) {
        s_Created->m_Mutex.Lock();
        m_PlayingSignals.Erase(signal);
        m_StoppedSignals.PushBack(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
    }
}

/** Puts a sound signal into the update: it follows an animation or a voice now. */
void Manager::PlaySoundSignal(SoundSignal* signal) {
    switch (signal->m_State) {
    case SIGNAL_NONE:
        s_Created->m_Mutex.Lock();
        break;
    case SIGNAL_IDLE:
        s_Created->m_Mutex.Lock();
        m_IdleSignals.Erase(signal);
        break;
    default:
        return;
    }
    m_PlayingSignals.PushBack(signal);
    signal->m_State = SIGNAL_PLAYING;
    s_Created->m_Mutex.Unlock();
}

/** Takes a sound signal out of the update: nothing of it plays. */
void Manager::IdleSoundSignal(SoundSignal* signal) {
    switch (signal->m_State) {
    case SIGNAL_NONE:
        s_Created->m_Mutex.Lock();
        break;
    case SIGNAL_PLAYING:
        s_Created->m_Mutex.Lock();
        m_PlayingSignals.Erase(signal);
        break;
    default:
        return;
    }
    m_IdleSignals.PushBack(signal);
    signal->m_State = SIGNAL_IDLE;
    s_Created->m_Mutex.Unlock();
}

/** Marks an effect signal to be destroyed at the next update. */
void Manager::StopEffectSignal(EffectSignal* signal) {
    for (EffectSignal* it = m_PlayingEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_PlayingEffectSignals.Erase(signal);
            m_StoppedEffectSignals.PushBack(signal);
            s_Created->m_Mutex.Unlock();
            return;
        }
    }
    for (EffectSignal* it = m_IdleEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_IdleEffectSignals.Erase(signal);
            m_StoppedEffectSignals.PushBack(signal);
            s_Created->m_Mutex.Unlock();
            return;
        }
    }
}

/** Puts an effect signal into the update: one of its channels started. */
void Manager::PlayEffectSignal(EffectSignal* signal) {
    for (EffectSignal* it = m_IdleEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_IdleEffectSignals.Erase(signal);
            m_PlayingEffectSignals.PushBack(signal);
            s_Created->m_Mutex.Unlock();
            return;
        }
    }
}

/** Takes an effect signal out of the update: none of its channels plays. */
void Manager::IdleEffectSignal(EffectSignal* signal) {
    for (EffectSignal* it = m_PlayingEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_PlayingEffectSignals.Erase(signal);
            m_IdleEffectSignals.PushBack(signal);
            s_Created->m_Mutex.Unlock();
            return;
        }
    }
}

namespace {

// FAKE: nn::util::SinEst with its constants passed in (see UpdateSurround). The body is the SDK's
// (ReduceRadian, then the polynomial); the sign ReduceRadian reports is not used by the sine.
struct SinEstConstants {
    f32 oneDivided2Pi;
    f32 twoPi;
    f32 piDivided2;
    f32 coefficients[5];
};

/** The sine of `radian`, estimated. */
// FAKE: always_inline: the original has a copy at every use.
__attribute__((always_inline)) inline f32 SinEst(const SinEstConstants& k, f32 radian) {
    f32 rounding = radian >= 0.0f ? 0.5f : -0.5f;
    f32 turns = static_cast<f32>(static_cast<s32>(radian * k.oneDivided2Pi + rounding));
    radian -= k.twoPi * turns;
    if (radian > k.piDivided2) {
        radian = nn::util::detail::FloatPi - radian;
    } else if (radian < -k.piDivided2) {
        radian = -nn::util::detail::FloatPi - radian;
    }
    f32 x = radian;
    f32 x2 = x * x;
    f32 y = k.coefficients[0];
    y = k.coefficients[1] - y * x2;
    y = x2 * y - k.coefficients[2];
    y = k.coefficients[3] + x2 * y;
    y = x2 * y - k.coefficients[4];
    y = x2 * y + 1.0f;
    return x * y;
}

}  // namespace

/** Works out the volume and the pan of a voice from its place and the surround center. */
void Manager::UpdateSurround(Voice* voice) {
    const data::VoiceBuffer* data = voice->m_Data;
    s_Created->m_PlayMutex.Lock();
    f32 lx = m_SurroundCenters[m_ListenerIndex].x;
    f32 ly = m_SurroundCenters[m_ListenerIndex].y;
    f32 lz = m_SurroundCenters[m_ListenerIndex].z;
    s_Created->m_PlayMutex.Unlock();
    fnd::Vec3 listenerPos(lx, ly, lz);

    fnd::Vec3 voicePos = static_cast<Param*>(voice)->GetSurroundPos();
    voicePos.x -= listenerPos.x;
    voicePos.y -= listenerPos.y;
    voicePos.z -= listenerPos.z;
    listenerPos.x = 0.0f;
    listenerPos.y = 0.0f;
    listenerPos.z = 0.0f;
    // FAKE: the sine constants read here, before the surround copy.
    // nn::util::SinEst would read them in each branch.
    const SinEstConstants k = {
        nn::util::detail::Float1Divided2Pi,
        nn::util::detail::Float2Pi,
        nn::util::detail::FloatPiDivided2,
        {nn::util::detail::SinCoefficients[0], nn::util::detail::SinCoefficients[1],
         nn::util::detail::SinCoefficients[2], nn::util::detail::SinCoefficients[3],
         nn::util::detail::SinCoefficients[4]},
    };
    data::SurroundData surround = m_DummySurround;
    f32 angleScale = 90.0f / surround.panAngle;

    f32 distVolume = 1.0f;
    if (data->m_3DVolume != 0) {
        f32 ratio = g_Proxy->GetPlayMode() == PLAY_MODE_FIELD ? data->m_DecayRatio[0] : data->m_DecayRatio[1];
        f32 dist = fnd::Distance(listenerPos, voicePos);
        f32 over = dist - surround.maxVolumeDistance;
        if (dist >= surround.maxVolumeDistance) {
            distVolume = 1.0f - (1.0f - ratio) * (over / surround.unitDistance);
            if (distVolume < 0.01f) {
                distVolume = 0.0f;
            }
        }
    }

    f32 pan = 0.0f;
    if (data->m_3DPan != 0) {
        f32 angle = fnd::Angle(listenerPos, voicePos);
        if (angle >= 180.0f) {
            angle += -360.0f;
        }
        f32 val;
        if (angle < 0.0f) {
            if (angle > -90.0f) {
                val = angleScale * -SinEst(k, -angle * 3.1415927f / 180.0f);
            } else {
                val = angleScale * -SinEst(k, (angle + 180.0f) * 3.1415927f / 180.0f);
            }
            if (val < -1.0f) {
                val = -1.0f;
            }
        } else {
            val = angleScale * SinEst(k, angle * 3.1415927f / 180.0f);
            if (val > 1.0f) {
                val = 1.0f;
            }
        }
        f32 dist = fnd::Distance(listenerPos, voicePos);
        if (dist > surround.interiorSize) {
            dist = surround.interiorSize;
        }
        pan = val * (dist / surround.interiorSize);
    }

    static_cast<Param*>(voice)->SetPan(pan, 0.0f);
    static_cast<Param*>(voice)->SetVolumeRate(distVolume);
}

/** For a voice that keeps its position: does nothing. */
void Manager::UpdateFixedPosition(Voice* voice) {}

/** Adds a sound to the history of what was played. */
void Manager::AddPlayHistory(const char* name, bool start, bool loop, bool stop) {
    if (!g_Proxy->IsPlayHistoryEnabled()) {
        return;
    }
    PlayList* last = m_PlayHistory[PLAY_HISTORY_COUNT - 1];
    if (last != nullptr) {
        m_PlayListPool.FreeIndexFirst(last);
    }
    memmove(&m_PlayHistory[1], &m_PlayHistory[0], sizeof(m_PlayHistory) - sizeof(m_PlayHistory[0]));
    m_PlayHistory[0] = m_PlayListPool.Create(name, start, loop, stop);
}

}  // namespace snd
