#include "snd/evt/evt.h"

#include "snd/evt/trigger.h"

#include <new>

#include "snd/fnd/fast_alloc.h"
#include "snd/manager.h"
#include "snd/proxy.h"

namespace snd {
namespace fnd {

// Kept (possibly original): instantiated here, the file that has the code in the original.
template class FastAlloc<evt::ActionSet, 0>;
template class FastAlloc<evt::Action, 0>;

}  // namespace fnd

namespace evt {

ActionManager* ActionManager::s_Instance;

/** Frees the pools. */
ActionManager::~ActionManager() {
    m_ActionPool.m_List.Destroy();
    m_ActionPool.m_Initialized = false;
    m_ActionSetPool.m_List.Destroy();
    m_ActionSetPool.m_Initialized = false;
}

/** Makes the library's action manager; does nothing more. */
ActionManager* ActionManager::Create(snd::Manager* owner) {
    ActionManager* manager = new (Alloc(sizeof(ActionManager), ALLOC_ALIGNMENT)) ActionManager(owner);
    s_Instance = manager;
    return manager;
}

/** Has nothing to set up. */
void ActionManager::Initialize() {}

/** Gives a set back to its pool. */
void ActionManager::DestroyActionSet(ActionSet* set) {
    m_Mutex.Lock();
    m_ActionSets.Erase(set);
    m_Mutex.Unlock();
    m_ActionSetPool.Free(set);
}

/** Gives an action back to its pool. */
void ActionManager::DestroyAction(Action* action) {
    m_Mutex.Lock();
    m_Actions.Erase(action);
    m_Mutex.Unlock();
    m_ActionPool.Free(action);
}

/** Destroys the actions and sets whose release was asked for and updates the rest. */
void ActionManager::Update() {
    m_Mutex.Lock();
    for (ActionSet* set = m_ActionSets.Front(); set != nullptr;) {
        ActionSet* next = set->m_Link.next;
        if (set->m_ReleaseRequested) {
            set->Release();
        }
        set = next;
    }
    m_Mutex.Unlock();

    m_Mutex.Lock();
    for (Action* action = m_Actions.Front(); action != nullptr;) {
        Action* next = action->m_Link.next;
        if (action->m_ReleaseRequested) {
            action->Release();
        }
        action = next;
    }
    m_Mutex.Unlock();

    for (Action* action = m_Actions.Front(); action != nullptr;) {
        Action* next = action->m_Link.next;
        action->Update();
        action = next;
    }
    for (ActionSet* set = m_ActionSets.Front(); set != nullptr;) {
        ActionSet* next = set->m_Link.next;
        set->Update();
        set = next;
    }
}

/** Passes `ms` milliseconds on to every action and set. */
void ActionManager::UpdateTime(f32 ms) {
    for (Action* action = m_Actions.Front(); action != nullptr;) {
        Action* next = action->m_Link.next;
        action->UpdateTime(ms);
        action = next;
    }
    for (ActionSet* set = m_ActionSets.Front(); set != nullptr;) {
        ActionSet* next = set->m_Link.next;
        set->UpdateTime(ms);
        set = next;
    }
}

/** Makes the action called `name` in the sound data. */
Handle ActionManager::CreateAction(const char* name) {
    return CreateAction(data::GetActionData(name));
}

/** Makes an action from `data`. An empty handle without data or when the pool is full. */
Handle ActionManager::CreateAction(const data::ActionData* data) {
    if (data != nullptr && !m_ActionPool.m_List.IsFull()) {
        // The same as the pool's Create.
        fnd::FastAlloc<Action, 0>::List& list = m_ActionPool.m_List;
        nn::os::LockMutex(&list.m_Mutex);
        nn::os::LockMutex(&list.m_Mutex);
        u16 used = list.m_Used;
        u16 capacity = list.m_Capacity;
        nn::os::UnlockMutex(&list.m_Mutex);
        if (used >= capacity) {
            fnd::AbortFull(&list.m_Mutex);
            nn::diag::detail::AbortImpl();
        }
        u16 index = list.m_Indices[list.m_Used];
        list.m_Indices[list.m_Used++] = 0xffff;
        Action* slot = list.At(index);
        nn::os::UnlockMutex(&list.m_Mutex);
        Action* action = new (slot) Action(this, nullptr);
        action->SetData(data);
        m_Actions.PushBack(action);
        Handle handle;
        handle.Invalidate();
        handle.Set(action->GetHandlePtr());
        return handle;
    }
    return Handle();
}

/** Destroys the action behind a handle, if it still exists. */
void ActionManager::DestroyAction(const Handle& action) {
    HandlePtr* ptr = const_cast<Handle&>(action).GetPtr();
    if (ptr != nullptr) {
        DestroyAction(Action::FromHandlePtr(ptr));
    }
}

/** Destroys every action. */
void ActionManager::DestroyAllActions() {
    for (Action* action = m_Actions.Front(); action != nullptr;) {
        Action* next = action->m_Link.next;
        DestroyAction(action);
        action = next;
    }
}

/** Makes the set of actions called `data_name` in the sound data; it gets the name `name`. */
Handle ActionManager::CreateActionSet(const char* data_name, const char* name) {
    return CreateActionSet(data::GetActionSetData(data_name), name);
}

/**
 * Makes a set of actions from `data`, and offers its actions to every trigger. An empty handle
 * without data.
 */
Handle ActionManager::CreateActionSet(const data::ActionSetData* data, const char* name) {
    if (data == nullptr) {
        return Handle();
    }
    ActionSet* set = m_ActionSetPool.Create(this, name);
    set->SetData(data);
    m_Mutex.Lock();
    m_ActionSets.PushBack(set);
    m_Mutex.Unlock();
    Handle handle;
    handle.Set(set->GetHandlePtr());
    m_Owner->m_TriggerManager->AttachActionSet(handle);
    return handle;
}

/** Destroys the set behind a handle, if it still exists. */
void ActionManager::DestroyActionSet(const Handle& set) {
    HandlePtr* ptr = const_cast<Handle&>(set).GetPtr();
    if (ptr != nullptr) {
        DestroyActionSet(ActionSet::FromHandlePtr(ptr));
    }
}

/** Destroys every set of actions. */
void ActionManager::DestroyAllActionSets() {
    for (ActionSet* set = m_ActionSets.Front(); set != nullptr;) {
        ActionSet* next = set->m_Link.next;
        DestroyActionSet(set);
        set = next;
    }
}

/** Offers every action of every set to the trigger `trigger`. */
void ActionManager::RegisterTrigger(const Handle& trigger) {
    Trigger* obj = const_cast<Handle&>(trigger).Get<Trigger>();
    if (obj == nullptr) {
        return;
    }
    for (ActionSet* set = m_ActionSets.Front(); set != nullptr; set = set->m_Link.next) {
        for (s32 i = 0; i < set->m_ActionCount; i++) {
            obj->AttachAction(set->m_Actions[i]);
        }
    }
}

/** Moves the parameters of every set back to their defaults. */
void ActionManager::ResetParams(f32 fade) {
    for (ActionSet* set = m_ActionSets.Front(); set != nullptr; set = set->m_Link.next) {
        set->ResetParams(fade);
    }
}

/** Clears the executed mark of every action. */
void ActionManager::ResetExecuted() {
    for (Action* action = m_Actions.Front(); action != nullptr; action = action->m_Link.next) {
        action->m_Executed = false;
    }
}

/** Destroys an action that asked for it. */
void ActionManager::ReleaseAction(Action* action) {
    DestroyAction(action);
}

/** Destroys a set that asked for it. */
void ActionManager::ReleaseActionSet(ActionSet* set) {
    DestroyActionSet(set);
}

/** An action called `name` without data. */
// FAKE: noinline: the original has it as a function of its own, called from CreateAction.
__attribute__((noinline)) Action::Action(ActionManager* manager, const char* name)
    : Name(name), m_Manager(manager), m_Data(nullptr), m_ReleaseRequested(false), m_Tag(0), m_Executed(false), m_Pos() {}

}  // namespace evt
}  // namespace snd
