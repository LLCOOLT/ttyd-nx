#pragma once

// Handles to scripts and running script threads (script types as::ScriptHandle and
// as::ContextHandle, 0x18 bytes each). Natives take and return them by value. Only declared.

namespace as {

class ScriptHandle;
class ContextHandle;

}  // namespace as
