#include "snd/evt/evt.h"

namespace snd {
namespace evt {

bool IEventAlways::Check() { return true; }

/** Starts the script, or reports whether it is still running. */
bool IEvent::Execute(bool start) {
    if (m_Script == nullptr) {
        return false;
    }
    if (start) {
        m_Script->Start();
        return true;
    }
    return m_Script->IsRunning();
}

bool IEvent::IsRepeat() const {
    if (m_Data == nullptr) {
        return false;
    }
    return m_Data->repeat;
}

bool IEventFlagSet::Check() {
    EventFlag* flag = static_cast<EventFlag*>(m_Flag.GetPtr());
    if (flag == nullptr) {
        return false;
    }
    if (flag->m_Value == m_LastValue) {
        return false;
    }
    m_LastValue = flag->m_Value;
    return m_Value == flag->m_Value;
}

bool IEventFlagChange::Check() {
    EventFlag* flag = static_cast<EventFlag*>(m_Flag.GetPtr());
    if (flag == nullptr) {
        return false;
    }
    if (flag->m_Value == m_LastValue) {
        return false;
    }
    m_LastValue = flag->m_Value;
    return true;
}

EventFlag::~EventFlag() { m_Name.reset(); }

}  // namespace evt
}  // namespace snd
