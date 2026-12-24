#include "snd/target_file.h"

#include <stdio.h>

#include "fs/file.h"
#include "fs/manager.h"
#include "snd/fnd/fast_alloc.h"
#include "snd/proxy.h"

namespace snd {

/** Gives the file back. */
TargetFile::~TargetFile() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

/** Starts to read the file from the sound directory. */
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

/** Whether the file has been read. */
bool TargetFile::IsLoaded() {
    return m_File->isFlag(fs::File::FLAG_READY);
}

/** The bytes of the file, null before Load. */
void* TargetFile::GetData() {
    return m_File != nullptr ? m_File->getData() : nullptr;
}

/** The size of the file, 0 before Load. */
u32 TargetFile::GetSize() {
    return m_File != nullptr ? static_cast<u32>(m_File->getSize()) : 0;
}

/** Has no work once a frame. */
void TargetFile::Update() {}

/** Has nothing to release. */
void TargetFile::Release() {}

}  // namespace snd
