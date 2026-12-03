// wld::res::ResFile (0x71003f98e4).

#include "wld/res/res_file.h"

#include <string.h>

#include "fs/manager.h"
#include "fs/memory.h"

namespace wld {
namespace res {

ResFile::~ResFile() { ResFile::unload(); }

// FAKE: noinline (docs/FAKES.md): main keeps it out of line despite tiny IR size.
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

bool ResFile::isLoaded() const { return m_File->isFlag(fs::File::FLAG_READY); }

}  // namespace res
}  // namespace wld
