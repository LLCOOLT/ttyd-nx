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
    // comes after the stores of the list's two reference members, as in the original.
    explicit FileManager(Manager* owner) : m_Owner(owner), m_Files() { m_Files.m_Offset = 0x10; }
    virtual ~FileManager();

    /** Makes the file manager. */
    static FileManager* Create(Manager* owner);
    /** Nothing to set up or take down. */
    void Initialize();
    void Finalize();
    /**
     * Opens `path` as a plain file or an ELF file, with the read flags `flags` (the data's
     * alignment).
     */
    Handle OpenFile(const char* path, s32 flags);
    Handle OpenElfFile(const char* path, s32 flags);
    /** Closes a file it opened, by handle or itself. */
    void CloseFile(Handle& file);
    void CloseFile(target::File* file);

    // The file manager.
    // Kept (possibly original): hidden visibility, here and below: the original reaches it directly, as from its own file.
    static __attribute__((visibility("hidden"))) FileManager* s_Instance;

    Manager* m_Owner;
    fnd::List<target::File> m_Files;
};

}  // namespace snd
