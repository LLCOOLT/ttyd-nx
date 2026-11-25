// Tests of the scripts the battle runs (see the header).

#include "wld/btl/event.h"

#include "as/context.h"

namespace wld {
namespace btl {
namespace unit {

bool IsRunningEvent(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_HandleIndex != as::HandlePtr::INVALID_INDEX &&
           as::g_HandleTable[context->m_HandleIndex].ptr == context &&
           context->m_State == as::Context::STATE_RUNNING;
}

bool IsEventBusy(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
