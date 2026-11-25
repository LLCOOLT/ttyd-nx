// as::ContextHandle: the script's access to a context's local work variables (0x71003bcdf4).

#include "as/context.h"
#include "as/handle.h"
#include "as/variable.h"

namespace as {

Variable& ContextHandle::getLW_Var(s32 no) const {
    return get()->m_LocalWork[no];
}

}  // namespace as
