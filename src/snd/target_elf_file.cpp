#include "snd/target_file.h"

#include <cstdio>

#include "fs/file.h"
#include "fs/manager.h"
#include "snd/fnd/elf_loader.h"
#include "snd/proxy.h"

namespace snd {

TargetElfFile::~TargetElfFile() {
    if (fnd::ElfLoader* loader = m_Loader) {
        loader->~ElfLoader();
        Free(loader);
    }
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

void TargetElfFile::Load() {
    char path[0x80];
    sprintf(path, "%s%s", g_Proxy->GetSoundDirectory(), m_Name);
    m_File = fs::g_Manager->open<fs::File>(path, &m_Memory);
}

/** Reads the file at once. */
void TargetElfFile::LoadNow() {
    char path[0x80];
    sprintf(path, "%s%s", g_Proxy->GetSoundDirectory(), m_Name);
    m_File = fs::g_Manager->openNow<fs::File>(path, &m_Memory);
}

bool TargetElfFile::IsLoaded() { return m_File->isFlag(fs::File::FLAG_READY); }

void* TargetElfFile::GetData() { return m_File != nullptr ? m_File->getData() : nullptr; }

u32 TargetElfFile::GetSize() { return m_File != nullptr ? static_cast<u32>(m_File->getSize()) : 0; }

/**
 * The symbol `name`, and the qualified C++ name `name`, of the module; the module is relocated
 * on the first lookup.
 */
void* TargetElfFile::FindSymbol(const char* name) {
    if (m_Loader == nullptr) {
        void* data = GetData();
        u32 size = GetSize();
        m_Loader = new (Alloc(sizeof(fnd::ElfLoader), 0x20)) fnd::ElfLoader(data, size);
    }
    return m_Loader->FindSymbol(name);
}

/** The address of the function or variable `name`, with its namespaces, null if there is none. */
void* TargetElfFile::FindFunction(const char* name) {
    if (m_Loader == nullptr) {
        void* data = GetData();
        u32 size = GetSize();
        m_Loader = new (Alloc(sizeof(fnd::ElfLoader), 0x20)) fnd::ElfLoader(data, size);
    }
    return m_Loader->FindQualifiedSymbol(name);
}

void TargetElfFile::Update() {}

void TargetElfFile::Release() {}

}  // namespace snd
