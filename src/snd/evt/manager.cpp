#include "snd/evt/evt.h"

#include <new>
#include <string.h>

#include "snd/fnd/fast_alloc.h"
#include "snd/proxy.h"

namespace snd {
namespace fnd {

// Kept (possibly original): instantiated here, the file that has the code in main.
template class FastAlloc<evt::Script, 0>;
template class FastAlloc<evt::EventFlag, 0>;
template class FastAlloc<evt::Event, 0>;

}  // namespace fnd

namespace evt {

namespace {

// A handle to `ptr`, made by storing the index before the serial.
// FAKE: Handle(ptr) stores the serial first.
template <typename H>
inline H HandleTo(const HandlePtr* ptr) {
    H handle;
    handle.Invalidate();
    handle.Set(ptr);
    return handle;
}

}  // namespace

Manager* Manager::s_Instance;

// 0x710008d9a8
Manager::~Manager() {
    m_EventPool.m_List.Destroy();
    m_EventPool.m_Initialized = false;
    m_FlagPool.m_List.Destroy();
    m_FlagPool.m_Initialized = false;
    m_ScriptPool.m_List.Destroy();
    m_ScriptPool.m_Initialized = false;
}

// 0x710008df00
Manager* Manager::Create(snd::Manager* owner) {
    Manager* manager = new (Alloc(sizeof(Manager), ALLOC_ALIGNMENT)) Manager(owner);
    s_Instance = manager;
    return manager;
}

// 0x710008df54
Manager* Manager::GetInstance() { return s_Instance; }

// 0x710008df60
void Manager::Initialize() {}

// 0x710008df64
void Manager::DestroyAllFlags() {
    for (EventFlag* flag = m_Flags.Front(); flag != nullptr;) {
        EventFlag* next = flag->m_Link.next;
        m_Flags.Erase(flag);
        m_FlagPool.Free(flag);
        flag = next;
    }
}

// 0x710008e058
void Manager::DestroyAllScripts() {
    for (Script* script = m_Scripts.Front(); script != nullptr;) {
        Script* next = script->m_Link.next;
        m_Scripts.Erase(script);
        m_ScriptPool.Free(script);
        script = next;
    }
}

// 0x710008e154
void Manager::Update() {
    for (Event* event = m_Events.Front(); event != nullptr;) {
        Event* next = event->m_Link.next;
        if (event->m_Finished) {
            event->Release();
        }
        event = next;
    }
    for (Event* event = m_Events.Front(); event != nullptr;) {
        Event* next = event->m_Link.next;
        event->CheckStart();
        event = next;
    }
    for (Event* event = m_Events.Front(); event != nullptr;) {
        Event* next = event->m_Link.next;
        event->Update();
        event = next;
    }
    for (Script* script = m_Scripts.Front(); script != nullptr;) {
        Script* next = script->m_Link.next;
        script->Update();
        script = next;
    }
}

// 0x710008e2a0
EventHandle Manager::Run(const char* event) {
    const data::EventData* data = data::GetEventData(event);
    if (data == nullptr) {
        EventHandle empty;
        return empty;
    }
    Event* obj = m_EventPool.Create(this);
    obj->SetData(data);
    m_Events.PushBack(obj);
    return HandleTo<EventHandle>(obj->GetHandlePtr());
}

// 0x710008e370
void Manager::DestroyEvent(const Handle& event) {
    Event* obj = const_cast<Handle&>(event).Get<Event>();
    if (obj == nullptr) {
        return;
    }
    m_Events.Erase(obj);
    m_EventPool.FreeIndexFirst(obj);
}

// 0x710008e460
void Manager::DestroyAllEvents() {
    for (Event* event = m_Events.Front(); event != nullptr;) {
        Event* next = event->m_Link.next;
        m_Events.Erase(event);
        m_EventPool.Free(event);
        event = next;
    }
}

// 0x710008e668
void EventFlag::SetName(const char* name) {
    m_Name.reset();
    if (name != nullptr) {
        m_Name.reset(static_cast<char*>(Alloc(strlen(name) + 1, ALLOC_ALIGNMENT)));
        strcpy(m_Name.get(), name);
    } else {
        m_Name.reset(static_cast<char*>(Alloc(1, ALLOC_ALIGNMENT)));
        m_Name[0] = '\0';
    }
}

// 0x710008e748
Handle Manager::CreateFlag(const data::EventFlagData* data) {
    if (data == nullptr) {
        return Handle();
    }
    const char* name = data->name;
    s32 value = data->value;
    EventFlag* flag = m_FlagPool.Alloc();
    flag->SetName(name);
    flag->m_Value = value;
    m_Flags.PushBack(flag);
    return HandleTo<Handle>(flag);
}

// 0x710008e820
Handle Manager::GetFlag(const char* name) {
    if (name != nullptr) {
        for (EventFlag* flag = m_Flags.Front(); flag != nullptr; flag = flag->m_Link.next) {
            if (strcmp(flag->GetName(), name) == 0) {
                return Handle(flag);
            }
        }
    }
    return Handle();
}

// 0x710008e8ac
s32 Manager::GetFlagIndex(const char* name) {
    if (name == nullptr) {
        return -1;
    }
    s32 index = 0;
    for (EventFlag* flag = m_Flags.Front(); flag != nullptr; flag = flag->m_Link.next) {
        if (strcmp(flag->GetName(), name) == 0) {
            return index;
        }
        index++;
    }
    return -1;
}

// 0x710008e930
Handle Manager::GetFlag(s32 index) {
    for (EventFlag* flag = m_Flags.Front(); flag != nullptr; flag = flag->m_Link.next) {
        if (index-- == 0) {
            return Handle(flag);
        }
    }
    return Handle();
}

// 0x710008e978
void Manager::SetEventValue(const char* flag_name, s32 val) {
    Handle handle = GetFlag(flag_name);
    EventFlag* flag = handle.Get<EventFlag>();
    if (flag != nullptr) {
        flag->m_Value = val;
    }
}

// 0x710008ea20
s32 Manager::GetEventValue(const char* flag_name) {
    Handle handle = GetFlag(flag_name);
    EventFlag* flag = handle.Get<EventFlag>();
    if (flag == nullptr) {
        return 0;
    }
    return flag->m_Value;
}

// 0x710008eabc
Handle Manager::CreateScript(const char* name) {
    Script* script = m_ScriptPool.Create(this, name);
    m_Scripts.PushBack(script);
    Handle handle;
    if (script != nullptr) {
        handle.Set(script->GetHandlePtr());
    }
    return handle;
}

// 0x710008ec24
void Manager::DestroyScript(const Handle& script) {
    HandlePtr* ptr = const_cast<Handle&>(script).GetPtr();
    Script* obj = Script::FromHandlePtr(ptr);
    if (ptr == nullptr) {
        return;
    }
    m_Scripts.Erase(obj);
    m_ScriptPool.FreeIndexFirst(obj);
}

// 0x710008ed1c
Handle Manager::FindScript(const char* name) {
    if (name != nullptr) {
        for (Script* script = m_Scripts.Front(); script != nullptr;) {
            Script* next = script->m_Link.next;
            if (strcmp(script->GetName(), name) == 0) {
                Handle handle;
                handle.Set(script->GetHandlePtr());
                return handle;
            }
            script = next;
        }
    }
    return Handle();
}

// 0x710008eda8
void Manager::DestroyEvent(Event* event) {
    m_Events.Erase(event);
    m_EventPool.FreeIndexFirst(event);
}

// 0x710008ee74
void Manager::AddScriptFunc(ScriptFuncBase* func) { m_ScriptFuncs.PushBack(func); }

}  // namespace evt
}  // namespace snd
