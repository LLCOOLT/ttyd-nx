#include "snd/evt/evt.h"

#include <string.h>

namespace snd {
namespace evt {

ScriptFuncBase::Result ScriptFuncLoop::Execute(bool first) {
    if (first && !m_Script->PopLoop()) {
        m_Count = m_Script->GetVar(m_Arg);
    }
    if (--m_Count < 0) {
        return RESULT_NEXT;
    }
    m_Script->PushLoop();
    return RESULT_JUMP;
}

void ScriptFuncIf::SetOp(const char* op) {
    if (strcmp(op, "==") == 0) {
        m_Op = OP_EQ;
    } else if (strcmp(op, "!=") == 0) {
        m_Op = OP_NE;
    } else if (strcmp(op, ">=") == 0) {
        m_Op = OP_GE;
    } else if (strcmp(op, "<=") == 0) {
        m_Op = OP_LE;
    } else if (strcmp(op, ">") == 0) {
        m_Op = OP_GT;
    } else if (strcmp(op, "<") == 0) {
        m_Op = OP_LT;
    }
}

// As in the game, ">=" opens the block whatever the result, and ">" and "<" never do.
ScriptFuncBase::Result ScriptFuncIf::Execute(bool first) {
    if (first && m_Script->PopLoop()) {
        return RESULT_NEXT;
    }
    s32 lhs = m_Script->GetVar(m_Lhs);
    s32 rhs = m_Script->GetVar(m_Rhs);
    switch (m_Op) {
    case OP_EQ:
        if (lhs == rhs) {
            m_Script->PushLoop();
            return RESULT_JUMP;
        }
        return RESULT_NEXT;
    case OP_NE:
        if (lhs != rhs) {
            m_Script->PushLoop();
            return RESULT_JUMP;
        }
        return RESULT_NEXT;
    case OP_GE:
        m_Script->PushLoop();
        return lhs >= rhs ? RESULT_JUMP : RESULT_NEXT;
    case OP_LE:
        if (lhs <= rhs) {
            m_Script->PushLoop();
            return RESULT_JUMP;
        }
        return RESULT_NEXT;
    case OP_GT:
        return lhs > rhs ? RESULT_JUMP : RESULT_NEXT;
    case OP_LT:
        return lhs < rhs ? RESULT_JUMP : RESULT_NEXT;
    default:
        return RESULT_NEXT;
    }
}

ScriptFuncBase::Result ScriptFuncReturn::Execute(bool first) { return RESULT_RETURN; }

void ScriptFuncSet::SetVar(s32 var) { m_Var = var; }

void ScriptFuncSet::SetValue(s32 value) { m_Value = value; }

ScriptFuncBase::Result ScriptFuncSet::Execute(bool first) {
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

void ScriptFuncAdd::SetVar(s32 var) { m_Var = var; }

void ScriptFuncAdd::SetValue(s32 value) { m_Value = value; }

// The variable is read but not used: the game's Add (and Sub) store the plain value, as Set does.
ScriptFuncBase::Result ScriptFuncAdd::Execute(bool first) {
    m_Script->GetVar(m_Var);
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

void ScriptFuncSub::SetVar(s32 var) { m_Var = var; }

void ScriptFuncSub::SetValue(s32 value) { m_Value = value; }

ScriptFuncBase::Result ScriptFuncSub::Execute(bool first) {
    m_Script->GetVar(m_Var);
    s32 value = m_Script->GetVar(m_Value);
    m_Script->SetVar(m_Var, value);
    return RESULT_NEXT;
}

}  // namespace evt
}  // namespace snd
