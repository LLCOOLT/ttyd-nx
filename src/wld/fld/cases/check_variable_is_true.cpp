// The check of the cases cases::EntryVariableIsTrue sets up: wld::fld::cases::Check_VariableIsTrue
// (a script value becomes true).

#include <string.h>

#include "angelscript.h"
#include "as/context.h"
#include "as/manager.h"
#include "as/script.h"
#include "as/variable.h"
#include "script/game.h"

namespace wld {
namespace fld {
namespace cases {

// The getter runs in the script of the calling context, or in the script of the getter's module
// when that does not have it.
// FIXME: m_GetterContext holds a copy of the getter's declaration.
// 0x7100571a84
void Check_VariableIsTrue::Param::setGetter(asIScriptFunction* getter) {
    getter->AddRef();
    m_Getter = getter;
    m_Script = as::Context::running()->m_Script;
    const char* decl = m_Getter->GetDeclaration(true, true, false);
    size_t size = strlen(decl) + 1;
    m_GetterContext = new u8[size];
    memcpy(m_GetterContext, decl, size);
    if (as::g_Manager->findFunction(m_Script.get(), reinterpret_cast<const char*>(m_GetterContext), nullptr, false) ==
        nullptr) {
        const char* moduleName = as::Context::current()->m_ScriptContext->GetFunction(0)->GetModuleName();
        m_Script = as::g_Manager->findScript(moduleName);
    }
}

// True once the value is true, until the case has run (m_Done), and again after it turns false.
// 0x7100571c94
bool Check_VariableIsTrue::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    as::Variable* variable = param->m_Variable;
    bool value;
    if (variable != nullptr) {
        switch (variable->m_Type) {
        case as::Variable::TYPE_INT:
            // FAKE: keeps INT's switch target apart from HEX's, as two cases sharing one block (docs/FAKES.md)
            FAKE_BARRIER();
            [[fallthrough]];
        case as::Variable::TYPE_HEX:
            value = variable->m_Value.i != 0;
            break;
        case as::Variable::TYPE_FLOAT:
            value = variable->m_Value.f != 0.0f;
            break;
        default:
            value = variable->m_Value.boolean;
            break;
        }
        // FAKE: &m_Done taken in each switch arm and kept as a pointer (docs/FAKES.md)
        bool* done = &param->m_Done;
        FAKE_VALUE(done);
        if (!value) {
            *done = false;
            return false;
        }
        return !*done;
    }
    if (param->m_Flag != nullptr) {
        value = *param->m_Flag;
    } else {
        if (param->m_Getter == nullptr) {
            return false;
        }
        // The getter runs once per change: a context is made while none runs.
        if (!param->m_Value) {
            as::Script* script = param->m_Script.get();
            if (script != nullptr) {
                param->m_Context = as::g_Manager->createContext(script->m_Name, param->m_Script,
                                                                reinterpret_cast<const char*>(param->m_GetterContext),
                                                                param->m_Getter, 0, 0x8000, 2);
                as::g_Manager->executeContext(param->m_Context, &param->m_Changed);
                param->m_Value = true;
            }
        }
        if (param->m_Value) {
            as::Context* context = param->m_Context.get();
            if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
                param->m_Value = false;
            }
        }
        if (!param->m_Changed) {
            param->m_Done = false;
            return false;
        }
        return !param->m_Done;
    }
    if (!value) {
        param->m_Done = false;
        return false;
    }
    return !param->m_Done;
}

// 0x7100571eb8
void Check_VariableIsTrue::run(Obj* obj, chr::Chr* chr) {
    obj->m_Param.get<Param>()->m_Done = true;
    // FAKE: main passes no character (x2 is whatever the vtable call left); ObjCheck::run ignores it
    chr::Chr* unspecified;
    ObjCheck::run(obj, unspecified);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
