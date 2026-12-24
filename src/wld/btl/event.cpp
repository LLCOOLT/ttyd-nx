// Small helpers of the battle: its audience, the frame's time and the scripts it runs (described in the
// header).
// FAKE: the original has them inlined everywhere. They are in a file of their own so that the compiler
// inlines them late.

#include "wld/btl/event.h"

#include "as/context.h"
#include "pouch/pouch.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"

namespace wld {
namespace btl {

AudienceMember* GetAudienceMember(s32 no) {
    return &g_BattleWork->m_Audience->m_Members[no];
}

bool IsAudienceSeated(s32 no) {
    return (g_BattleWork->m_Audience->m_Members[no].m_Flags & AUDIENCE_FLAG_SEATED_MASK) ==
           audience::BATTLE_AUDIENCE_FLAG_ENABLE;
}

f32 GetFieldTimeStep() {
    return pouch::g_PouchData->fieldTimeStep;
}

namespace unit {

// FAKE: the test is a call into another file (as::IsRunningContext), so that callers read the handle again
// after it.
bool IsRunningEvent(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && as::IsRunningContext(context);
}

bool IsEventBusy(const as::ContextHandle& handle) {
    as::Context* context = handle.get();
    return context != nullptr && context->m_State == as::Context::STATE_RUNNING;
}

}  // namespace unit
}  // namespace btl
}  // namespace wld
