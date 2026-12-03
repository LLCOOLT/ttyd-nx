// wld::res::ResElf (0x71003f9f98).

#include <string.h>

#include "fs/elf_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

ResElf::~ResElf() { ResElf::unload(); }

void ResElf::load(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->open<fs::ElfFile>(path, &fs::g_Memory);
}

// FAKE: noinline (docs/FAKES.md): main calls it out of line from wld::fld::Manager::loadMapData.
__attribute__((noinline)) void ResElf::loadNow(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->openNow<fs::ElfFile>(path, &fs::g_Memory);
}

void ResElf::unload() {
    if (m_File != nullptr) {
        m_File->m_Manager->release(m_File);
        m_File = nullptr;
    }
}

bool ResElf::isLoaded() const { return m_File->isFlag(fs::File::FLAG_READY); }

}  // namespace res
}  // namespace wld
