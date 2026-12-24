// wld::res::ResElf, a data module.

#include <string.h>

#include "fs/elf_file.h"
#include "fs/manager.h"
#include "fs/memory.h"
#include "wld/res/res.h"

namespace wld {
namespace res {

ResElf::~ResElf() {
    ResElf::unload();
}

void ResElf::load(const char* path) {
    strcpy(m_Name, path);
    m_File = fs::g_Manager->open<fs::ElfFile>(path, &fs::g_Memory);
}

// FAKE: noinline: the game calls it, where the compiler would copy it into the callers.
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

bool ResElf::isLoaded() const {
    return m_File->isFlag(fs::File::FLAG_READY);
}

}  // namespace res
}  // namespace wld
