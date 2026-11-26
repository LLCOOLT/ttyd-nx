#pragma once

// Tests of the scripts the battle runs, shared by its units: they are defined out of line
// (src/wld/btl/event.cpp), so their callers inline them only at link time.

#include "as/handle.h"

namespace wld {
namespace btl {

struct AudienceMember;

// Member `no` of the audience, and whether that member is seated. main has no copy out of line:
// the audience's sound functions (src/wld/btl/work.cpp) inline them at link time, which is why
// their loops reload g_BattleWork after a store into a new vector.
AudienceMember* GetAudienceMember(s32 no);
bool IsAudienceSeated(s32 no);

namespace unit {

// True while the context `handle` names is registered and runs (0x71007267e0).
bool IsRunningEvent(const as::ContextHandle& handle);

// True while the context `handle` names runs, registered or not. main has no copy out of line.
bool IsEventBusy(const as::ContextHandle& handle);

}  // namespace unit
}  // namespace btl
}  // namespace wld
