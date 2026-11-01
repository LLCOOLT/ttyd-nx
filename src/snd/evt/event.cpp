#include "snd/evt/evt.h"

namespace snd {
namespace evt {

Event::~Event() {
    if (m_Condition.GetPtr() != nullptr) {
        fnd::Delete(static_cast<IEvent*>(m_Condition.GetPtr()));
    }
    m_Condition = Handle();
    if (m_Script != nullptr) {
        Manager* manager = m_Manager;
        Handle script;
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

}  // namespace evt
}  // namespace snd
