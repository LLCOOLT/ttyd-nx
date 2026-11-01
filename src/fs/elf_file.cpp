#include "fs/elf_file.h"

#include <string.h>

#include "fs/demangle.h"

namespace fs {

void* Elf::getSymbol(const char* name) const {
    if (strstr(name, "::") != nullptr) {
        if (m_GlobalEnd != 0) {
            const char* strings = reinterpret_cast<const char*>(m_Base + m_StrtabSection->sh_offset);
            const Elf64_Sym* symbol = &m_Symbols[m_GlobalBegin];
            for (s32 i = m_GlobalBegin; i < m_GlobalEnd; i++, symbol++) {
                if (symbol->st_name != 0 && ELF64_ST_BIND(symbol->st_info) == STB_GLOBAL && symbol->st_size != 0) {
                    int status = 0;
                    char buffer[0x200];
                    size_t length = 0x200;
                    const char* demangled = abi::__cxa_demangle(strings + symbol->st_name, buffer, &length, &status);
                    if (status == 0 && strcmp(name, demangled) == 0) {
                        return reinterpret_cast<void*>(m_Base + symbol->st_value + m_Sections[symbol->st_shndx].sh_offset);
                    }
                }
            }
        }
    } else if (m_GlobalEnd != 0) {
        const char* strings = reinterpret_cast<const char*>(m_Base + m_StrtabSection->sh_offset);
        const Elf64_Sym* symbol = &m_Symbols[m_GlobalBegin];
        for (s32 i = m_GlobalBegin; i < m_GlobalEnd; i++, symbol++) {
            if (symbol->st_name != 0 && ELF64_ST_BIND(symbol->st_info) == STB_GLOBAL && symbol->st_size != 0 &&
                strcmp(name, strings + symbol->st_name) == 0) {
                return reinterpret_cast<void*>(m_Base + symbol->st_value + m_Sections[symbol->st_shndx].sh_offset);
            }
        }
    }
    return nullptr;
}

ElfFile::~ElfFile() {}

void ElfFile::_loadingTask() {
    File::_loadingTask();
    if (m_Data) {
        load(m_Data.get());
    }
}

void ElfFile::_setupTask() { onFlag(FLAG_READY); }

}  // namespace fs
