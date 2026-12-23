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

// 0x71007267e0
// The registered test is out of this unit (as::IsRunningContext), so callers are not told that this
// only reads: main loads its fields again after the calls it keeps (StageWork::aftereffect).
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
