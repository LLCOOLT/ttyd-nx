// The members of as::Handle that callers inline only at link time.

#include "as/context.h"
#include "as/handle.h"
#include "as/manager.h"
#include "as/script.h"

#include <string.h>

namespace as {

template <class T>
Handle<T>& Handle<T>::operator=(const Handle& handle) {
    m_Serial = handle.m_Serial;
    m_Index = handle.m_Index;
    m_Ptr = get();
    return *this;
}

template <class T>
bool Handle<T>::operator==(const Handle& handle) const {
    return get() == handle.get();
}

// Kept (possibly original): instantiated here, the file that has the code in main.
template class Handle<Script>;
template class Handle<Context>;

ScriptHandle ScriptHandle::Make(Script* script) {
    return ScriptHandle(script);
}

// FAKE: get() out of line (no symbol of its own in main) for MobjBreakReaction (0x7100a23c70),
// where main inlines the context's lookup only at the link.
Context* GetContextAtLink(const ContextHandle& handle) {
    return handle.get();
}

// FAKE: the same for a script handle, for Npc::switchAll (0x710040ae14), where main also inlines
// the script's lookups only at the link.
Script* GetScriptAtLink(const ScriptHandle& handle) {
    return handle.get();
}

// FAKE: the empty handle of FindScriptAtLink, written serial, pointer, index (the index store of
// the constructor is dead and removed). With the pointer stored last, as by ScriptHandle(),
// InstCombine merges it with the found path's pointer store (one store of a phi); main stores the
// pointer on each path (puniModeChangeAway, 0x7100853120: 0x198-0x1a4, 0x24c).
static ScriptHandle EmptyScriptHandle() {
    ScriptHandle handle;
    handle.m_Index = HandlePtr::INVALID_INDEX;
    return handle;
}

// FAKE: a copy of Manager::findScript (no symbol of its own in main) for puniModeChangeAway
// (0x7100853120), where main inlines findScript only at the link. Inlined earlier, the handle's
// pointer store of both returns becomes one store of a phi; main keeps one store per return.
// Manager::findScript itself stays noinline (src/as/context.cpp).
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
