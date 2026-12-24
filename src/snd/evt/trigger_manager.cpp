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

// Kept (possibly original): instantiated here, the file that has the code in the original.
template class FastAlloc<evt::TriggerSet, 0>;
template class FastAlloc<evt::Trigger, 0>;

}  // namespace fnd
}  // namespace snd

namespace snd {
namespace evt {

TriggerManager* TriggerManager::s_Instance;

/** Makes room for as many triggers and trigger sets as the game asks for. */
TriggerManager::TriggerManager(snd::Manager* owner)
    : m_Owner(owner), m_Triggers(offsetof(Trigger, m_Link)), m_TriggerPool(), m_TriggerSets(offsetof(TriggerSet, m_Link)), m_TriggerSetPool() {
    nn::os::InitializeMutex(&m_Mutex, true, 0);
    m_TriggerPool.Setup(static_cast<u16>(g_ProxyMem->GetTriggerCount()));
    m_TriggerSetPool.Setup(static_cast<u16>(g_ProxyMem->GetTriggerSetCount()));
}

/** Frees the pools. */
TriggerManager::~TriggerManager() {
    m_TriggerPool.Finalize();
    m_TriggerSetPool.Finalize();
    nn::os::FinalizeMutex(&m_Mutex);
}

/** Makes the manager and keeps it in s_Instance. */
TriggerManager* TriggerManager::Create(snd::Manager* owner) {
    TriggerManager* manager = new (snd::Alloc(sizeof(TriggerManager), ALLOC_ALIGNMENT)) TriggerManager(owner);
    s_Instance = manager;
    return manager;
}

/** Has nothing to set up. */
void TriggerManager::Initialize() {}

/** Removes a trigger set and frees it. */
void TriggerManager::DestroyTriggerSet(TriggerSet* set) {
    nn::os::LockMutex(&m_Mutex);
    m_TriggerSets.Erase(set);
    nn::os::UnlockMutex(&m_Mutex);
    m_TriggerSetPool.FreeIndexFirst(set);
}

/** Removes a trigger and frees it. */
void TriggerManager::DestroyTrigger(Trigger* trigger) {
    nn::os::LockMutex(&m_Mutex);
    m_Triggers.Erase(trigger);
    nn::os::UnlockMutex(&m_Mutex);
    m_TriggerPool.FreeIndexFirst(trigger);
}

/** Destroys the released triggers and sets and drops the actions that are gone. */
void TriggerManager::Collect() {
    nn::os::LockMutex(&m_Mutex);
    TriggerSet* set = m_TriggerSets.Front();
    while (set != nullptr) {
        TriggerSet* next = set->m_Link.next;
        if (set->m_Released) {
            set->Release();
        }
        set = next;
    }
    nn::os::UnlockMutex(&m_Mutex);

    nn::os::LockMutex(&m_Mutex);
    Trigger* trigger = m_Triggers.Front();
    while (trigger != nullptr) {
        Trigger* next = trigger->m_Link.next;
        if (trigger->m_Released) {
            trigger->Release();
        }
        trigger = next;
    }
    nn::os::UnlockMutex(&m_Mutex);

    trigger = m_Triggers.Front();
    while (trigger != nullptr) {
        Trigger* next = trigger->m_Link.next;
        trigger->CleanActions();
        trigger = next;
    }
    set = m_TriggerSets.Front();
    while (set != nullptr) {
        TriggerSet* next = set->m_Link.next;
        set->Collect();
        set = next;
    }
}

/** The frame's work of all triggers and trigger sets. */
void TriggerManager::Update(f32 frames) {
    Trigger* trigger = m_Triggers.Front();
    while (trigger != nullptr) {
        Trigger* next = trigger->m_Link.next;
        trigger->Update(frames);
        trigger = next;
    }
    TriggerSet* set = m_TriggerSets.Front();
    while (set != nullptr) {
        TriggerSet* next = set->m_Link.next;
        set->Update(frames);
        set = next;
    }
}

/** Makes the sound trigger called `name` in the sound data. */
Handle TriggerManager::CreateTrigger(const char* name) {
    return CreateTrigger(data::GetTriggerData(name));
}

/** Makes a sound trigger and tells the actions about it. An empty handle without data. */
Handle TriggerManager::CreateTrigger(const data::TriggerData* data) {
    if (data == nullptr) {
        return Handle();
    }
    Trigger* trigger = m_TriggerPool.Create(this);
    trigger->SetData(data);
    nn::os::LockMutex(&m_Mutex);
    m_Triggers.PushBack(trigger);
    nn::os::UnlockMutex(&m_Mutex);
    Handle handle;
    handle.Set(trigger->GetHandlePtr());
    m_Owner->m_ActionManager->RegisterTrigger(handle);
    return handle;
}

/** Removes the trigger behind a handle, if it still exists. */
void TriggerManager::DestroyTrigger(Handle& handle) {
    Trigger* trigger = handle.Get<Trigger>();
    if (trigger != nullptr) {
        DestroyTrigger(trigger);
    }
}

/** Removes all triggers. */
void TriggerManager::DestroyAllTriggers() {
    Trigger* trigger = m_Triggers.Front();
    while (trigger != nullptr) {
        Trigger* next = trigger->m_Link.next;
        DestroyTrigger(trigger);
        trigger = next;
    }
}

/** Makes the trigger set called `name` in the sound data. */
Handle TriggerManager::CreateTriggerSet(const char* name, const char* set_name) {
    return CreateTriggerSet(data::GetTriggerSetData(name), set_name);
}

/** Makes a trigger set called `set_name`. An empty handle without data. */
Handle TriggerManager::CreateTriggerSet(const data::TriggerSetData* data, const char* set_name) {
    if (data == nullptr) {
        return Handle();
    }
    TriggerSet* set = m_TriggerSetPool.Create(this, set_name);
    set->SetData(data);
    nn::os::LockMutex(&m_Mutex);
    m_TriggerSets.PushBack(set);
    nn::os::UnlockMutex(&m_Mutex);
    return Handle(set);
}

/** Removes the trigger set behind a handle, if it still exists. */
void TriggerManager::DestroyTriggerSet(Handle& handle) {
    TriggerSet* set = handle.Get<TriggerSet>();
    if (set != nullptr) {
        DestroyTriggerSet(set);
    }
}

/** Removes all trigger sets. */
void TriggerManager::DestroyAllTriggerSets() {
    TriggerSet* set = m_TriggerSets.Front();
    while (set != nullptr) {
        TriggerSet* next = set->m_Link.next;
        DestroyTriggerSet(set);
        set = next;
    }
}

/** Offers the actions of `set` to every trigger set. */
void TriggerManager::AttachActionSet(Handle& handle) {
    for (TriggerSet* set = m_TriggerSets.Front(); set != nullptr; set = set->m_Link.next) {
        set->AttachActionSet(handle);
    }
}

/**
 * The distance from `pos` to the nearest trigger that belongs to `mask` and lies between the two
 * heights; 99999 if there is none. With `use_height` only the distance on the ground counts.
 */
f32 TriggerManager::GetNearestDistance(f32 min_y, f32 max_y, bool use_height, u32 mask, const fnd::Vec3& pos) {
    f32 nearest = 99999.0f;
    if (use_height) {
        for (Trigger* trigger = m_Triggers.Front(); trigger != nullptr; trigger = trigger->m_Link.next) {
            if (trigger->m_Data->isTarget == 0 || (trigger->m_Data->mask & mask) == 0) {
                continue;
            }
            f32 y = trigger->m_Pos.y;
            if (!(min_y <= y && y <= max_y)) {
                continue;
            }
            f32 z = trigger->m_Pos.z;
            f32 x = trigger->m_Pos.x;
            f32 distance = fnd::Distance(pos.x, pos.z, x, z);
            if (distance < nearest) {
                nearest = distance;
            }
        }
    } else {
        for (Trigger* trigger = m_Triggers.Front(); trigger != nullptr; trigger = trigger->m_Link.next) {
            if (trigger->m_Data->isTarget == 0 || (trigger->m_Data->mask & mask) == 0) {
                continue;
            }
            fnd::Vec3 target = trigger->m_Pos;
            f32 distance = fnd::Distance(pos, target);
            if (distance < nearest) {
                nearest = distance;
            }
        }
    }
    return nearest;
}

/**
 * The distance from `pos` to the nearest trigger of `mask` in a box around it; 99999 if there is
 * none.
 */
f32 TriggerManager::GetNearestDistanceInBox(f32 width, f32 depth, f32 min_y, f32 max_y, u32 mask,
                                            const fnd::Vec3& pos) {
    f32 nearest = 99999.0f;
    for (Trigger* trigger = m_Triggers.Front(); trigger != nullptr; trigger = trigger->m_Link.next) {
        if (trigger->m_Data->isTarget == 0 || (trigger->m_Data->mask & mask) == 0) {
            continue;
        }
        fnd::Vec3 target = trigger->m_Pos;
        if (!(min_y <= target.y && target.y <= max_y)) {
            continue;
        }
        // BUG: the comparisons are the wrong way round, so no target ever counts as inside the box.
        if (!(pos.x - width >= target.x && pos.x + width <= target.x)) {
            continue;
        }
        if (!(pos.z - depth >= target.z && pos.z + depth <= target.z)) {
            continue;
        }
        f32 distance = fnd::Distance(pos, target);
        if (distance < nearest) {
            nearest = distance;
        }
    }
    return nearest;
}

/** Removes a trigger that asked for it. */
void TriggerManager::ReleaseTrigger(Trigger* trigger) {
    DestroyTrigger(trigger);
}

/** Removes a trigger set that asked for it. */
void TriggerManager::ReleaseTriggerSet(TriggerSet* set) {
    DestroyTriggerSet(set);
}

}  // namespace evt
}  // namespace snd
