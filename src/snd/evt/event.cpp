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

// The condition for the data's kind, watching the data's flag for the flag kinds.
static IEvent* CreateCondition(const Event* event, const data::EventData* data) {
    IEvent* condition;
    EventFlag* flag;
    switch (data->type) {
    case 0:
        condition = new (Alloc(sizeof(IEventAlways), ALLOC_ALIGNMENT)) IEventAlways;
        break;
    case 1: {
        IEventFlagSet* flag_set = new (Alloc(sizeof(IEventFlagSet), ALLOC_ALIGNMENT)) IEventFlagSet();
        Handle flagHandle = event->m_Manager->GetFlag(data->flagName);
        s32 value = data->flagValue;
        flag_set->m_Flag = flagHandle;
        flag_set->m_Value = value;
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
        flag_change->m_Flag = event->m_Manager->GetFlag(data->flagName);
        flag = flag_change->m_Flag.Get<EventFlag>();
        if (flag != nullptr) {
            flag_change->m_LastValue = flag->m_Value;
        }
        condition = flag_change;
        break;
    }
    default:
        // As in the game, an unknown kind leaves no condition, which SetData then writes
        // through.
        condition = nullptr;
        break;
    }
    return condition;
}

// 0x710008cfdc
void Event::SetData(const data::EventData* data) {
    m_Data = data;

    // The script parsed for the data's name, parsed now if this is the first event of the name.
    Script* source = Script::FromHandlePtr(m_Manager->FindScript(data->name).GetPtr());
    if (source == nullptr) {
        source = Script::FromHandlePtr(m_Manager->CreateScript(data->name).GetPtr());
        source->Parse(data->script);
    }

    // The event's own copy, "<event>_<data>".
    char name[0x100];
    Sprintf(name, sizeof(name), "%s_%s", GetName(), data->name);
    m_Script = Script::FromHandlePtr(m_Manager->CreateScript(name).GetPtr());
    m_Script->Assign(*source);

    IEvent* condition = CreateCondition(this, data);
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
