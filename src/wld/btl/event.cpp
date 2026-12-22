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

f32 GetFieldTimeStep() { return pouch::g_PouchData->fieldTimeStep; }

namespace unit {

// 0x71007267e0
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
