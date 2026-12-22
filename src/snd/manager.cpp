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

// The manager's pools. Their destructors follow snd::Manager's in main.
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

// The compiler's instances of the signals' and the play lists' creation (0x710003a3cc, 0x710003b624). The
// voices' (0x7100033d58-0x710003717c) wait for their constructors.
template EffectSignal* FastAlloc<EffectSignal, 0>::Create<Manager*, IEffectSignal*, const char*, s32>(
    Manager*, IEffectSignal*, const char*, s32);
template Manager::PlayList* FastAlloc<Manager::PlayList, 0>::Create<const char*, bool, bool, bool>(const char*, bool,
                                                                                                    bool, bool);
// The voice buffers' release (0x710003454c), out of line for PlayVoice, PlayVoiceIndex and
// PlayVoicePos, which are not written yet (FAKE until they are).
template void FastAlloc<data::VoiceBuffer, 0>::FreeIndexFirst<data::VoiceBuffer>(data::VoiceBuffer*);

}  // namespace fnd

Manager* Manager::s_Instance;
static Manager* s_Created;

// The data of the slot that every voice without one plays through, made by Initialize and again
// by RemoveArchive (0x71024f47b0, 0x71024f4818).
static data::SlotData s_SystemSlotData;
static data::SlotData s_SystemSlotDataReset;

// The buffers the signal names are printed into (0x71024f42a8-0x71024f46a8).
static char s_SoundSignalName[0x100];
static char s_SoundSignalLoopName[0x100];
static char s_SoundSignalShortName[0x100];
static char s_EffectSignalShortName[0x100];
static char s_EffectSignalName[0x100];

// 0x710002db50
Manager::Manager()
    : m_Finalized(true), m_Slots(0x8a0), m_Actors(0x8a0), m_ReleasedActors(0x8a0), m_Listeners(0x8a0),
      m_ReleasedSignals(0x8a0), m_ActiveSignals(0x8a0), m_StoppedSignals(0x8a0),
      m_ReleasedEffectSignals(0x8a0), m_ActiveEffectSignals(0x8a0), m_StoppedEffectSignals(0x8a0),
      m_FinalMixFx(0x8a0), m_Group(nullptr), m_Archive(nullptr), m_FileManager(nullptr),
      m_FileStreamManager(nullptr), m_Effect(nullptr), m_Bus(nullptr), m_VibrationGroup(nullptr),
      m_EvtManager(nullptr), m_TriggerManager(nullptr), m_ActionManager(nullptr), m_Setting(),
      m_DefaultLength(), m_ListenerIndex(0), m_BadgeBGMMode(0), m_MoonMode(0), m_ListenerOffset(),
      m_UseListenerOffset(false), m_MasterVolume(1.0f), m_DummySurround(), m_ListenerParams(), m_PlayHistory() {
    // The dummy surround's interior size is addressed once up front, before the set-up below.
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
    m_DummySurround.fadeTime = 340.0f;
    m_DummySurround.maxVolumeDistance = 1.0f;
    m_DummySurround.unitDistance = 20.0f;
    memset(m_ListenerParams, 0, sizeof(m_ListenerParams));
    // The history is cleared from an empty copy.
    PlayList* emptyHistory[PLAY_HISTORY_COUNT] = {};
    memcpy(m_PlayHistory, emptyHistory, sizeof(m_PlayHistory));
}

// 0x710002f2ec
Manager::~Manager() {
    target::DestroyTarget();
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

// 0x7100030a40
Manager* Manager::Create() {
    Manager* manager = new (Alloc(sizeof(Manager), ALLOC_ALIGNMENT)) Manager();
    s_Created = manager;
    return manager;
}

// 0x7100030a8c
Manager* Manager::GetInstance() {
    return s_Created;
}

// 0x7100030a98
void Manager::Initialize() {
    s_SystemSlotData.parent = nullptr;
    s_SystemSlotData.name = "__SystemSlot";
    s_SystemSlotData.index = -1;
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

// 0x7100030d1c
bool Manager::IsDisabled() {
    return static_cast<target::BaseNX*>(target::g_Target)->m_Finalized;
}

// 0x7100030d30
void Manager::Update() {
    target::g_Target->UpdateFrameTime();
    m_FileManager->Finalize();
    // FIXME: the calls below are named after the functions data/functions.csv puts at the
    // addresses this function calls; several are finalizers folded with code of the same shape.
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
    for (SoundSignal* signal = m_ReleasedSignals.Front(); signal != nullptr;) {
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
    for (EffectSignal* signal = m_ReleasedEffectSignals.Front(); signal != nullptr;) {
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

// 0x7100030f38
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

// 0x71000311fc
void Manager::UpdateSlots() {
    for (Slot* slot = m_Slots.Front(); slot != nullptr;) {
        Slot* next = slot->m_Node.next;
        slot->UpdateSeqVoices();
        slot = next;
    }
}

// 0x7100031230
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

// 0x7100031588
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

// Inlined into its callers.
inline void Manager::CopySetting() {
    m_Setting = *data::GetSettingData();
}

// 0x7100031624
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

// 0x7100031c14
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

// 0x7100031c7c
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
    while (m_ReleasedSignals.Back() != nullptr) {
        DestroySoundSignal(m_ReleasedSignals.Back());
    }
    while (m_ActiveSignals.Back() != nullptr) {
        DestroyActiveSoundSignal(m_ActiveSignals.Back());
    }
    while (m_StoppedSignals.Back() != nullptr) {
        DestroyStoppedSoundSignal(m_StoppedSignals.Back());
    }
    while (m_ReleasedEffectSignals.Back() != nullptr) {
        DestroyEffectSignal(m_ReleasedEffectSignals.Back());
    }
    while (m_ActiveEffectSignals.Back() != nullptr) {
        DestroyActiveEffectSignal(m_ActiveEffectSignals.Back());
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
            for (s32 ch = 0; ch < g_Proxy->GetFxChannelCount(); ch++) {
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
        s_SystemSlotDataReset.parent = nullptr;
        s_SystemSlotDataReset.index = -1;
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

// 0x71000321f4
void Manager::KillAllSE() {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->KillAll();
    }
}

// 0x7100032228
void Manager::DestroySoundSignal(SoundSignal* signal) {
    if (signal->m_State == SIGNAL_STOPPED) {
        s_Created->m_Mutex.Lock();
        m_StoppedSignals.Erase(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
        m_SoundSignalPool.FreeIndexFirst(signal);
        return;
    }
    if (signal->m_State == SIGNAL_RELEASED) {
        s_Created->m_Mutex.Lock();
        m_ReleasedSignals.Erase(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
        m_SoundSignalPool.FreeIndexFirst(signal);
        return;
    }
    if (signal->m_State == SIGNAL_ACTIVE) {
        s_Created->m_Mutex.Lock();
        m_ActiveSignals.Erase(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
        m_SoundSignalPool.FreeIndexFirst(signal);
    }
}

// 0x7100032418
void Manager::DestroyActiveSoundSignal(SoundSignal* signal) {
    s_Created->m_Mutex.Lock();
    m_ActiveSignals.Erase(signal);
    signal->m_State = SIGNAL_STOPPED;
    s_Created->m_Mutex.Unlock();
    m_SoundSignalPool.Destroy(signal);
}

// 0x7100032514
void Manager::DestroyStoppedSoundSignal(SoundSignal* signal) {
    s_Created->m_Mutex.Lock();
    m_StoppedSignals.Erase(signal);
    signal->m_State = SIGNAL_STOPPED;
    s_Created->m_Mutex.Unlock();
    m_SoundSignalPool.Destroy(signal);
}

// 0x7100032610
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
    for (EffectSignal* it = m_ActiveEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_ActiveEffectSignals.Erase(signal);
            s_Created->m_Mutex.Unlock();
            m_EffectSignalPool.FreeIndexFirst(signal);
            return;
        }
    }
    for (EffectSignal* it = m_ReleasedEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_ReleasedEffectSignals.Erase(signal);
            s_Created->m_Mutex.Unlock();
            m_EffectSignalPool.FreeIndexFirst(signal);
            return;
        }
    }
}

// 0x7100032830
void Manager::DestroyActiveEffectSignal(EffectSignal* signal) {
    s_Created->m_Mutex.Lock();
    m_ActiveEffectSignals.Erase(signal);
    s_Created->m_Mutex.Unlock();
    m_EffectSignalPool.Destroy(signal);
}

// 0x7100032924
void Manager::DestroyStoppedEffectSignal(EffectSignal* signal) {
    s_Created->m_Mutex.Lock();
    m_StoppedEffectSignals.Erase(signal);
    s_Created->m_Mutex.Unlock();
    m_EffectSignalPool.Destroy(signal);
}

// 0x7100032a18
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
    m_ActorPool.Destroy(actor);
}

// 0x7100032b44
void Manager::DestroyReleasedActor(Actor* actor) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->KillAllFrom(actor);
    }
    s_Created->m_Mutex.Lock();
    m_ReleasedActors.Erase(actor);
    s_Created->m_Mutex.Unlock();
    m_ActorPool.Destroy(actor);
}

// 0x7100032c58
void Manager::ReleaseListener(Listener* listener) {
    s_Created->m_Mutex.Lock();
    m_Listeners.Erase(listener);
    s_Created->m_Mutex.Unlock();
    m_ListenerPool.Destroy(listener);
}

// 0x7100032d4c
void Manager::ReleaseSlot(Slot* slot) {
    s_Created->m_Mutex.Lock();
    m_Slots.Erase(slot);
    s_Created->m_Mutex.Unlock();
    m_SlotPool.Destroy(slot);
}

// 0x7100032e44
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

// 0x71000330c4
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

// 0x7100033314
void Manager::AddArchiveFromMemory(const char* name, const void* data, size_t size, const char* path) {
    s_Created->m_Mutex.Lock();
    CopySetting();
    target::g_Target->AddAddonArchive(name, data, size, path);
    s_Created->m_Mutex.Unlock();
}

// 0x71000333bc
void Manager::RenameArchive(const char* name, const char* newName) {
    s_Created->m_Mutex.Lock();
    target::g_Target->RemoveAddonArchive(name, newName);
    s_Created->m_Mutex.Unlock();
}

// 0x710003341c
void Manager::LoadArchive(const char* name, const char* path, bool content) {
    m_Archive->Open(path, name, content);
}

// 0x7100033434
void Manager::SetMasterVolume(f32 volume) {
    m_MasterVolume = volume;
    target::g_Target->SetMasterVolume(volume);
}

// 0x7100033450
f32 Manager::GetMasterVolume() const {
    return m_MasterVolume;
}

// 0x7100033458
void Manager::SetSound3DEngine(target::Sound3DEngineNX* engine, s32 archive, s32 index) {
    target::g_Target->SetSound3DEngine(engine, archive, index);
}

// FAKE (docs/FAKES.md): this pool function is spelled out so that it can be noinline. Main keeps it
// out of line (0x7100033d58) for PlayVoice's two calls; once PlayVoiceData builds its voices
// inline (see FastAlloc::CreateInline), LTO would fold it into PlayVoice.
template <>
template <>
__attribute__((noinline)) Voice* fnd::FastAlloc<Voice, 0>::Create(Manager* manager, Slot* slot, const char* name,
                                                                  const char* flag_name, int flag_hash,
                                                                  const char* sub_name, Actor* actor, PlayParam param,
                                                                  VoiceBase* listener) {
    nn::os::LockMutex(&m_List.m_Mutex);
    nn::os::LockMutex(&m_List.m_Mutex);
    u16 used = m_List.m_Used;
    u16 capacity = m_List.m_Capacity;
    nn::os::UnlockMutex(&m_List.m_Mutex);
    if (used >= capacity) {
        AbortFull(&m_List.m_Mutex);
        nn::diag::detail::AbortImpl();
    }
    u16 index = m_List.m_Indices[m_List.m_Used];
    m_List.m_Indices[m_List.m_Used++] = 0xffff;
    Voice* item = reinterpret_cast<Voice*>(reinterpret_cast<u8*>(m_List.m_Buffer) + static_cast<size_t>(index) * sizeof(Voice));
    nn::os::UnlockMutex(&m_List.m_Mutex);
    return new (item) Voice(manager, slot, name, flag_name, flag_hash, sub_name, actor, param, listener);
}

// 0x7100033470
VoiceHandle Manager::PlayVoice(const Handle& owner, const char* name, const char* flag_name, const char* sub_name,
                               const Handle& actor, const PlayParam& param, const Handle& listener) {
    return PlayVoice(owner, name, flag_name, fnd::CalcCrc32(flag_name, 0), sub_name, actor, param, listener);
}

// 0x710003350c
VoiceHandle Manager::PlayVoice(const Handle& owner, const char* name, const char* flag_name, u32 flag_hash,
                               const char* sub_name, const Handle& actor, const PlayParam& param,
                               const Handle& listener) {
    if (m_Finalized) {
        VoiceHandle handle;
        return handle;
    }
    s_Created->m_Mutex.Lock();
    CheckVoicePools();
    u32 id = FindData(flag_name, flag_hash);
    Voice* voice = nullptr;
    if (id == static_cast<u32>(-1)) {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, flag_name, static_cast<s32>(flag_hash),
                                   sub_name, const_cast<Handle&>(actor).Get<Actor>(), param,
                                   const_cast<Handle&>(listener).Get<VoiceBase>());
    }
    // One info slot for the three data kinds, scoped to the whole function so that every return
    // path shares its cleanup (and with it the single mutex-unlock tail).
    union {
        data::SeqVoiceInfo* seq;
        data::VibrationInfo* vib;
        data::VoiceInfo* voice;
    } info;
    if (id == static_cast<u32>(-1)) {
    } else if ((id & 0x02000000) != 0) {
        const data::SeqVoiceData* data = data::GetSeqVoiceData(id, &info.seq, false);
        voice = m_SeqVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info.seq,
                                      reinterpret_cast<const data::VoiceBuffer*>(sub_name),
                                      const_cast<Handle&>(actor).Get<Actor>(), param,
                                      const_cast<Handle&>(listener).Get<Listener>());
    } else if ((id & 0x08000000) != 0) {
        const data::VibrationData* data = data::GetVibrationData(id, &info.vib, false);
        voice = m_VibVoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info.vib, nullptr,
                                      sub_name, const_cast<Handle&>(actor).Get<Actor>(), param,
                                      const_cast<Handle&>(listener).Get<VoiceBase>());
    } else if ((id & 0x01000000) != 0) {
        const data::VoiceData* data = data::GetVoiceData(id, &info.voice, false);
        if (data->m_StreamType != 0) {
            const_cast<PlayParam&>(param).m_Count++;
            if (sub_name != nullptr) {
                data::VoiceBuffer* sub = reinterpret_cast<data::VoiceBuffer*>(const_cast<char*>(sub_name));
                sub->SetDefaults(data);
                VoiceHandle handle = PlayVoice(owner, name, data->m_SoundLabel, data->m_PlayType, sub_name, actor,
                                               param, listener);
                s_Created->m_Mutex.Unlock();
                return handle;
            } else {
                data::VoiceBuffer* buf = m_VoiceBuffers.Create();
                buf->SetLabels(data);
                VoiceHandle handle = PlayVoice(owner, name, data->m_SoundLabel, data->m_PlayType,
                                               reinterpret_cast<const char*>(buf), actor, param, listener);
                m_VoiceBuffers.Free(buf);
                s_Created->m_Mutex.Unlock();
                return handle;
            }
        }
        data::VibrationInfo* vibInfo;
        const data::VibrationData* vibData = data::FindVibrationData(data->m_SoundLabel, &vibInfo);
        if (vibData != nullptr) {
            voice = m_VibVoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, vibData, vibInfo, data,
                                         sub_name, const_cast<Handle&>(actor).Get<Actor>(), param,
                                         const_cast<Handle&>(listener).Get<VoiceBase>());
        } else {
            voice = m_VoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info.voice, sub_name,
                                      const_cast<Handle&>(actor).Get<Actor>(), param,
                                      const_cast<Handle&>(listener).Get<VoiceBase>());
        }
    } else {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, flag_name, static_cast<s32>(flag_hash),
                                   sub_name, const_cast<Handle&>(actor).Get<Actor>(), param,
                                   const_cast<Handle&>(listener).Get<VoiceBase>());
    }
    if (param.m_Prepare) {
        static_cast<Voice*>(voice)->WaitStart();
    }
    if (!voice->UpdateVoice(true)) {
        m_DefaultLength = voice->GetDistance();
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
inline void CopyLabel(char* dst, const char* src) {
    if (src != nullptr) {
        strcpy(dst, src);
    } else {
        dst[0] = '\0';
    }
}
}  // namespace

// 0x71000340e8
void data::VoiceBuffer::SetLabels(const VoiceData* data) {
    CopyLabel(m_Name, data->name);
    m_Kind = data->hash;
    CopyLabel(m_LabelName, data->name);
    m_LabelKind = data->hash;
    CopyLabel(m_SlotName, data->slotName);
    CopyLabel(m_SubSlotName, data->subSlotName);
    CopyLabel(m_SubSlot2Name, data->subSlot2Name);
    CopyLabel(m_ItemName, data->itemName);
    CopyLabel(m_SoundLabel, data->m_SoundLabel);
    m_PlayType = data->m_PlayType;
    m_SeqLoop = data->m_SeqLoop;
    m_NoSound = data->m_NoSound;
    m_Loop = data->m_Loop;
    m_Volume = data->m_Volume;
    m_VolumeMode1 = data->m_VolumeMode1;
    m_VolumeMode2 = data->m_VolumeMode2;
    m_OutputVolume[0] = data->m_OutputVolume[0];
    m_OutputVolume[1] = data->m_OutputVolume[1];
    m_OutputVolume[2] = data->m_OutputVolume[2];
    m_PositionVolume = data->m_PositionVolume;
    m_SlotLimit = data->m_SlotLimit;
    CopyLabel(m_FlagName, data->flagName);
    m_FlagId = data->flagId;
    m_Priority = data->m_Priority;
    m_KeepOldest = data->m_KeepOldest;
    m_UseSwitch = data->m_UseSwitch;
    m_DecimationTime = data->m_DecimationTime;
    m_DecimationRange = data->m_DecimationRange;
    m_DecimationVolume = data->m_DecimationVolume;
    m_DecimationLpf = data->m_DecimationLpf;
    m_StreamType = data->m_StreamType;
    m_DelayType = data->delayType;
    m_BaseVolume = data->delay;
    m_Pitch = data->m_Pitch;
    m_Pan = data->m_Pan;
    m_Span = data->m_Span;
    m_Delay = data->m_Delay;
    m_StartOffset = data->m_StartOffset;
    m_RandomOffset = data->m_RandomOffset;
    m_MaxTime = data->m_MaxTime;
    for (s32 i = 0; i < 5; i++) {
        m_Envelope[i] = data->m_Envelope[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomVolume[i] = data->m_RandomVolume[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomPitch[i] = data->m_RandomPitch[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomPan[i] = data->m_RandomPan[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomSpan[i] = data->m_RandomSpan[i];
    }
    for (s32 i = 0; i < 2; i++) {
        m_RandomDelay[i] = data->m_RandomDelay[i];
    }
    for (s32 i = 0; i < 4; i++) {
        m_VolumeSwing[i] = data->m_VolumeSwing[i];
    }
    for (s32 i = 0; i < 4; i++) {
        m_PitchSwing[i] = data->m_PitchSwing[i];
    }
    for (s32 i = 0; i < 4; i++) {
        m_SpanSwing[i] = data->m_SpanSwing[i];
    }
    m_Lpf = data->m_Lpf;
    m_BiquadType = data->m_BiquadType;
    m_Biquad = data->m_Biquad;
    m_OutputScale = data->m_OutputScale;
    m_SendAuxA = data->m_SendAuxA;
    m_SendAuxB = data->m_SendAuxB;
    m_SendAuxC = data->m_SendAuxC;
    m_SubMixSendA = data->m_SubMixSendA;
    m_SubMixSendB = data->m_SubMixSendB;
    m_3DVolume = data->m_3DVolume;
    m_3DPan = data->m_3DPan;
    m_3DSpan = data->m_3DSpan;
    m_3DBiquad = data->m_3DBiquad;
    m_3DPriority = data->m_3DPriority;
    m_DecayCurve = data->m_DecayCurve;
    m_DecayRatio[0] = data->m_DecayRatio[0];
    m_DecayRatio[1] = data->m_DecayRatio[1];
    m_DopplerFactor = data->m_DopplerFactor;
    m_UserParam = data->m_UserParam;
    m_ActorParamA = data->m_ActorParam[0];
    m_ActorParamB = data->m_ActorParam[1];
    CopyLabel(m_EffectSignalName, data->m_EffectSignalName);
    m_EffectSignalId = data->m_EffectSignalId;
    CopyLabel(m_EventName, data->m_EventName);
    m_EventId = data->m_EventId;
    CopyLabel(m_SignalName, data->m_SignalName);
    m_SignalOffset = data->m_SignalOffset;
    m_SignalOffsetMode = data->m_SignalOffsetMode;
    memcpy(m_Options, data->m_Options, sizeof(m_Options));
}

// 0x71000345b8
void data::VoiceBuffer::SetDefaults(const VoiceData* data) {
    if (m_SeqLoop <= -10000) { m_SeqLoop = data->m_SeqLoop; }
    if (m_NoSound <= -10000) { m_NoSound = data->m_NoSound; }
    if (m_Loop <= -10000) { m_Loop = data->m_Loop; }
    if (m_Volume <= UNSET_VALUE) { m_Volume = data->m_Volume; }
    if (m_VolumeMode1 <= UNSET_VALUE) { m_VolumeMode1 = data->m_VolumeMode1; }
    if (m_VolumeMode2 <= UNSET_VALUE) { m_VolumeMode2 = data->m_VolumeMode2; }
    for (s32 i = 0; i < 3; i++) {
        if (m_OutputVolume[i] <= UNSET_VALUE) { m_OutputVolume[i] = data->m_OutputVolume[i]; }
    }
    if (m_PositionVolume <= UNSET_VALUE) { m_PositionVolume = data->m_PositionVolume; }
    if (m_SlotLimit <= -10000) { m_SlotLimit = data->m_SlotLimit; }
    if (m_Priority <= -10000) { m_Priority = data->m_Priority; }
    if (m_KeepOldest <= -10000) { m_KeepOldest = data->m_KeepOldest; }
    if (m_UseSwitch <= -10000) { m_UseSwitch = data->m_UseSwitch; }
    if (m_DecimationTime <= UNSET_VALUE) { m_DecimationTime = data->m_DecimationTime; }
    if (m_DecimationRange <= UNSET_VALUE) { m_DecimationRange = data->m_DecimationRange; }
    if (m_DecimationVolume <= UNSET_VALUE) { m_DecimationVolume = data->m_DecimationVolume; }
    if (m_DecimationLpf <= UNSET_VALUE) { m_DecimationLpf = data->m_DecimationLpf; }
    if (m_DelayType <= -10000) { m_DelayType = data->delayType; }
    if (m_BaseVolume <= UNSET_VALUE) { m_BaseVolume = data->delay; }
    if (m_Pitch <= UNSET_VALUE) { m_Pitch = data->m_Pitch; }
    if (m_Pan <= UNSET_VALUE) { m_Pan = data->m_Pan; }
    if (m_Span <= UNSET_VALUE) { m_Span = data->m_Span; }
    if (m_Delay <= UNSET_VALUE) { m_Delay = data->m_Delay; }
    if (m_StartOffset <= UNSET_VALUE) { m_StartOffset = data->m_StartOffset; }
    if (m_RandomOffset <= UNSET_VALUE) { m_RandomOffset = data->m_RandomOffset; }
    if (m_MaxTime <= UNSET_VALUE) { m_MaxTime = data->m_MaxTime; }
    for (s32 i = 0; i < 5; i++) {
        if (m_Envelope[i] <= UNSET_VALUE) { m_Envelope[i] = data->m_Envelope[i]; }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomVolume[i] <= UNSET_VALUE) { m_RandomVolume[i] = data->m_RandomVolume[i]; }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomPitch[i] <= UNSET_VALUE) { m_RandomPitch[i] = data->m_RandomPitch[i]; }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomPan[i] <= UNSET_VALUE) { m_RandomPan[i] = data->m_RandomPan[i]; }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomSpan[i] <= UNSET_VALUE) { m_RandomSpan[i] = data->m_RandomSpan[i]; }
    }
    for (s32 i = 0; i < 2; i++) {
        if (m_RandomDelay[i] <= UNSET_VALUE) { m_RandomDelay[i] = data->m_RandomDelay[i]; }
    }
    for (s32 i = 0; i < 4; i++) {
        if (m_VolumeSwing[i] <= UNSET_VALUE) { m_VolumeSwing[i] = data->m_VolumeSwing[i]; }
    }
    for (s32 i = 0; i < 4; i++) {
        if (m_PitchSwing[i] <= UNSET_VALUE) { m_PitchSwing[i] = data->m_PitchSwing[i]; }
    }
    for (s32 i = 0; i < 4; i++) {
        if (m_SpanSwing[i] <= UNSET_VALUE) { m_SpanSwing[i] = data->m_SpanSwing[i]; }
    }
    if (m_Lpf <= UNSET_VALUE) { m_Lpf = data->m_Lpf; }
    if (m_BiquadType <= -10000) { m_BiquadType = data->m_BiquadType; }
    if (m_Biquad <= UNSET_VALUE) { m_Biquad = data->m_Biquad; }
    if (m_OutputScale <= UNSET_VALUE) { m_OutputScale = data->m_OutputScale; }
    if (m_SendAuxA <= UNSET_VALUE) { m_SendAuxA = data->m_SendAuxA; }
    if (m_SendAuxB <= UNSET_VALUE) { m_SendAuxB = data->m_SendAuxB; }
    if (m_SendAuxC <= UNSET_VALUE) { m_SendAuxC = data->m_SendAuxC; }
    if (m_SubMixSendA <= UNSET_VALUE) { m_SubMixSendA = data->m_SubMixSendA; }
    if (m_SubMixSendB <= UNSET_VALUE) { m_SubMixSendB = data->m_SubMixSendB; }
    if (m_3DVolume <= -10000) { m_3DVolume = data->m_3DVolume; }
    if (m_3DPan <= -10000) { m_3DPan = data->m_3DPan; }
    if (m_3DSpan <= -10000) { m_3DSpan = data->m_3DSpan; }
    if (m_3DBiquad <= -10000) { m_3DBiquad = data->m_3DBiquad; }
    if (m_3DPriority <= -10000) { m_3DPriority = data->m_3DPriority; }
    if (m_DecayCurve <= -10000) { m_DecayCurve = data->m_DecayCurve; }
    if (m_DecayRatio[0] <= UNSET_VALUE) { m_DecayRatio[0] = data->m_DecayRatio[0]; }
    if (m_DecayRatio[1] <= UNSET_VALUE) { m_DecayRatio[1] = data->m_DecayRatio[1]; }
    if (m_DopplerFactor <= -10000) { m_DopplerFactor = data->m_DopplerFactor; }
    if (m_UserParam <= -10000) { m_UserParam = data->m_UserParam; }
    if (m_ActorParamA <= UNSET_VALUE) { m_ActorParamA = data->m_ActorParam[0]; }
    if (m_ActorParamB <= UNSET_VALUE) { m_ActorParamB = data->m_ActorParam[1]; }
    if (m_EffectSignalName[0] == '\0') {
        CopyLabel(m_EffectSignalName, data->m_EffectSignalName);
        m_EffectSignalId = data->m_EffectSignalId;
    }
    if (m_EventName[0] == '\0') {
        CopyLabel(m_EventName, data->m_EventName);
        m_EventId = data->m_EventId;
    }
    if (m_SignalName[0] == '\0') {
        CopyLabel(m_SignalName, data->m_SignalName);
    }
    if (m_SignalOffset <= -10000) { m_SignalOffset = data->m_SignalOffset; }
    if (m_SignalOffsetMode <= -10000) { m_SignalOffsetMode = data->m_SignalOffsetMode; }
    if (m_Options[0] <= -10000) { m_Options[0] = data->m_Options[0]; }
    if (m_Options[1] <= -10000) { m_Options[1] = data->m_Options[1]; }
    if (m_Options[2] <= -10000) { m_Options[2] = data->m_Options[2]; }
    if (m_Options[3] <= -10000) { m_Options[3] = data->m_Options[3]; }
    if (m_Options[4] <= -10000) { m_Options[4] = data->m_Options[4]; }
    if (m_Options[5] <= -10000) { m_Options[5] = data->m_Options[5]; }
    if (m_Options[6] <= -10000) { m_Options[6] = data->m_Options[6]; }
    if (m_Options[7] <= -10000) { m_Options[7] = data->m_Options[7]; }
    if (m_Options[8] <= -10000) { m_Options[8] = data->m_Options[8]; }
    if (m_Options[9] <= -10000) { m_Options[9] = data->m_Options[9]; }
    if (m_Options[10] <= -10000) { m_Options[10] = data->m_Options[10]; }
    if (m_Options[11] <= -10000) { m_Options[11] = data->m_Options[11]; }
    if (m_Options[12] <= -10000) { m_Options[12] = data->m_Options[12]; }
    if (m_Options[13] <= -10000) { m_Options[13] = data->m_Options[13]; }
    if (m_Options[14] <= -10000) { m_Options[14] = data->m_Options[14]; }
    if (m_Options[15] <= -10000) { m_Options[15] = data->m_Options[15]; }
    if (m_Options[16] <= -10000) { m_Options[16] = data->m_Options[16]; }
    if (m_Options[17] <= -10000) { m_Options[17] = data->m_Options[17]; }
    if (m_Options[18] <= -10000) { m_Options[18] = data->m_Options[18]; }
    if (m_Options[19] <= -10000) { m_Options[19] = data->m_Options[19]; }
}

// 0x7100033b60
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

// 0x7100033c54
u32 Manager::FindData(const char* label, u32 hash) {
    if (m_MoonMode != 0) {
        const data::ReplaceData* replace = data::FindReplaceFlagData(label, hash, 1);
        if (replace != nullptr && replace->names[m_MoonMode - 1] != nullptr) {
            hash = replace->hashes[m_MoonMode - 1];
            label = replace->names[m_MoonMode - 1];
        }
    }
    if (m_BadgeBGMMode != 0) {
        const data::ReplaceData* replace = data::FindReplaceFlagData(label, hash, 0);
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

// 0x710003582c
VoiceHandle Manager::PlayVoiceIndex(const Handle& owner, const char* name, u32 index, const char* sub_name,
                                    const Handle& actor, const PlayParam& param) {
    if (m_Finalized) {
        VoiceHandle handle;
        return handle;
    }
    s_Created->m_Mutex.Lock();
    CheckVoicePools();
    Voice* voice = nullptr;
    if (index == static_cast<u32>(-1)) {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, index, sub_name,
                                   const_cast<Handle&>(actor).Get<Actor>(), param);
    } else if ((index & 0x02000000) != 0) {
        data::SeqVoiceInfo* info;
        const data::SeqVoiceData* data = data::GetSeqVoiceData(index, &info, false);
        voice = m_SeqVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                      reinterpret_cast<const data::VoiceBuffer*>(sub_name),
                                      const_cast<Handle&>(actor).Get<Actor>(), param);
    } else if ((index & 0x08000000) != 0) {
        data::VibrationInfo* info;
        const data::VibrationData* data = data::GetVibrationData(index, &info, false);
        voice = m_VibVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info, nullptr,
                                      sub_name, const_cast<Handle&>(actor).Get<Actor>(), param);
    } else if ((index & 0x01000000) != 0) {
        data::VoiceInfo* info;
        const data::VoiceData* data = data::GetVoiceData(index, &info, false);
        if (data->m_StreamType != 0) {
            const_cast<PlayParam&>(param).m_Count++;
            if (sub_name != nullptr) {
                data::VoiceBuffer* sub = reinterpret_cast<data::VoiceBuffer*>(const_cast<char*>(sub_name));
                sub->SetDefaults(data);
                VoiceHandle handle = PlayVoice(owner, name, data->m_SoundLabel, data->m_PlayType, sub_name, actor,
                                               param, Handle());
                s_Created->m_Mutex.Unlock();
                return handle;
            } else {
                data::VoiceBuffer* buf = m_VoiceBuffers.Create();
                buf->SetLabels(data);
                VoiceHandle handle = PlayVoice(owner, name, data->m_SoundLabel, data->m_PlayType,
                                               reinterpret_cast<const char*>(buf), actor, param, Handle());
                m_VoiceBuffers.FreeIndexFirst(buf);
                s_Created->m_Mutex.Unlock();
                return handle;
            }
        }
        data::VibrationInfo* vibInfo;
        const data::VibrationData* vibData = data::FindVibrationData(data->m_SoundLabel, &vibInfo);
        if (vibData != nullptr) {
            voice = m_VibVoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, vibData, vibInfo, data,
                                       sub_name, const_cast<Handle&>(actor).Get<Actor>(), param,
                                       static_cast<VoiceBase*>(nullptr));
        } else {
            voice = m_VoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, data,
                                    static_cast<const data::VoiceInfo*>(info), sub_name,
                                    const_cast<Handle&>(actor).Get<Actor>(), param, static_cast<VoiceBase*>(nullptr));
        }
    } else {
        voice = m_VoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, index, sub_name,
                                   const_cast<Handle&>(actor).Get<Actor>(), param);
    }
    if (param.m_Prepare) {
        voice->WaitStart();
    }
    if (!voice->UpdateVoice(true)) {
        m_DefaultLength = voice->GetDistance();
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

// 0x71000360a4
VoiceHandle Manager::PlayVoiceData(const Handle& owner, const char* name, const char* flag_name,
                                   const data::VoiceInfo* info, const Handle& actor, const PlayParam& param,
                                   const Handle& listener) {
    if (m_Finalized) {
        return VoiceHandle();
    }
    s_Created->m_Mutex.Lock();
    CheckVoicePools();
    const data::VoiceBuffer* buf = reinterpret_cast<const data::VoiceBuffer*>(flag_name);
    const data::VoiceData* voiceData = reinterpret_cast<const data::VoiceData*>(flag_name);
    u32 id = FindData(buf->m_SoundLabel, buf->m_PlayType);
    Voice* voice = nullptr;
    if (id == static_cast<u32>(-1)) {
        if (buf->m_StreamType != 0) {
            voice = m_VoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, buf->m_SoundLabel,
                                       static_cast<u32>(buf->m_PlayType), flag_name, const_cast<Handle&>(actor).Get<Actor>(), param,
                                       const_cast<Handle&>(listener).Get<VoiceBase>());
        } else {
            voice = m_VoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, voiceData, info,
                                       const_cast<Handle&>(actor).Get<Actor>(), param,
                                       const_cast<Handle&>(listener).Get<VoiceBase>());
        }
    } else if ((id & 0x02000000) != 0) {
        data::SeqVoiceInfo* seqInfo = nullptr;
        const data::SeqVoiceData* seqData = data::GetSeqVoiceData(id, &seqInfo, false);
        if (buf->m_StreamType != 0) {
            voice = m_SeqVoicePool.Create(this, const_cast<Handle&>(owner).Get<Slot>(), name, seqData, seqInfo, buf,
                                          const_cast<Handle&>(actor).Get<Actor>(), param,
                                          const_cast<Handle&>(listener).Get<Listener>());
        } else {
            voice = m_VoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, voiceData, info,
                                       const_cast<Handle&>(actor).Get<Actor>(), param,
                                       const_cast<Handle&>(listener).Get<VoiceBase>());
        }
    } else if ((id & 0x08000000) != 0) {
        data::VibrationInfo* vibInfo = nullptr;
        const data::VibrationData* vibData = data::GetVibrationData(id, &vibInfo, false);
        voice = m_VibVoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, vibData, vibInfo, nullptr,
                                      flag_name, const_cast<Handle&>(actor).Get<Actor>(), param,
                                      const_cast<Handle&>(listener).Get<VoiceBase>());
    } else if ((id & 0x01000000) != 0) {
        if (buf->m_StreamType != 0) {
            const_cast<PlayParam&>(param).m_Count++;
            VoiceHandle handle =
                PlayVoice(owner, name, buf->m_SoundLabel, buf->m_PlayType, flag_name, actor, param, listener);
            s_Created->m_Mutex.Unlock();
            return handle;
        }
        data::VibrationInfo* vibInfo = nullptr;
        const data::VibrationData* vibData = data::FindVibrationData(buf->m_SoundLabel, &vibInfo);
        if (vibData != nullptr) {
            voice = m_VibVoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, vibData, vibInfo, nullptr,
                                         flag_name, const_cast<Handle&>(actor).Get<Actor>(), param,
                                         const_cast<Handle&>(listener).Get<VoiceBase>());
        } else {
            voice = m_VoicePool.New(this, const_cast<Handle&>(owner).Get<Slot>(), name, voiceData, info,
                                      const_cast<Handle&>(actor).Get<Actor>(), param,
                                      const_cast<Handle&>(listener).Get<VoiceBase>());
        }
    } else {
        voice = m_VoicePool.CreateInline(this, const_cast<Handle&>(owner).Get<Slot>(), name, voiceData, info,
                                   const_cast<Handle&>(actor).Get<Actor>(), param,
                                   const_cast<Handle&>(listener).Get<VoiceBase>());
    }
    if (voice != nullptr) {
        if (param.m_Prepare) {
            voice->WaitStart();
        }
        if (!voice->UpdateVoice(true)) {
            m_DefaultLength = voice->GetDistance();
            if (!voice->m_Invalid) {
                voice->Release();
                s_Created->m_Mutex.Unlock();
                VoiceHandle handle;
                return handle;
            }
        }
        VoiceHandle handle;
        handle.Set(voice);
        s_Created->m_Mutex.Unlock();
        return handle;
    }
    s_Created->m_Mutex.Unlock();
    VoiceHandle handle;
    return handle;
}

// 0x710003697c
VoiceHandle Manager::PlayVoicePos(const Handle& owner, f32 x, f32 y, f32 z, const char* name, const char* flag_name,
                                  const char* sub_name, const PlayParam& param) {
    return PlayVoicePos(owner, name, flag_name, fnd::CalcCrc32(flag_name, 0), x, y, z, sub_name, param);
}

// FAKE: PlayVoicePos omits the trailing nullptr_t stack argument when calling the FastAlloc::Create
// instances (0x7100036f3c, 0x710003705c, 0x710003717c) whose guessed csv names include Dn, and
// constructs PlayParam by value before Take() without merging the two 0x01000000 PlayParams.
__attribute__((noinline)) inline Voice* CreateVoicePos(fnd::FastAlloc<Voice, 0>& pool, Manager* mgr, Slot* slot,
                                                       const char* name, const char* flag_name, u32 flag_hash, f32 x,
                                                       f32 y, f32 z, const char* sub_name, PlayParam param) {
    return pool.Create(mgr, slot, name, flag_name, flag_hash, x, y, z, sub_name, param, nullptr);
}
__attribute__((noinline)) inline SeqVoice* CreateSeqVoicePos(fnd::FastAlloc<SeqVoice, 0>& pool, Manager* mgr, Slot* slot,
                                                             const char* name, const data::SeqVoiceData* data,
                                                             data::SeqVoiceInfo* info, const data::VoiceBuffer* sub,
                                                             f32 x, f32 y, f32 z, PlayParam param) {
    return pool.Create(mgr, slot, name, data, info, sub, x, y, z, param, nullptr);
}
__attribute__((noinline)) inline VibVoice* CreateVibVoicePos(fnd::FastAlloc<VibVoice, 0>& pool, Manager* mgr, Slot* slot,
                                                             const char* name, const data::VibrationData* data,
                                                             data::VibrationInfo* info, std::nullptr_t vd,
                                                             const char* sub_name, PlayParam param, f32 x, f32 y,
                                                             f32 z) {
    return pool.Create(mgr, slot, name, data, info, vd, sub_name, param, nullptr, x, y, z);
}

static inline VibVoice* ConstructVibVoicePos(Manager* mgr, Slot* slot, const char* name,
                                             const data::VibrationData* vibData, data::VibrationInfo* vibInfo,
                                             const data::VoiceData* data, const char* sub_name, PlayParam param,
                                             VoiceBase* listener, f32 x, f32 y, f32 z, VibVoice* mem) {
    return new (mem) VibVoice(mgr, slot, name, vibData, vibInfo, data, sub_name, param, listener, x, y, z);
}

static inline Voice* ConstructVoicePos(f32 x, f32 y, f32 z, Manager* mgr, Slot* slot, const char* name,
                                       const data::VoiceData* data, const data::VoiceInfo* info, const char* sub_name,
                                       PlayParam param, VoiceBase* listener, Voice* mem) {
    return new (mem) Voice(x, y, z, mgr, slot, name, data, info, sub_name, param, listener);
}

// 0x7100036a1c
VoiceHandle Manager::PlayVoicePos(const Handle& owner, const char* name, const char* flag_name, u32 flag_hash,
                                  f32 x, f32 y, f32 z, const char* sub_name, const PlayParam& param) {
    if (m_Finalized) {
        VoiceHandle handle;
        return handle;
    }
    s_Created->m_Mutex.Lock();
    CheckVoicePools();
    u32 id = FindData(flag_name, flag_hash);
    Voice* voice = nullptr;
    if (id == static_cast<u32>(-1)) {
        voice = CreateVoicePos(m_VoicePool, this, const_cast<Handle&>(owner).Get<Slot>(), name, flag_name, flag_hash,
                               x, y, z, sub_name, param);
    } else if ((id & 0x02000000) != 0) {
        data::SeqVoiceInfo* info;
        const data::SeqVoiceData* data = data::GetSeqVoiceData(id, &info, false);
        voice = CreateSeqVoicePos(m_SeqVoicePool, this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                  reinterpret_cast<const data::VoiceBuffer*>(sub_name), x, y, z, param);
    } else if ((id & 0x08000000) != 0) {
        data::VibrationInfo* info;
        const data::VibrationData* data = data::GetVibrationData(id, &info, false);
        voice = CreateVibVoicePos(m_VibVoicePool, this, const_cast<Handle&>(owner).Get<Slot>(), name, data, info,
                                  nullptr, sub_name, param, x, y, z);
    } else if ((id & 0x01000000) != 0) {
        data::VoiceInfo* info;
        const data::VoiceData* data = data::GetVoiceData(id, &info, false);
        if (data->m_StreamType != 0) {
            const_cast<PlayParam&>(param).m_Count++;
            if (sub_name != nullptr) {
                data::VoiceBuffer* sub = reinterpret_cast<data::VoiceBuffer*>(const_cast<char*>(sub_name));
                sub->SetDefaults(data);
                VoiceHandle handle = PlayVoicePos(owner, name, data->m_SoundLabel, data->m_PlayType, x, y, z, sub_name,
                                                  param);
                s_Created->m_Mutex.Unlock();
                return handle;
            } else {
                data::VoiceBuffer* buf = m_VoiceBuffers.Create();
                buf->SetLabels(data);
                VoiceHandle handle = PlayVoicePos(owner, name, data->m_SoundLabel, data->m_PlayType, x, y, z,
                                                  reinterpret_cast<const char*>(buf), param);
                m_VoiceBuffers.Free(buf);
                s_Created->m_Mutex.Unlock();
                return handle;
            }
        }
        data::VibrationInfo* vibInfo;
        const data::VibrationData* vibData = data::FindVibrationData(data->m_SoundLabel, &vibInfo);
        Slot* slot = const_cast<Handle&>(owner).Get<Slot>();
        if (vibData != nullptr) {
            voice = ConstructVibVoicePos(this, slot, name, vibData, vibInfo, data, sub_name, param, nullptr, x, y, z,
                                         m_VibVoicePool.m_List.Take());
        } else {
            voice = ConstructVoicePos(x, y, z, this, slot, name, data, info, sub_name, param, nullptr,
                                      m_VoicePool.m_List.Take());
        }
    } else {
        voice = CreateVoicePos(m_VoicePool, this, const_cast<Handle&>(owner).Get<Slot>(), name, flag_name, flag_hash,
                               x, y, z, sub_name, param);
    }
    if (param.m_Prepare) {
        voice->WaitStart();
    }
    if (!voice->UpdateVoice(true)) {
        m_DefaultLength = voice->GetDistance();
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

// 0x710003729c
VoiceHandle Manager::PlayVoicePos(const Handle& owner, const char* name, const char* flag_name, const fnd::Vec3& pos,
                                  const char* sub_name, const PlayParam& param) {
    f32 x = pos.x;
    f32 y = pos.y;
    f32 z = pos.z;
    return PlayVoicePos(owner, name, flag_name, fnd::CalcCrc32(flag_name, 0), x, y, z, sub_name, param);
}

// 0x7100037338
void Manager::StopVoice(Handle& voice, Fade fade, Handle actor, bool noRelease) {
    if (!voice.isValid()) {
        return;
    }
    Voice* target = voice.Get<Voice>();
    target->StopFrom(Fade(fade), actor.Get<Actor>(), noRelease);
}

// 0x71000373d0
void Manager::StopAllSE(Fade fade, Handle actor) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->StopAllFrom(Fade(fade), actor.Get<Actor>());
    }
}

// 0x7100037448
void Manager::StopAllSE(Fade fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        slot->StopAll(Fade(fade));
    }
    for (SoundSignal* signal = m_ReleasedSignals.Front(); signal != nullptr; signal = signal->m_Node.next) {
        signal->ClearPause();
    }
    for (EffectSignal* signal = m_ReleasedEffectSignals.Front(); signal != nullptr;
         signal = signal->m_Node.next) {
        signal->EnableTrigger();
    }
}

// 0x71000374e4
void Manager::KillVoice(Handle& voice, Handle actor) {
    if (!voice.isValid()) {
        return;
    }
    voice.Get<Voice>()->KillFrom(actor.Get<Actor>());
}

// 0x7100037550
bool Manager::IsActiveVoice(Handle& voice) {
    if (!voice.isValid()) {
        return false;
    }
    if (voice.Get<Voice>()->IsStopped()) {
        return false;
    }
    return voice.Get<Voice>()->IsActive();
}

// 0x71000375c0
void Manager::ResetSeqVoice(const char* label) {
    u32 id = FindData(label, fnd::CalcCrc32(label, 0));
    if ((id & DATA_SEQ_VOICE) != 0) {
        data::SeqVoiceInfo* info;
        const data::SeqVoiceData* voice = data::GetSeqVoiceData(id, &info, false);
        data::ResetSeqVoiceInfo(voice, info);
    }
}

// 0x710003761c
s32 Manager::CountVoice(const char* name) {
    s32 count = 0;
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        count += slot->CountVoice(name);
    }
    return count;
}

// 0x7100037684
Listener* Manager::GetListener(s32 index) {
    s32 which = index != -1 ? index : m_ListenerIndex;
    return which == 0 ? m_Listeners.Front() : m_Listeners.Back();
}

// 0x71000376ac
void Manager::EnableListener(s32 index) {
    GetListenerHandle(index).Get<Listener>()->Enable();
}

// 0x7100037744
void Manager::DisableListener(s32 index) {
    GetListenerHandle(index).Get<Listener>()->Disable();
}

// 0x71000377dc
void Manager::SetListenerPos(f32 x, f32 y, f32 z, s32 index) {
    GetListenerHandle(index).Get<Listener>()->SetPos(x, y, z);
}

// 0x71000378a4
void Manager::SetListenerFront(f32 x, f32 y, f32 z, s32 index) {
    GetListenerHandle(index).Get<Listener>()->SetFront(x, y, z);
}

// 0x7100037964
void Manager::SetListenerOffset(f32 x, f32 y, f32 z) {
    m_ListenerOffset.x = x;
    m_ListenerOffset.y = y;
    m_ListenerOffset.z = z;
    m_UseListenerOffset = true;
}

// 0x710003797c
bool Manager::IsListenerOffset() const {
    return m_UseListenerOffset;
}

// 0x7100037984
fnd::Vec3 Manager::GetListenerOffset() const {
    return m_ListenerOffset;
}

// 0x71000379a4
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

// 0x7100037b74
void Manager::ReleaseActor(Handle& actor, bool now) {
    DestroyActor(actor.Get<Actor>(), now);
}

// 0x7100037bb0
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

// 0x7100037c2c
Slot* Manager::FindSlot(const char* name) {
    Slot* slot = m_Slots.Front();
    while (slot != nullptr && strcmp(slot->m_Data.m_Name, name) != 0) {
        slot = slot->m_Node.next;
    }
    return slot;
}

// 0x7100037c70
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

// 0x7100037d08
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

// 0x7100037d84
void Manager::SetSlotVolume(f32 vol, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetVolume(vol, Fade(fade));
        }
    }
}

// 0x7100037e2c
void Manager::SetSlotVolumeEx(f32 vol, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetVolumeEx(vol, fade);
        }
    }
}

// 0x7100037ec0
void Manager::SetSlotVolumeExEx(f32 vol, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetVolumeExEx(vol, fade);
        }
    }
}

// 0x7100037f54
void Manager::SetSlotLpf(f32 lpf, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetLpf(lpf, fade);
        }
    }
}

// 0x7100037fe8
void Manager::SetSlotSendAuxA(f32 send, f32 fade) {
    for (Slot* slot = m_Slots.Front(); slot != nullptr; slot = slot->m_Node.next) {
        Handle system = m_SystemSlot;
        if (slot != system.Get<Slot>()) {
            slot->SetSendAuxA(send, fade);
        }
    }
}

// 0x7100038124
void Manager::RegisterFx(fx::FxBase* fx) {
    s64 ch = fx->GetChannel();
    if (fx->IsAux()) {
        switch (fx->GetAuxBus()) {
        case 0: m_Fx[ch][0].PushBack(fx); break;
        case 1: m_Fx[ch][1].PushBack(fx); break;
        case 2: m_Fx[ch][2].PushBack(fx); break;
        case 3: m_Fx[ch][3].PushBack(fx); break;
        case 4: m_Fx[ch][4].PushBack(fx); break;
        case 5: m_Fx[ch][5].PushBack(fx); break;
        case 6: m_Fx[ch][6].PushBack(fx); break;
        case 7: m_Fx[ch][7].PushBack(fx); break;
        case 8: m_Fx[ch][8].PushBack(fx); break;
        case 9: m_Fx[ch][9].PushBack(fx); break;
        case 10: m_Fx[ch][10].PushBack(fx); break;
        case 11: m_Fx[ch][11].PushBack(fx); break;
        }
    } else {
        switch (fx->GetBus()) {
        case 0: m_Fx[ch][1].PushBack(fx); break;
        case 1: m_Fx[ch][2].PushBack(fx); break;
        case 2: m_Fx[ch][3].PushBack(fx); break;
        case 3: m_Fx[ch][4].PushBack(fx); break;
        case 4: m_Fx[ch][5].PushBack(fx); break;
        case 5: m_Fx[ch][6].PushBack(fx); break;
        case 6: m_Fx[ch][7].PushBack(fx); break;
        case 7: m_Fx[ch][8].PushBack(fx); break;
        case 8: m_Fx[ch][9].PushBack(fx); break;
        case 9: m_Fx[ch][10].PushBack(fx); break;
        case 10: m_Fx[ch][11].PushBack(fx); break;
        }
    }
}

// The effects of one bus: made by the back end, put on `bus` channel `channel` and registered.
// The ones below differ only in the back end's function and its parameters; the Cpu ones are made
// with a priority and are left off the bus and the list when they are a part of another effect.

// 0x710003807c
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

// 0x7100038588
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

// 0x7100038640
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

// 0x71000386e8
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

// 0x71000387a0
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

// 0x7100038848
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

// 0x7100038900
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

// 0x71000389b8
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

// 0x7100038a60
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

// 0x7100038b08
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

// 0x7100038bf0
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

// 0x7100038cec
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

// 0x7100038dd4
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

// 0x7100038e8c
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

// 0x7100038f44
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

// 0x7100038ffc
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

// 0x71000390b4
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

// 0x710003916c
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

// 0x7100039224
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

// 0x71000392dc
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

// 0x7100039394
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

// 0x7100039444
Handle Manager::CreateAuxFxMultiBridge(const char* name, s32 type, s32 bus, s32 ch, s32 option, s32 count) {
    fx::FxBase* fx = target::g_Target->CreateFxMultiBridge(name, type, option, count);
    target::g_Target->AppendSubMixEffect(bus, fx, ch);
    fx->SetAuxBus(bus, ch);
    RegisterFx(fx);
    return Handle(fx);
}

// 0x71000394f4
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

// 0x7100039594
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

// 0x7100039634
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
        case 0: m_Fx[ch][0].Erase(fx); break;
        case 1: m_Fx[ch][1].Erase(fx); break;
        case 2: m_Fx[ch][2].Erase(fx); break;
        case 3: m_Fx[ch][3].Erase(fx); break;
        case 4: m_Fx[ch][4].Erase(fx); break;
        case 5: m_Fx[ch][5].Erase(fx); break;
        case 6: m_Fx[ch][6].Erase(fx); break;
        case 7: m_Fx[ch][7].Erase(fx); break;
        case 8: m_Fx[ch][8].Erase(fx); break;
        case 9: m_Fx[ch][9].Erase(fx); break;
        case 10: m_Fx[ch][10].Erase(fx); break;
        case 11: m_Fx[ch][11].Erase(fx); break;
        }
    } else {
        switch (fx->GetBus()) {
        case 0: m_Fx[ch][1].Erase(fx); break;
        case 1: m_Fx[ch][2].Erase(fx); break;
        case 2: m_Fx[ch][3].Erase(fx); break;
        case 3: m_Fx[ch][4].Erase(fx); break;
        case 4: m_Fx[ch][5].Erase(fx); break;
        case 5: m_Fx[ch][6].Erase(fx); break;
        case 6: m_Fx[ch][7].Erase(fx); break;
        case 7: m_Fx[ch][8].Erase(fx); break;
        case 8: m_Fx[ch][9].Erase(fx); break;
        case 9: m_Fx[ch][10].Erase(fx); break;
        case 10: m_Fx[ch][11].Erase(fx); break;
        }
    }
    s_Created->m_Mutex.Unlock();
    fx->~FxBase();
    Free(fx);
}

// 0x7100039cac
Handle Manager::CreateFinalMixFx(const char* name, s32 type, s32 option, bool detached) {
    fx::FxBase* fx = target::g_Target->CreateFxFinalMix(name, type, option);
    if (!detached) {
        target::g_Target->AppendFinalMixEffect(fx);
        m_FinalMixFx.PushBack(fx);
    }
    return Handle(fx);
}

// 0x7100039d94
Handle Manager::CreateFinalMixSimpleLimiter(const char* name, s32 type, s32 option, bool detached) {
    fx::FxBase* fx = target::g_Target->CreateFxSimpleLimiter(name, type, option);
    if (!detached) {
        target::g_Target->AppendFinalMixEffect(fx);
        m_FinalMixFx.PushBack(fx);
    }
    return Handle(fx);
}

// 0x7100039e7c
Handle Manager::CreateFinalMixMultiBridge(const char* name, s32 type, s32 option, s32 count) {
    fx::FxBase* fx = target::g_Target->CreateFxMultiBridge(name, type, option, count);
    target::g_Target->AppendFinalMixEffect(fx);
    m_FinalMixFx.PushBack(fx);
    return Handle(fx);
}

// 0x7100039f60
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

// 0x710003a0d4
Handle Manager::CreateSoundSignal(const char* name, s32 group, s32 index) {
    if (m_Finalized) {
        return Handle();
    }
    SoundSignal* signal = m_SoundSignalPool.Create(this, name, group, index);
    s_Created->m_Mutex.Lock();
    m_ActiveSignals.PushBack(signal);
    signal->m_State = SIGNAL_ACTIVE;
    s_Created->m_Mutex.Unlock();
    signal->Update();
    return Handle(signal);
}

// 0x710003a2a0
void Manager::ReleaseSoundSignal(Handle& signal) {
    DestroySoundSignal(signal.Get<SoundSignal>());
}

// 0x710003a2d4
Handle Manager::CreateEffectSignal(IEffectSignal* factory, const char* name, s32 channelNum) {
    if (m_Finalized) {
        return Handle();
    }
    EffectSignal* signal = m_EffectSignalPool.Create(this, factory, name, channelNum);
    s_Created->m_Mutex.Lock();
    m_ActiveEffectSignals.PushBack(signal);
    s_Created->m_Mutex.Unlock();
    signal->Update();
    return Handle(signal);
}

// 0x710003a498
void Manager::ReleaseEffectSignal(Handle& signal) {
    DestroyEffectSignal(signal.Get<EffectSignal>());
}

// 0x710003a4cc
u32 Manager::FindData(const char* label) {
    return FindData(label, fnd::CalcCrc32(label, 0));
}

// 0x710003a504
u32 Manager::FindSoundSignalData(const char* label) {
    return data::GetSoundSignalDataIndex(label, fnd::CalcCrc32(label, 0)) | DATA_SIGNAL;
}

// 0x710003a53c
u32 Manager::FindEffectSignalData(const char* label) {
    return data::GetEffectSignalDataIndex(label, fnd::CalcCrc32(label, 0)) | DATA_SIGNAL;
}

// 0x710003a574
const char* Manager::MakeSoundSignalName(const char* type, const char* name, s32 index) {
    char* buf = s_SoundSignalName;
    if (index >= 0) {
        Sprintf(buf, sizeof(s_SoundSignalName), "SSE_%s_%s_%d", type, name, index);
    } else {
        Sprintf(buf, sizeof(s_SoundSignalName), "SSE_%s_%s", type, name);
    }
    return buf;
}

// 0x710003a5d4
const char* Manager::MakeSoundSignalLoopName(const char* type, const char* name, s32 index) {
    char* buf = s_SoundSignalLoopName;
    if (index >= 0) {
        Sprintf(buf, sizeof(s_SoundSignalLoopName), "SSEL_%s_%s_%d", type, name, index);
    } else {
        Sprintf(buf, sizeof(s_SoundSignalLoopName), "SSEL_%s_%s", type, name);
    }
    return buf;
}

// 0x710003a634
const char* Manager::MakeSoundSignalName(const char* name) {
    Sprintf(s_SoundSignalShortName, sizeof(s_SoundSignalShortName), "SSE_%s", name);
    return s_SoundSignalShortName;
}

// 0x710003a670
const char* Manager::MakeEffectSignalName(const char* name) {
    Sprintf(s_EffectSignalShortName, sizeof(s_EffectSignalShortName), "SSE_%s", name);
    return s_EffectSignalShortName;
}

// 0x710003a6ac
const char* Manager::MakeEffectSignalName(const char* type, const char* name, s32 index) {
    char* buf = s_EffectSignalName;
    if (index >= 0) {
        Sprintf(buf, sizeof(s_EffectSignalName), "SSE_%s_%s_%d", type, name, index);
    } else {
        Sprintf(buf, sizeof(s_EffectSignalName), "SSE_%s_%s", type, name);
    }
    return buf;
}

// 0x710003a70c
void Manager::SetDummySurround(const data::SurroundData& data) {
    s_Created->m_PlayMutex.Lock();
    m_DummySurround = data;
    s_Created->m_PlayMutex.Unlock();
}

// 0x710003a76c
data::SurroundData Manager::GetDummySurround() {
    s_Created->m_PlayMutex.Lock();
    data::SurroundData data = m_DummySurround;
    s_Created->m_PlayMutex.Unlock();
    return data;
}

// 0x710003a7cc
Manager::ListenerParam Manager::GetListenerScale([[maybe_unused]] s32 index) {
    s_Created->m_PlayMutex.Lock();
    ListenerParam param = m_ListenerParams[m_ListenerIndex];
    s_Created->m_PlayMutex.Unlock();
    return param;
}

// 0x710003a83c
void Manager::SetListenerParam(const ListenerParam& param, s32 index) {
    s_Created->m_PlayMutex.Lock();
    s32 which = index != -1 ? index : m_ListenerIndex;
    m_ListenerParams[which] = param;
    s_Created->m_PlayMutex.Unlock();
}

// 0x710003a89c
const char* Manager::ReplaceName(const char* name, s32 type) {
    const s32* mode = &(&m_BadgeBGMMode)[type];
    if (*mode != 0) {
        const data::ReplaceFlagData* replace = data::FindReplaceFlagData(name, type);
        if (replace != nullptr) {
            // The name and the replacements are one run of pointers; the mode picks from it.
            // FAKE: keeps `this + type * 4` live across the call, as main does (docs/FAKES.md).
            FAKE_VALUE(mode);
            const char* replaced = (&replace->name)[*mode];
            if (replaced != nullptr) {
                name = replaced;
            }
        }
    }
    return name;
}

// 0x710003a8ec
void Manager::ReleaseActor(Actor* actor) {
    s_Created->m_Mutex.Lock();
    m_Actors.Erase(actor);
    m_ReleasedActors.PushBack(actor);
    s_Created->m_Mutex.Unlock();
}

// 0x710003a9d4
void Manager::StopSoundSignal(SoundSignal* signal) {
    if (signal->m_State == SIGNAL_ACTIVE) {
        s_Created->m_Mutex.Lock();
        m_ActiveSignals.Erase(signal);
        m_StoppedSignals.PushBack(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
        return;
    }
    if (signal->m_State == SIGNAL_RELEASED) {
        s_Created->m_Mutex.Lock();
        m_ReleasedSignals.Erase(signal);
        m_StoppedSignals.PushBack(signal);
        signal->m_State = SIGNAL_STOPPED;
        s_Created->m_Mutex.Unlock();
    }
}

// 0x710003ab48
void Manager::ReleaseSoundSignal(SoundSignal* signal) {
    switch (signal->m_State) {
    case SIGNAL_NONE:
        s_Created->m_Mutex.Lock();
        break;
    case SIGNAL_ACTIVE:
        s_Created->m_Mutex.Lock();
        m_ActiveSignals.Erase(signal);
        break;
    default:
        return;
    }
    m_ReleasedSignals.PushBack(signal);
    signal->m_State = SIGNAL_RELEASED;
    s_Created->m_Mutex.Unlock();
}

// 0x710003ac68
void Manager::ActivateSoundSignal(SoundSignal* signal) {
    switch (signal->m_State) {
    case SIGNAL_NONE:
        s_Created->m_Mutex.Lock();
        break;
    case SIGNAL_RELEASED:
        s_Created->m_Mutex.Lock();
        m_ReleasedSignals.Erase(signal);
        break;
    default:
        return;
    }
    m_ActiveSignals.PushBack(signal);
    signal->m_State = SIGNAL_ACTIVE;
    s_Created->m_Mutex.Unlock();
}

// 0x710003ad88
void Manager::StopEffectSignal(EffectSignal* signal) {
    for (EffectSignal* it = m_ReleasedEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_ReleasedEffectSignals.Erase(signal);
            m_StoppedEffectSignals.PushBack(signal);
            s_Created->m_Mutex.Unlock();
            return;
        }
    }
    for (EffectSignal* it = m_ActiveEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_ActiveEffectSignals.Erase(signal);
            m_StoppedEffectSignals.PushBack(signal);
            s_Created->m_Mutex.Unlock();
            return;
        }
    }
}

// 0x710003af14
void Manager::ActivateEffectSignal(EffectSignal* signal) {
    for (EffectSignal* it = m_ActiveEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_ActiveEffectSignals.Erase(signal);
            m_ReleasedEffectSignals.PushBack(signal);
            s_Created->m_Mutex.Unlock();
            return;
        }
    }
}

// 0x710003b028
void Manager::ReleaseEffectSignal(EffectSignal* signal) {
    for (EffectSignal* it = m_ReleasedEffectSignals.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == signal) {
            s_Created->m_Mutex.Lock();
            m_ReleasedEffectSignals.Erase(signal);
            m_ActiveEffectSignals.PushBack(signal);
            s_Created->m_Mutex.Unlock();
            return;
        }
    }
}

namespace {

// FAKE: nn::util::SinEst with its constants passed in (see UpdateVelocity). The body is the SDK's
// (ReduceRadian, then the polynomial); the sign ReduceRadian reports is not used by the sine.
struct SinEstConstants {
    f32 oneDivided2Pi;
    f32 twoPi;
    f32 piDivided2;
    f32 coefficients[5];
};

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

// 0x710003b13c
void Manager::UpdateVelocity(Voice* voice) {
    const data::VoiceBuffer* data = voice->m_Data;
    s_Created->m_PlayMutex.Lock();
    f32 lx = m_ListenerParams[m_ListenerIndex].scale;
    f32 ly = m_ListenerParams[m_ListenerIndex].offsetY;
    f32 lz = m_ListenerParams[m_ListenerIndex].offsetZ;
    s_Created->m_PlayMutex.Unlock();
    fnd::Vec3 listenerPos(lx, ly, lz);

    fnd::Vec3 voicePos = static_cast<Param*>(voice)->GetVelocity();
    voicePos.x -= listenerPos.x;
    voicePos.y -= listenerPos.y;
    voicePos.z -= listenerPos.z;
    listenerPos.x = 0.0f;
    listenerPos.y = 0.0f;
    listenerPos.z = 0.0f;
    // FAKE: the sine constants read here, before the surround copy. Main loads them in a block
    // above the Angle call (they reach the pan block by machine sinking and stay in d10-d15 across
    // the call); nn::util::SinEst reads them in each arm, after the call.
    const SinEstConstants k = {
        nn::util::detail::Float1Divided2Pi,
        nn::util::detail::Float2Pi,
        nn::util::detail::FloatPiDivided2,
        {nn::util::detail::SinCoefficients[0], nn::util::detail::SinCoefficients[1],
         nn::util::detail::SinCoefficients[2], nn::util::detail::SinCoefficients[3],
         nn::util::detail::SinCoefficients[4]},
    };
    data::SurroundData surround = m_DummySurround;
    f32 angleScale = 90.0f / surround.unused;

    f32 distVolume = 1.0f;
    if (data->m_3DVolume != 0) {
        f32 ratio = g_Proxy->GetOutputMode() == 1 ? data->m_3DDecayRatios[0] : data->m_3DDecayRatios[1];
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

// 0x710003b540
void Manager::UpdatePlayHistory() {}

// 0x710003b544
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
