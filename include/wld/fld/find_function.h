#pragma once

// Looking up the script functions the field's characters run for their events.

#include "as/handle.h"
#include "as/manager.h"
#include "as/script.h"

namespace as {

/** The function with the declaration `decl` in `script`, or null. */
inline asIScriptFunction* Manager::findFunction(const ScriptHandle& script, const char* decl) {
    return findFunction(script.get(), decl, nullptr, false);
}

/** The method `decl` of the class `ns`::`type` in `script`, or null. */
inline asIScriptFunction* Manager::findMethod(const ScriptHandle& script, const char* ns, const char* type,
                                              const char* decl) {
    return findMethod(script.get(), ns, type, decl);
}

}  // namespace as
