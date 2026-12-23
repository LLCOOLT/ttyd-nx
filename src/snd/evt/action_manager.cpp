#include "snd/evt/evt.h"

#include "snd/evt/trigger.h"

#include <new>

#include "snd/fnd/fast_alloc.h"
#include "snd/manager.h"
#include "snd/proxy.h"

namespace snd {
namespace fnd {

// Kept (possibly original): instantiated here, the file that has the code in main.
template class FastAlloc<evt::ActionSet, 0>;
template class FastAlloc<evt::Action, 0>;

}  // namespace fnd

namespace evt {

ActionManager* ActionManager::s_Instance;

// 0x710008a1ac
ActionManager::~ActionManager() {
    m_ActionPool.m_List.Destroy();
    m_ActionPool.m_Initialized = false;
    m_ActionSetPool.m_List.Destroy();
    m_ActionSetPool.m_Initialized = false;
}

// 0x710008a5c4
ActionManager* ActionManager::Create(snd::Manager* owner) {
    ActionManager* manager = new (Alloc(sizeof(ActionManager), ALLOC_ALIGNMENT)) ActionManager(owner);
    s_Instance = manager;
    return manager;
}

// 0x710008a618
void ActionManager::Initialize() {}

// 0x710008a61c
void ActionManager::DestroyActionSet(ActionSet* set) {
    m_Mutex.Lock();
    m_ActionSets.Erase(set);
    m_Mutex.Unlock();
    m_ActionSetPool.Free(set);
}

// 0x710008a6f4
void ActionManager::DestroyAction(Action* action) {
    m_Mutex.Lock();
    m_Actions.Erase(action);
    m_Mutex.Unlock();
    m_ActionPool.Free(action);
}

// 0x710008a7dc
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

// 0x710008a8ac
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

// 0x710008a914
Handle ActionManager::CreateAction(const char* name) { return CreateAction(data::GetActionData(name)); }

// 0x710008a948
Handle ActionManager::CreateAction(const data::ActionData* data) {
    if (data != nullptr && !m_ActionPool.m_List.IsFull()) {
        // The pool's Create, inlined here.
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
        Action* slot = reinterpret_cast<Action*>(reinterpret_cast<u8*>(list.m_Buffer) +
                                                 static_cast<size_t>(index) * sizeof(Action));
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

// 0x710008aaac
void ActionManager::DestroyAction(const Handle& action) {
    HandlePtr* ptr = const_cast<Handle&>(action).GetPtr();
    if (ptr != nullptr) {
        DestroyAction(Action::FromHandlePtr(ptr));
    }
}

// 0x710008aae8
void ActionManager::DestroyAllActions() {
    for (Action* action = m_Actions.Front(); action != nullptr;) {
        Action* next = action->m_Link.next;
        DestroyAction(action);
        action = next;
    }
}

// 0x710008ab24
Handle ActionManager::CreateActionSet(const char* data_name, const char* name) {
    return CreateActionSet(data::GetActionSetData(data_name), name);
}

// 0x710008ab68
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

// 0x710008ad24
void ActionManager::DestroyActionSet(const Handle& set) {
    HandlePtr* ptr = const_cast<Handle&>(set).GetPtr();
    if (ptr != nullptr) {
        DestroyActionSet(ActionSet::FromHandlePtr(ptr));
    }
}

// 0x710008ad60
void ActionManager::DestroyAllActionSets() {
    for (ActionSet* set = m_ActionSets.Front(); set != nullptr;) {
        ActionSet* next = set->m_Link.next;
        DestroyActionSet(set);
        set = next;
    }
}

// 0x710008ad9c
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

// 0x710008ae24
void ActionManager::ResetParams(f32 fade) {
    for (ActionSet* set = m_ActionSets.Front(); set != nullptr; set = set->m_Link.next) {
        set->ResetParams(fade);
    }
}

// 0x710008ae68
void ActionManager::ResetExecuted() {
    for (Action* action = m_Actions.Front(); action != nullptr; action = action->m_Link.next) {
        action->m_Executed = false;
    }
}

// 0x710008ae84
void ActionManager::ReleaseAction(Action* action) { DestroyAction(action); }

// 0x710008ae88
void ActionManager::ReleaseActionSet(ActionSet* set) { DestroyActionSet(set); }

// 0x710008b24c
// FAKE: noinline: main calls it out of line from CreateAction, its only caller.
__attribute__((noinline)) Action::Action(ActionManager* manager, const char* name)
    : Name(name), m_Manager(manager), m_Data(nullptr), m_ReleaseRequested(false), m_Tag(0), m_Executed(false), m_Pos() {}

}  // namespace evt
}  // namespace snd
