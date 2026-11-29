#include "snd/evt/trigger.h"

#include <stddef.h>

#include <new>

#include "snd/evt/evt.h"
#include "snd/fnd/math.h"
#include "snd/manager.h"
#include "snd/name.h"
#include "snd/proxy.h"

#include "snd/fnd/fast_alloc.h"

namespace snd {
namespace fnd {

template class FastAlloc<evt::TriggerSet, 0>;
template class FastAlloc<evt::Trigger, 0>;

}  // namespace fnd
}  // namespace snd

namespace snd {
namespace evt {

TriggerManager* TriggerManager::s_Instance;

// 0x7100094378
TriggerManager::TriggerManager(snd::Manager* owner)
    : m_Owner(owner), m_Triggers(offsetof(Trigger, m_Link)), m_TriggerPool(),
      m_TriggerSets(offsetof(TriggerSet, m_Link)), m_TriggerSetPool() {
    nn::os::InitializeMutex(&m_Mutex, true, 0);
    // TODO: the pool sizes come from IProxyMem slots 18 and 19 (0x90, 0x98), which proxy.h does
    // not declare yet.
    m_TriggerPool.Initialize(g_ProxyMem->GetTriggerCount());
    m_TriggerSetPool.Initialize(g_ProxyMem->GetTriggerSetCount());
}

// 0x71000946a0
TriggerManager::~TriggerManager() {
    m_TriggerPool.Finalize();
    m_TriggerSetPool.Finalize();
    nn::os::FinalizeMutex(&m_Mutex);
}

// 0x7100094ab8
TriggerManager* TriggerManager::Create(snd::Manager* owner) {
    TriggerManager* manager = new (snd::Alloc(sizeof(TriggerManager), ALLOC_ALIGNMENT)) TriggerManager(owner);
    s_Instance = manager;
    return manager;
}

// 0x7100094b0c
void TriggerManager::Initialize() {}

// 0x7100094b10
void TriggerManager::DestroyTriggerSet(TriggerSet* set) {
    nn::os::LockMutex(&m_Mutex);
    m_TriggerSets.Erase(set);
    nn::os::UnlockMutex(&m_Mutex);
    m_TriggerSetPool.Delete(set);
}

// 0x7100094bf0
void TriggerManager::DestroyTrigger(Trigger* trigger) {
    nn::os::LockMutex(&m_Mutex);
    m_Triggers.Erase(trigger);
    nn::os::UnlockMutex(&m_Mutex);
    m_TriggerPool.Delete(trigger);
}

// 0x7100094cd0
void TriggerManager::Collect() {
    nn::os::LockMutex(&m_Mutex);
    TriggerSet* set = m_TriggerSets.GetFirst();
    while (set != nullptr) {
        TriggerSet* next = m_TriggerSets.GetNext(set);
        if (set->m_Released) {
            set->Release();
        }
        set = next;
    }
    nn::os::UnlockMutex(&m_Mutex);

    nn::os::LockMutex(&m_Mutex);
    Trigger* trigger = m_Triggers.GetFirst();
    while (trigger != nullptr) {
        Trigger* next = m_Triggers.GetNext(trigger);
        if (trigger->m_Released) {
            trigger->Release();
        }
        trigger = next;
    }
    nn::os::UnlockMutex(&m_Mutex);

    trigger = m_Triggers.GetFirst();
    while (trigger != nullptr) {
        Trigger* next = m_Triggers.GetNext(trigger);
        trigger->CleanActions();
        trigger = next;
    }
    for (set = m_TriggerSets.GetFirst(); set != nullptr; set = m_TriggerSets.GetNext(set)) {
        set->Collect();
    }
}

// 0x7100094da0
void TriggerManager::Update(f32 frames) {
    Trigger* trigger = m_Triggers.GetFirst();
    while (trigger != nullptr) {
        Trigger* next = m_Triggers.GetNext(trigger);
        trigger->Update(frames);
        trigger = next;
    }
    for (TriggerSet* set = m_TriggerSets.GetFirst(); set != nullptr; set = m_TriggerSets.GetNext(set)) {
        set->Update(frames);
    }
}

// 0x7100094eb8
Handle TriggerManager::CreateTrigger(const char* name) { return CreateTrigger(data::GetTriggerData(name)); }

// 0x7100094eec
Handle TriggerManager::CreateTrigger(const data::TriggerData* data) {
    if (data == nullptr) {
        return Handle();
    }
    Trigger* trigger = m_TriggerPool.Create(this, static_cast<const char*>(nullptr));
    trigger->SetData(data);
    nn::os::LockMutex(&m_Mutex);
    m_Triggers.PushBack(trigger);
    nn::os::UnlockMutex(&m_Mutex);
    Handle handle;
    handle.Set(trigger);
    m_Owner->m_ActionManager->RegisterTrigger(handle);
    return handle;
}

// 0x7100094ff8
void TriggerManager::DestroyTrigger(Handle& handle) {
    Trigger* trigger = handle.Get<Trigger>();
    if (trigger != nullptr) {
        DestroyTrigger(trigger);
    }
}

// 0x7100095034
void TriggerManager::DestroyAllTriggers() {
    Trigger* trigger = m_Triggers.GetFirst();
    while (trigger != nullptr) {
        Trigger* next = m_Triggers.GetNext(trigger);
        DestroyTrigger(trigger);
        trigger = next;
    }
}

// 0x7100095070
Handle TriggerManager::CreateTriggerSet(const char* name, const char* set_name) {
    return CreateTriggerSet(data::GetTriggerSetData(name), set_name);
}

// 0x71000950b4
Handle TriggerManager::CreateTriggerSet(const data::TriggerSetData* data, const char* set_name) {
    if (data == nullptr) {
        return Handle();
    }
    TriggerSet* set = m_TriggerSetPool.Create(this, set_name);
    set->SetData(data);
    nn::os::LockMutex(&m_Mutex);
    m_TriggerSets.PushBack(set);
    nn::os::UnlockMutex(&m_Mutex);
    Handle handle;
    handle.Set(set);
    return handle;
}

// 0x7100095244
void TriggerManager::DestroyTriggerSet(Handle& handle) {
    TriggerSet* set = handle.Get<TriggerSet>();
    if (set != nullptr) {
        DestroyTriggerSet(set);
    }
}

// 0x7100095280
void TriggerManager::DestroyAllTriggerSets() {
    TriggerSet* set = m_TriggerSets.GetFirst();
    while (set != nullptr) {
        TriggerSet* next = m_TriggerSets.GetNext(set);
        DestroyTriggerSet(set);
        set = next;
    }
}

// 0x71000952bc
void TriggerManager::AttachActionSet(Handle& handle) {
    for (TriggerSet* set = m_TriggerSets.GetFirst(); set != nullptr; set = m_TriggerSets.GetNext(set)) {
        set->AttachActionSet(handle);
    }
}

// 0x71000952f8
f32 TriggerManager::GetNearestDistance(f32 min_y, f32 max_y, bool use_height, u32 mask, const fnd::Vec3& pos) {
    f32 nearest = 99999.0f;
    for (Trigger* trigger = m_Triggers.GetFirst(); trigger != nullptr; trigger = m_Triggers.GetNext(trigger)) {
        if (trigger->m_Data->isTarget == 0 || (trigger->m_Data->mask & mask) == 0) {
            continue;
        }
        f32 distance;
        if (!use_height) {
            fnd::Vec3 target(trigger->m_Pos.x, trigger->m_Pos.y, trigger->m_Pos.z);
            distance = fnd::Distance(pos, target);
        } else {
            f32 y = trigger->m_Pos.y;
            if (!(min_y <= y && y <= max_y)) {
                continue;
            }
            distance = fnd::Distance(pos.x, pos.z, trigger->m_Pos.x, trigger->m_Pos.z);
        }
        if (distance < nearest) {
            nearest = distance;
        }
    }
    return nearest;
}

// 0x7100095440
f32 TriggerManager::GetNearestDistanceInBox(f32 width, f32 depth, f32 min_y, f32 max_y, u32 mask,
                                            const fnd::Vec3& pos) {
    f32 nearest = 99999.0f;
    for (Trigger* trigger = m_Triggers.GetFirst(); trigger != nullptr; trigger = m_Triggers.GetNext(trigger)) {
        if (trigger->m_Data->isTarget == 0 || (trigger->m_Data->mask & mask) == 0) {
            continue;
        }
        fnd::Vec3 target(trigger->m_Pos.x, trigger->m_Pos.y, trigger->m_Pos.z);
        if (!(min_y <= target.y && target.y <= max_y)) {
            continue;
        }
        if (!(pos.x - width <= target.x && target.x <= pos.x + width)) {
            continue;
        }
        if (!(pos.z - depth <= target.z && target.z <= pos.z + depth)) {
            continue;
        }
        f32 distance = fnd::Distance(pos, target);
        if (distance < nearest) {
            nearest = distance;
        }
    }
    return nearest;
}

// 0x7100095574
void TriggerManager::ReleaseTrigger(Trigger* trigger) { DestroyTrigger(trigger); }

// 0x7100095578
void TriggerManager::ReleaseTriggerSet(TriggerSet* set) { DestroyTriggerSet(set); }

}  // namespace evt
}  // namespace snd
