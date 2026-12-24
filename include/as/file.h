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
    /** Starts loading the file m_Path on the loading thread; isReady tells when it is there. */
    virtual void loadAsync();
    /** Loads the file m_Path before it returns. */
    virtual void loadNow();
    /** Whether the data is loaded. */
    virtual bool isReady();
    /** The file's data, or null if it is not loaded. */
    virtual const u8* getData();
    /** The size of the data in bytes, 0 if it is not loaded. */
    virtual s32 getSize();

    char m_Path[0x80];
    fs::File* m_File;
};

}  // namespace as
