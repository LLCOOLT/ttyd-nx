#pragma once

// Tests of the scripts the battle runs, shared by its units: they are defined out of line
// (src/wld/btl/event.cpp), so their callers inline them only at link time.

#include "as/handle.h"

namespace wld {
namespace btl {
namespace unit {

// True while the context `handle` names is registered and runs (0x71007267e0).
bool IsRunningEvent(const as::ContextHandle& handle);

// True while the context `handle` names runs, registered or not. main has no copy out of line.
bool IsEventBusy(const as::ContextHandle& handle);

}  // namespace unit
}  // namespace btl
}  // namespace wld
