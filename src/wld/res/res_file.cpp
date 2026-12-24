// wld::res::ResFile, any file as its bytes.

#include "wld/res/res_file.h"

#include <string.h>

#include "fs/manager.h"
#include "fs/memory.h"

namespace wld {
namespace res {

ResFile::~ResFile() {
    ResFile::unload();
}

// FAKE: noinline: the game calls it, where the compiler would copy it into the callers.
__attribute__((noinline)) void ResFile::load(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->open<fs::File>(path, &fs::g_Memory);
}

void ResFile::loadNow(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->openNow<fs::File>(path, &fs::g_Memory);
}

void ResFile::unload() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

bool ResFile::isLoaded() const {
    return m_File->isFlag(fs::File::FLAG_READY);
}

}  // namespace res
}  // namespace wld
