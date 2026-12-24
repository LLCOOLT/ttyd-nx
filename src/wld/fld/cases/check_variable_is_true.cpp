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

/**
 * The getter runs in the script of the calling context, or in the script of the getter's module
 * when that does not have it.
 */
void Check_VariableIsTrue::Param::setGetter(asIScriptFunction* getter) {
    getter->AddRef();
    m_Getter = getter;
    m_Script = as::Context::running()->m_Script;
    const char* decl = m_Getter->GetDeclaration(true, true, false);
    size_t size = strlen(decl) + 1;
    m_GetterDecl = new char[size];
    memcpy(m_GetterDecl, decl, size);
    if (as::g_Manager->findFunction(m_Script.get(), m_GetterDecl, nullptr, false) ==
        nullptr) {
        const char* moduleName = as::Context::current()->m_ScriptContext->GetFunction(0)->GetModuleName();
        m_Script = as::g_Manager->findScript(moduleName);
    }
}

/** True once the value is true, until the case has run (m_Done), and again after it turns false. */
bool Check_VariableIsTrue::check(Obj* obj, chr::Chr* chr) {
    Param* param = obj->m_Param.get<Param>();
    as::Variable* variable = param->m_Variable;
    bool value;
    if (variable != nullptr) {
        switch (variable->m_Type) {
        case as::Variable::TYPE_INT:
            // FAKE: keeps this case apart from the next one, which does the same.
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
        // FAKE: the flag is reached through a pointer that is taken once.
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
        // The getter runs again whenever its last run is over; until then its last result counts.
        if (!param->m_GetterRunning) {
            as::Script* script = param->m_Script.get();
            if (script != nullptr) {
                param->m_Context = as::g_Manager->createContext(script->m_Name, param->m_Script,
                                                                param->m_GetterDecl,
                                                                param->m_Getter, 0, RUN_CTRL_SYSTEM,
                                                                as::CONTEXT_MAIN_THREAD);
                as::g_Manager->executeContext(param->m_Context, &param->m_GetterResult);
                param->m_GetterRunning = true;
            }
        }
        if (param->m_GetterRunning) {
            as::Context* context = param->m_Context.get();
            if (context == nullptr || context->m_State != as::Context::STATE_RUNNING) {
                param->m_GetterRunning = false;
            }
        }
        if (!param->m_GetterResult) {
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

/** Runs the case and marks it done, so that it runs once. */
void Check_VariableIsTrue::run(Obj* obj, chr::Chr* chr) {
    obj->m_Param.get<Param>()->m_Done = true;
    // FAKE: the argument is not set, as in the original: ObjCheck::run does not read it.
    chr::Chr* unspecified;
    ObjCheck::run(obj, unspecified);
}

}  // namespace cases
}  // namespace fld
}  // namespace wld
