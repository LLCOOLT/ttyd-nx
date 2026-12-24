#include "snd/file_manager.h"

#include <new>

#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/target/file.h"

namespace snd {

FileManager* FileManager::s_Instance;

/** Has nothing to free but what Finalize frees. */
FileManager::~FileManager() {
    Finalize();
}

/** Makes the file manager. */
FileManager* FileManager::Create(Manager* owner) {
    s_Instance = new (Alloc(sizeof(FileManager), ALLOC_ALIGNMENT)) FileManager(owner);
    return s_Instance;
}

/** Has nothing to set up. */
void FileManager::Initialize() {}

/** Does nothing. The library calls it once a frame and at the end. */
void FileManager::Finalize() {}

/** Opens the plain file `path`. `flags` are the read flags, the alignment of the data. */
Handle FileManager::OpenFile(const char* path, s32 flags) {
    target::File* file = g_Proxy->CreateFile(m_Owner, path, flags);
    m_Files.PushBack(file);
    return Handle(file);
}

/** Creates an ELF file object for `path`; the file is read when it is told to load. */
Handle FileManager::OpenElfFile(const char* path, s32 flags) {
    target::File* file = g_Proxy->CreateElfFile(m_Owner, path, flags);
    m_Files.PushBack(file);
    return Handle(file);
}

/** Closes the file behind a handle. */
void FileManager::CloseFile(Handle& handle) {
    target::File* file = static_cast<target::File*>(handle.GetPtr());
    if (file == nullptr) {
        return;
    }
    for (target::File* it = m_Files.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == file) {
            m_Files.Erase(file);
            g_Proxy->DestroyFile(file);
            return;
        }
    }
}

/** Closes a file and gives it back to the game. */
void FileManager::CloseFile(target::File* file) {
    if (file == nullptr) {
        return;
    }
    for (target::File* it = m_Files.Front(); it != nullptr; it = it->m_Node.next) {
        if (it == file) {
            m_Files.Erase(file);
            g_Proxy->DestroyFile(file);
            return;
        }
    }
}

}  // namespace snd
