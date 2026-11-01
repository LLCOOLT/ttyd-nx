#include "snd/evt/evt.h"

#include <algorithm>

namespace snd {
namespace evt {

void Script::Update() {
    if (!m_Running || m_Finished) {
        return;
    }
    while (m_Current != nullptr) {
        m_Current->m_Script = this;
        ScriptFuncBase* next;
        switch (m_Current->Execute(m_FirstStep)) {
        case ScriptFuncBase::RESULT_RETURN:
            next = m_Current->m_Return;
            break;
        case ScriptFuncBase::RESULT_NEXT:
            next = m_Current->m_Next;
            break;
        case ScriptFuncBase::RESULT_JUMP:
            next = m_Current->m_Jump;
            break;
        case ScriptFuncBase::RESULT_WAIT:
            m_FirstStep = false;
        default:
            if (m_Current != nullptr) {
                return;
            }
            m_Running = false;
            m_Finished = true;
            return;
        }
        m_FirstStep = true;
        m_Current = next;
    }
    m_Running = false;
    m_Finished = true;
}

void Script::Assign(const Script& script) {
    m_Begin = script.m_Begin;
    m_End = script.m_End;
    m_Running = false;
}

void Script::Start() {
    if (m_Current == nullptr) {
        m_Current = m_Begin;
    }
    m_LoopDepth = 0;
    m_FirstStep = true;
    m_Running = true;
    m_Finished = false;
}

bool Script::IsRunning() const { return m_Current != nullptr; }

s32 Script::GetLocal(s32 index) const { return m_Locals[index]; }

s32 Script::GetVar(s32 arg) {
    if (arg <= FLAG_BASE) {
        Handle flag = m_Manager->GetFlag(FLAG_BASE - arg);
        return static_cast<EventFlag*>(flag.GetPtr())->m_Value;
    }
    if (arg <= LOCAL_BASE) {
        return m_Locals[static_cast<u32>(LOCAL_BASE - arg)];
    }
    return arg;
}

void Script::SetVar(s32 arg, s32 value) {
    value = std::min(std::max(value, -0x8000), 0x7fff);
    if (arg <= FLAG_BASE) {
        Handle flag = m_Manager->GetFlag(FLAG_BASE - arg);
        static_cast<EventFlag*>(flag.GetPtr())->m_Value = value;
    } else if (arg <= LOCAL_BASE) {
        m_Locals[static_cast<u32>(LOCAL_BASE - arg)] = value;
    }
}

}  // namespace evt
}  // namespace snd
