// as::ContextHandle: the script's access to a context's local work variables.

#include "as/context.h"
#include "as/handle.h"
#include "as/variable.h"

namespace as {

/** The context's local work variable `no` (the script's lw). */
Variable& ContextHandle::getLW_Var(s32 no) const {
    return get()->m_LocalWork[no];
}

bool IsRunningContext(const Context* context) {
    return context->m_HandleIndex != HandlePtr::INVALID_INDEX &&
           g_HandleTable[context->m_HandleIndex].ptr == context &&
           context->m_State == Context::STATE_RUNNING;
}

}  // namespace as
