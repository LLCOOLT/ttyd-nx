#pragma once

// Looking up the script functions the field's characters run for their events.

#include "as/handle.h"
#include "as/manager.h"
#include "as/script.h"

namespace as {

inline asIScriptFunction* Manager::findFunction(const ScriptHandle& script, const char* decl) {
    return findFunction(script.get(), decl, nullptr, false);
}

}  // namespace as
