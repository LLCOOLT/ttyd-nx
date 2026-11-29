#pragma once

// A script's source file (RTTI class as::File, 0x90 bytes): a path and the fs::File the
// manager loaded for it. Its code is at 0x71003bce40 (not decompiled yet; the method names are
// invented, see NAME_PROVENANCE.md).

#include <string.h>

#include "types.h"

namespace fs {
class File;
}

namespace as {

class File {
public:
    // The file `path`, not loaded yet (inline where the manager makes a script).
    explicit File(const char* path) : m_Path(), m_File(nullptr) { strcpy(m_Path, path); }
    virtual ~File();  // 0x71003bce40

    // Does nothing (0x71003bcfb4).
    virtual void update();
    // Loads the file named m_Path, waiting for it (0x71003bcee0) or not (0x71003bcf1c).
    virtual void load();
    virtual void loadAsync();
    // Whether the data is loaded (0x71003bcf58).
    virtual bool isReady();
    // The file's data and size, or null and 0 if it is not loaded (0x71003bcf7c, 0x71003bcf9c).
    virtual const u8* getData();
    virtual s32 getSize();

    char m_Path[0x80];
    fs::File* m_File;
};

}  // namespace as
