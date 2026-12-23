#pragma once

// A script's source file (RTTI class as::File, 0x90 bytes): a path and the fs::File the manager loaded
// for it. The method names are invented (docs/NAME_PROVENANCE.md).

#include <string.h>

#include "types.h"

namespace fs {
class File;
}

namespace as {

class File {
public:
    /** The file `path`, not loaded yet. */
    explicit File(const char* path) : m_Path(), m_File(nullptr) { strcpy(m_Path, path); }
    virtual ~File();

    /** Does nothing. */
    virtual void update();
    /** Loads the file named m_Path, waiting for it or not. */
    virtual void load();
    virtual void loadAsync();
    /** Whether the data is loaded. */
    virtual bool isReady();
    /** The file's data and size, or null and 0 if it is not loaded. */
    virtual const u8* getData();
    virtual s32 getSize();

    char m_Path[0x80];
    fs::File* m_File;
};

}  // namespace as
