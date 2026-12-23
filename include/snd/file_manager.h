#pragma once

// snd::FileManager: opens the files the library reads through the proxy (snd::IProxy::CreateFile)
// and keeps them until they are closed (class name from RTTI), each a snd::target::File reached by
// a snd::Handle. The manager makes the only one.

#include "snd/fnd/list.h"
#include "snd/handle_ptr.h"
#include "types.h"

namespace snd {

class Manager;

namespace target {
class File;
}  // namespace target

class FileManager {
public:
    // FAKE: the list is made with offset 0 and its offset set in the body, so the offset store
    // comes after the stores of the list's two reference members, as in main.
    explicit FileManager(Manager* owner) : m_Owner(owner), m_Files() { m_Files.m_Offset = 0x10; }
    // (0x710002b298, 0x710002b2ac)
    virtual ~FileManager();

    // Makes the file manager (0x710002b2b0).
    static FileManager* Create(Manager* owner);
    // Nothing to set up or take down (0x710002b320, 0x710002b324).
    void Initialize();
    void Finalize();
    // Opens `path` as a plain file or an ELF file, with the read flags `flags` (the data's
    // alignment; 0x710002b328, 0x710002b3f0).
    Handle OpenFile(const char* path, s32 flags);
    Handle OpenElfFile(const char* path, s32 flags);
    // Closes a file it opened, by handle or itself (0x710002b4b8, 0x710002b578).
    void CloseFile(Handle& file);
    void CloseFile(target::File* file);

    // The file manager (0x71024d4200).
    // Kept (possibly original): hidden visibility, here and below: main reaches it directly, as from its own file.
    static __attribute__((visibility("hidden"))) FileManager* s_Instance;

    Manager* m_Owner;
    fnd::List<target::File> m_Files;
};

}  // namespace snd
