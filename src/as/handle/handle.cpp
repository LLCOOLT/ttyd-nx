// The members of as::Handle that callers inline only at link time.

#include "as/context.h"
#include "as/handle.h"
#include "as/script.h"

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

template class Handle<Script>;
template class Handle<Context>;

ScriptHandle ScriptHandle::Make(Script* script) {
    return ScriptHandle(script);
}

}  // namespace as
