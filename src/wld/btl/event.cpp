// Tests of the scripts the battle runs (see the header).

#include "wld/btl/event.h"

#include "as/context.h"
#include "pouch/pouch.h"
#include "wld/btl/audience/constants.h"
#include "wld/btl/battle.h"

namespace wld {
namespace btl {

AudienceMember* GetAudienceMember(s32 no) { return &g_BattleWork->m_Audience->m_Members[no]; }

bool IsAudienceSeated(s32 no) {
    return (g_BattleWork->m_Audience->m_Members[no].m_Flags & AUDIENCE_FLAG_SEATED_MASK) ==
           audience::BATTLE_AUDIENCE_FLAG_ENABLE;
}

// FAKE: main has no copy of the functions of this file. They are apart from their callers so that
// the compiler inlines them only at the link.
f32 GetFieldTimeStep() { return pouch::g_PouchData->fieldTimeStep; }

namespace unit {

// FAKE: the test is a call into another file (as::IsRunningContext), so that callers do not know that this
// only reads and load the handle's fields again after it.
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
