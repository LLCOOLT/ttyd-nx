#include "snd/target_file.h"

#include "fs/file.h"
#include "fs/manager.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/proxy.h"

namespace snd {

// 0x71003c0bcc
TargetFile::~TargetFile() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

// 0x71003c0c74
void TargetFile::Load() {
    char path[0x80];
    Sprintf(path, sizeof(path), "%s%s", g_Proxy->GetSoundDirectory(), m_Name);
    m_File = fs::g_Manager->open<fs::File>(path, &m_Memory);
}

// 0x71003c0ce4
void TargetFile::LoadNow() {
    char path[0x80];
    Sprintf(path, sizeof(path), "%s%s", g_Proxy->GetSoundDirectory(), m_Name);
    m_File = fs::g_Manager->openNow<fs::File>(path, &m_Memory);
}

// 0x71003c0d54
bool TargetFile::IsLoaded() { return m_File->isFlag(fs::File::FLAG_READY); }

// 0x71003c0d64
void* TargetFile::GetData() { return m_File != nullptr ? m_File->getData() : nullptr; }

// 0x71003c0d7c
size_t TargetFile::GetSize() { return m_File != nullptr ? static_cast<u32>(m_File->getSize()) : 0; }

// 0x71003c1160
void TargetFile::Update() {}

// 0x71003c1164
void TargetFile::Release() {}

}  // namespace snd
