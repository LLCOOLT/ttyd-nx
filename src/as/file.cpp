// as::File: a script's source file, loaded through the file manager.

#include "as/file.h"

#include "fs/file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "nn/os/os_Mutex.h"

namespace as {

/** A recursive mutex that nothing takes. */
nn::os::Mutex g_FileMutex(true);

/** Gives the file back to the file manager. */
File::~File() {
    fs::g_Manager->release(m_File);
    m_File = nullptr;
}

/** Starts loading the file m_Path on the loading thread; isReady tells when it is there. */
void File::loadAsync() {
    m_File = fs::g_Manager->open<fs::File>(m_Path, &fs::g_Memory);
}

/** Loads the file m_Path before it returns. */
void File::loadNow() {
    m_File = fs::g_Manager->openNow<fs::File>(m_Path, &fs::g_Memory);
}

/** Whether the data is loaded. */
bool File::isReady() {
    if (m_File != nullptr && m_File->getSize() != 0) {
        return m_File->isFlag(fs::File::FLAG_READY);
    }
    return false;
}

/** The file's data, or null if it is not loaded. */
const u8* File::getData() {
    if (m_File != nullptr && m_File->getSize() != 0) {
        return m_File->getData();
    }
    return nullptr;
}

/** The size of the data, 0 before it is loaded. */
s32 File::getSize() {
    if (m_File != nullptr) {
        return m_File->getSize();
    }
    return 0;
}

/** Does nothing. */
void File::update() {}

}  // namespace as
