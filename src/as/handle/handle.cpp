// as::Handle: copying and comparing, and lookups of handles for other files.

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/script.h"

#include <string.h>

namespace as {

/** Copies the slot and serial; the cached pointer is looked up again. */
template <class T>
Handle<T>& Handle<T>::operator=(const Handle& handle) {
    m_Serial = handle.m_Serial;
    m_Index = handle.m_Index;
    m_Ptr = get();
    return *this;
}

/** Whether both name the same live object (or none). */
template <class T>
bool Handle<T>::operator==(const Handle& handle) const {
    return get() == handle.get();
}

// Kept (possibly original): the original has the code of both instances in this file.
template class Handle<Script>;
template class Handle<Context>;

/** A handle to `script`, for the loop of Manager::destroyScripts (see as/handle.h). */
ScriptHandle ScriptHandle::Make(Script* script) {
    return ScriptHandle(script);
}

/** The live context `handle` names, or null, for MobjBreakReaction. */
// FAKE: get() in another file than its caller, so that it is inlined only at the link.
Context* GetContextAtLink(const ContextHandle& handle) {
    return handle.get();
}

/** The live script `handle` names, or null, for Npc::switchAll. */
// FAKE: get() in another file than its caller, so that it is inlined only at the link.
Script* GetScriptAtLink(const ScriptHandle& handle) {
    return handle.get();
}

/** The empty handle FindScriptAtLink returns. */
// FAKE: sets the index a second time, so that the pointer is not the member stored last.
static ScriptHandle EmptyScriptHandle() {
    ScriptHandle handle;
    handle.m_Index = HandlePtr::INVALID_INDEX;
    return handle;
}

/** The loaded script named `name`, for puniModeChangeAway. */
// FAKE: a copy of Manager::findScript in another file than its caller, so that it is inlined only at the link.
ScriptHandle FindScriptAtLink(Manager* manager, const char* name) {
    if (name != nullptr && name[0] != '\0') {
        manager->m_ScriptMutex.Lock();
        for (Script* script = manager->m_Scripts; script != nullptr; script = script->m_Next) {
            if (script->m_BuildState >= 0 && strcmp(script->m_Name, name) == 0) {
                manager->m_ScriptMutex.Unlock();
                return ScriptHandle(script);
            }
        }
        manager->m_ScriptMutex.Unlock();
    }
    return EmptyScriptHandle();
}

}  // namespace as
