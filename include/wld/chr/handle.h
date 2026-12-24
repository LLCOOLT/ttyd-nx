#pragma once

// The script type chr::Handle (0x20 bytes): a handle to any character. Natives take it by value.
// The class is in wld/chr/chr_handle.h; the lookups by name are here.

#include "types.h"
#include "wld/chr/chr.h"
#include "wld/chr/chr_handle.h"

namespace wld {
namespace chr {

/** The character called `name`. `owner` scopes the search; the script functions pass an empty handle. */
ChrHandle GetHandle(const char* name, ChrHandle owner);
/**
 * The same search ("me" is `owner`) over the field managers' globals and over the field manager's
 * sub-managers.
 */
ChrHandle GetFieldHandle(const char* name, ChrHandle owner);
ChrHandle GetManagerHandle(const char* name, ChrHandle owner);

}  // namespace chr
}  // namespace wld
