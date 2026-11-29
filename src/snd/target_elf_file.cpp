#include "snd/target_file.h"

#include "fs/file.h"
#include "fs/manager.h"
#include "snd/fnd/elf_loader.h"
#include "snd/proxy.h"

namespace snd {

// 0x71003c0d94
TargetElfFile::~TargetElfFile() {
    if (m_Loader != nullptr) {
        m_Loader->~ElfLoader();
        Free(m_Loader);
    }
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

// 0x71003c0e94
void TargetElfFile::Load() {
    char path[0x80];
    Sprintf(path, sizeof(path), "%s%s", g_Proxy->GetSoundDirectory(), m_Name);
    m_File = fs::g_Manager->open<fs::File>(path, &m_Memory);
}

// 0x71003c0f04
void TargetElfFile::LoadNow() {
    char path[0x80];
    Sprintf(path, sizeof(path), "%s%s", g_Proxy->GetSoundDirectory(), m_Name);
    m_File = fs::g_Manager->openNow<fs::File>(path, &m_Memory);
}

// 0x71003c0f74
bool TargetElfFile::IsLoaded() { return m_File->isFlag(fs::File::FLAG_READY); }

// 0x71003c0f84
void* TargetElfFile::GetData() { return m_File != nullptr ? m_File->getData() : nullptr; }

// 0x71003c0f9c
size_t TargetElfFile::GetSize() { return m_File != nullptr ? static_cast<u32>(m_File->getSize()) : 0; }

// 0x71003c0fb4
void* TargetElfFile::FindSymbol(const char* name) {
    if (m_Loader == nullptr) {
        void* data = GetData();
        size_t size = GetSize();
        m_Loader = new (Alloc(sizeof(fnd::ElfLoader), 0x20)) fnd::ElfLoader(data, size);
    }
    return m_Loader->FindSymbol(name);
}

// 0x71003c104c
void* TargetElfFile::FindFunction(const char* name) {
    if (m_Loader == nullptr) {
        void* data = GetData();
        size_t size = GetSize();
        m_Loader = new (Alloc(sizeof(fnd::ElfLoader), 0x20)) fnd::ElfLoader(data, size);
    }
    return m_Loader->FindQualifiedSymbol(name);
}

// 0x71003c1200
void TargetElfFile::Update() {}

// 0x71003c1204
void TargetElfFile::Release() {}

}  // namespace snd
