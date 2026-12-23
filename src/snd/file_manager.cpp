#include "snd/file_manager.h"

#include <new>

#include "snd/name.h"
#include "snd/proxy.h"
#include "snd/target/file.h"

namespace snd {

FileManager* FileManager::s_Instance;

// 0x710002b298
FileManager::~FileManager() {
    Finalize();
}

// 0x710002b2b0
FileManager* FileManager::Create(Manager* owner) {
    s_Instance = new (Alloc(sizeof(FileManager), ALLOC_ALIGNMENT)) FileManager(owner);
    return s_Instance;
}

// 0x710002b320
void FileManager::Initialize() {}

// 0x710002b324
void FileManager::Finalize() {}

// 0x710002b328
Handle FileManager::OpenFile(const char* path, s32 flags) {
    target::File* file = g_Proxy->CreateFile(m_Owner, path, flags);
    m_Files.PushBack(file);
    return Handle(file);
}

// Creates an ELF file object for `path`; the file is read when it is told to load.
// 0x710002b3f0
Handle FileManager::OpenElfFile(const char* path, s32 flags) {
    target::File* file = g_Proxy->CreateElfFile(m_Owner, path, flags);
    m_Files.PushBack(file);
    return Handle(file);
}

// 0x710002b4b8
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

// 0x710002b578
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
