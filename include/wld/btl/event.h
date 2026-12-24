#pragma once

// Small helpers of the battle: its audience, the frame's time and the scripts it runs.
// FAKE: defined out of line (src/wld/btl/event.cpp), so that the compiler inlines them late.

#include "as/handle.h"

namespace wld {
namespace btl {

struct AudienceMember;

/** Member `no` of the audience, and whether that member is seated. */
AudienceMember* GetAudienceMember(s32 no);
bool IsAudienceSeated(s32 no);

/** The field clock's step this frame (PouchData::fieldTimeStep). */
// FAKE: out of line, so that the compiler inlines it late.
f32 GetFieldTimeStep();

namespace unit {

/** True while the context `handle` names is registered and runs. */
bool IsRunningEvent(const as::ContextHandle& handle);

/** True while the context `handle` names runs, registered or not. */
bool IsEventBusy(const as::ContextHandle& handle);

}  // namespace unit
}  // namespace btl
}  // namespace wld
