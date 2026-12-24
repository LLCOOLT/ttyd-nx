#include "snd/evt/evt.h"

#include <new>
#include <string.h>

#include "snd/fnd/fast_alloc.h"
#include "snd/proxy.h"

namespace snd {
namespace fnd {

// Kept (possibly original): instantiated here, the file that has the code in the original.
template class FastAlloc<evt::Script, 0>;
template class FastAlloc<evt::EventFlag, 0>;
template class FastAlloc<evt::Event, 0>;

}  // namespace fnd

namespace evt {

namespace {

/** A handle to `ptr`. */
// FAKE: in place of Handle(ptr), which writes the two halves of the empty handle in the other order.
template <typename H>
inline H HandleTo(const HandlePtr* ptr) {
    H handle;
    handle.Invalidate();
    handle.Set(ptr);
    return handle;
}

}  // namespace

Manager* Manager::s_Instance;

/** Frees the pools. */
Manager::~Manager() {
    m_EventPool.m_List.Destroy();
    m_EventPool.m_Initialized = false;
    m_FlagPool.m_List.Destroy();
    m_FlagPool.m_Initialized = false;
    m_ScriptPool.m_List.Destroy();
    m_ScriptPool.m_Initialized = false;
}

/** Makes the library's event manager. */
Manager* Manager::Create(snd::Manager* owner) {
    Manager* manager = new (Alloc(sizeof(Manager), ALLOC_ALIGNMENT)) Manager(owner);
    s_Instance = manager;
    return manager;
}

/** The library's event manager. */
Manager* Manager::GetInstance() {
    return s_Instance;
}

/** Does nothing; the pools are ready when they are made. */
void Manager::Initialize() {}

/** Destroys every event flag. */
void Manager::DestroyAllFlags() {
    for (EventFlag* flag = m_Flags.Front(); flag != nullptr;) {
        EventFlag* next = flag->m_Link.next;
        m_Flags.Erase(flag);
        m_FlagPool.Free(flag);
        flag = next;
    }
}

/** Destroys every script. */
void Manager::DestroyAllScripts() {
    for (Script* script = m_Scripts.Front(); script != nullptr;) {
        Script* next = script->m_Link.next;
        m_Scripts.Erase(script);
        m_ScriptPool.Free(script);
        script = next;
    }
}

/**
 * The work of a frame: starts the events whose condition holds, runs their scripts and destroys
 * the events that have ended.
 */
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

/** Starts the event `event`. */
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

/** Destroys the event behind a handle, if it still exists. */
void Manager::DestroyEvent(const Handle& event) {
    Event* obj = const_cast<Handle&>(event).Get<Event>();
    if (obj == nullptr) {
        return;
    }
    m_Events.Erase(obj);
    m_EventPool.FreeIndexFirst(obj);
}

/** Destroys every event. */
void Manager::DestroyAllEvents() {
    for (Event* event = m_Events.Front(); event != nullptr;) {
        Event* next = event->m_Link.next;
        m_Events.Erase(event);
        m_EventPool.Free(event);
        event = next;
    }
}

/** Copies `name` (an empty name for null). */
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

/** Makes an event flag with the name and the first value of `data`. */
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

/** A handle to the event flag `name`, empty if there is none. */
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

/** The number of the event flag `name`, -1 if there is none. */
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

/** A handle to event flag `index`. */
Handle Manager::GetFlag(s32 index) {
    for (EventFlag* flag = m_Flags.Front(); flag != nullptr; flag = flag->m_Link.next) {
        if (index-- == 0) {
            return Handle(flag);
        }
    }
    return Handle();
}

/** Sets the event flag `flag_name`. */
void Manager::SetEventValue(const char* flag_name, s32 val) {
    Handle handle = GetFlag(flag_name);
    EventFlag* flag = handle.Get<EventFlag>();
    if (flag != nullptr) {
        flag->m_Value = val;
    }
}

/** The value of the event flag `flag_name`, 0 if there is none. */
s32 Manager::GetEventValue(const char* flag_name) {
    Handle handle = GetFlag(flag_name);
    EventFlag* flag = handle.Get<EventFlag>();
    if (flag == nullptr) {
        return 0;
    }
    return flag->m_Value;
}

/** Makes an empty script called `name`. */
Handle Manager::CreateScript(const char* name) {
    Script* script = m_ScriptPool.Create(this, name);
    m_Scripts.PushBack(script);
    Handle handle;
    if (script != nullptr) {
        handle.Set(script->GetHandlePtr());
    }
    return handle;
}

/** Returns a script to its pool. */
void Manager::DestroyScript(const Handle& script) {
    HandlePtr* ptr = const_cast<Handle&>(script).GetPtr();
    Script* obj = Script::FromHandlePtr(ptr);
    if (ptr == nullptr) {
        return;
    }
    m_Scripts.Erase(obj);
    m_ScriptPool.FreeIndexFirst(obj);
}

/** The script `name`, an empty handle if there is none. */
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

/** Returns an event to its pool. */
void Manager::DestroyEvent(Event* event) {
    m_Events.Erase(event);
    m_EventPool.FreeIndexFirst(event);
}

/** Adds a parser for further commands of the sound scripts. */
void Manager::AddScriptParser(IScriptParser* parser) {
    m_ScriptParsers.PushBack(parser);
}

}  // namespace evt
}  // namespace snd
