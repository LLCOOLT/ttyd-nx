#include "as/file.h"

#include "fs/file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "nn/os/os_Mutex.h"

namespace as {

// A recursive mutex the unit builds at start-up (0x7102525198); nothing in this unit takes it.
// Its static initialiser is 0x71003bcfc0, its destructor's copy 0x71003bcfb8.
nn::os::Mutex g_FileMutex(true);

// 0x71003bce40
File::~File() {
    fs::g_Manager->release(m_File);
    m_File = nullptr;
}

// 0x71003bcee0
void File::load() { m_File = fs::g_Manager->open<fs::File>(m_Path, &fs::g_Memory); }

// 0x71003bcf1c
void File::loadAsync() { m_File = fs::g_Manager->openNow<fs::File>(m_Path, &fs::g_Memory); }

// 0x71003bcf58
bool File::isReady() {
    if (m_File != nullptr && m_File->getSize() != 0) {
        return m_File->isFlag(fs::File::FLAG_READY);
    }
    return false;
}

// 0x71003bcf7c
const u8* File::getData() {
    if (m_File != nullptr && m_File->getSize() != 0) {
        return m_File->getData();
    }
    return nullptr;
}

// 0x71003bcf9c
s32 File::getSize() {
    if (m_File != nullptr) {
        return m_File->getSize();
    }
    return 0;
}

// 0x71003bcfb4
void File::update() {}

}  // namespace as
