#include "snd/evt/evt.h"

#include <new>
#include <stdio.h>

#include "snd/proxy.h"

namespace snd {
namespace evt {

// 0x710008ce14
Event::~Event() {
    if (m_Condition.GetPtr() != nullptr) {
        fnd::Delete(static_cast<IEvent*>(m_Condition.GetPtr()));
        m_Condition.clear();
    }
    if (m_Script != nullptr) {
        Manager* manager = m_Manager;
        Handle script;
        // FAKE: Invalidate() orders m_Index before m_Serial.
        script.Invalidate();
        script.Set(m_Script->GetHandlePtr());
        manager->DestroyScript(script);
        m_Script = nullptr;
    }
}

void Event::Update() {
    if (m_Finished) {
        return;
    }
    IEvent* condition = static_cast<IEvent*>(m_Condition.GetPtr());
    if (condition == nullptr || !m_Running) {
        return;
    }
    if (condition->Execute(false)) {
        return;
    }
    m_Running = false;
    if (!condition->IsRepeat()) {
        m_Finished = true;
    }
}

void Event::Release() { m_Manager->DestroyEvent(this); }

// 0x710008cfdc
void Event::SetData(const data::EventData* data) {
    m_Data = data;

    // The script parsed for the data's name, parsed now if this is the first event of the name.
    Handle source_handle = m_Manager->FindScript(data->name);
    Script* source = Script::FromHandlePtr(source_handle.GetPtr());
    if (source == nullptr) {
        source_handle = m_Manager->CreateScript(data->name);
        source = Script::FromHandlePtr(source_handle.GetPtr());
        source->Parse(data->script);
    }

    // The event's own copy, "<event>_<data>".
    // FAKE: the original formats through a vsprintf wrapper (0x71003bf170) that ignores the size.
    char name[0x100];
    snprintf(name, sizeof(name), "%s_%s", GetName(), data->name);
    Handle script = m_Manager->CreateScript(name);
    m_Script = Script::FromHandlePtr(script.GetPtr());
    m_Script->Assign(*source);

    IEvent* condition;
    EventFlag* flag;
    switch (data->type) {
    case 0:
        condition = new (Alloc(sizeof(IEventAlways), ALLOC_ALIGNMENT)) IEventAlways();
        break;
    case 1: {
        IEventFlagSet* flag_set = new (Alloc(sizeof(IEventFlagSet), ALLOC_ALIGNMENT)) IEventFlagSet();
        flag_set->m_Flag = m_Manager->GetFlag(data->flagName);
        flag_set->m_Value = data->flagValue;
        flag = flag_set->m_Flag.Get<EventFlag>();
        if (flag != nullptr) {
            flag_set->m_LastValue = flag->m_Value;
        }
        condition = flag_set;
        break;
    }
    case 2: {
        IEventFlagChange* flag_change =
            new (Alloc(sizeof(IEventFlagChange), ALLOC_ALIGNMENT)) IEventFlagChange();
        flag_change->m_Flag = m_Manager->GetFlag(data->flagName);
        flag = flag_change->m_Flag.Get<EventFlag>();
        if (flag != nullptr) {
            flag_change->m_LastValue = flag->m_Value;
        }
        condition = flag_change;
        break;
    }
    default:
        // As in the game, an unknown kind leaves no condition, which the stores below then write
        // through.
        condition = nullptr;
        break;
    }
    condition->m_Script = m_Script;
    condition->m_Data = m_Data;
    Handle condition_handle;
    condition_handle.Set(condition);
    m_Condition = condition_handle;
}

// 0x710008d2a8
void Event::SetVoice(const Handle& voice) {
    if (m_Script != nullptr) {
        m_Script->SetSeqVoice(voice);
    }
}

// 0x710008d2b8
void Event::SetSlot(const Handle& slot) {
    if (m_Script != nullptr) {
        m_Script->SetVibVoice(slot);
    }
}

// 0x710008d2c8
void Event::SetActor(const Handle& actor) {
    if (m_Script != nullptr) {
        m_Script->SetActor(actor);
    }
}

// 0x710008d2d8
void Event::CheckStart() {
    IEvent* condition = static_cast<IEvent*>(m_Condition.GetPtr());
    if (condition == nullptr || m_Finished || m_Running || !condition->Check()) {
        return;
    }
    m_Running = true;
    if (condition->Execute(true)) {
        return;
    }
    m_Running = false;
    if (!condition->IsRepeat()) {
        m_Finished = true;
    }
}

}  // namespace evt
}  // namespace snd
