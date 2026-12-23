#pragma once

// The script type chr::Handle (0x20 bytes): a handle to any character. Natives take it by value.
// The class is in wld/chr/chr_handle.h; the lookups by name are here.

#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/chr_handle.h"

namespace wld {
namespace chr {

// The character called `name` (0x71003f2050). `owner` scopes the search; the natives pass an
// empty handle.
ChrHandle GetHandle(const char* name, ChrHandle owner);
// The same search ("me" is `owner`) over the field managers' globals (0x7100510690) and over the
// field manager's sub-managers (0x7100510b60).
ChrHandle GetFieldHandle(const char* name, ChrHandle owner);
ChrHandle GetManagerHandle(const char* name, ChrHandle owner);

}  // namespace chr
}  // namespace wld
