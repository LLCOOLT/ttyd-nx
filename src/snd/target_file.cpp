#include "snd/target_file.h"

#include <stdio.h>

#include "fs/file.h"
#include "fs/manager.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/proxy.h"

namespace snd {

TargetFile::~TargetFile() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

void TargetFile::Load() {
    char path[0x80];
    sprintf(path, "%s%s", g_Proxy->GetSoundDirectory(), m_Name);
    m_File = fs::g_Manager->open<fs::File>(path, &m_Memory);
}

/** Reads the file at once. */
void TargetFile::LoadNow() {
    char path[0x80];
    sprintf(path, "%s%s", g_Proxy->GetSoundDirectory(), m_Name);
    m_File = fs::g_Manager->openNow<fs::File>(path, &m_Memory);
}

bool TargetFile::IsLoaded() { return m_File->isFlag(fs::File::FLAG_READY); }

void* TargetFile::GetData() { return m_File != nullptr ? m_File->getData() : nullptr; }

u32 TargetFile::GetSize() { return m_File != nullptr ? static_cast<u32>(m_File->getSize()) : 0; }

void TargetFile::Update() {}

void TargetFile::Release() {}

}  // namespace snd
