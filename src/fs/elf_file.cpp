// fs::Elf and fs::ElfFile: the game's data modules. They are ELF files whose tables are found by symbol name.

#include "fs/elf_file.h"

#include <string.h>

#include "fs/demangle.h"

namespace fs {

/**
 * The address of the global object named `name`. A name with "::" is compared with the demangled symbol
 * names.
 */
void* Elf::getSymbol(const char* name) const {
    const Elf64_Sym* found;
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
                        found = symbol;
                        goto match;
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
                uintptr_t addr = m_Base + symbol->st_value;
                return reinterpret_cast<void*>(addr + m_Sections[symbol->st_shndx].sh_offset);
            }
        }
    }
    return nullptr;

match:
    // Computed as a pointer, unlike the return in the loop above, which keeps the two returns apart.
    return reinterpret_cast<u8*>(m_Base + found->st_value) + m_Sections[found->st_shndx].sh_offset;
}

/** Applies the relocations of `relaSection` to `section` (the slots already filled are kept). */
static void Relocate(const Elf& elf, const Elf64_Shdr* section, const Elf64_Shdr* relaSection) {
    if (section == nullptr || relaSection == nullptr) {
        return;
    }
    s32 count = static_cast<s32>(relaSection->sh_size / relaSection->sh_entsize);
    const Elf64_Rela* rela = reinterpret_cast<const Elf64_Rela*>(elf.m_Base + relaSection->sh_offset);
    uintptr_t base = elf.m_Base + section->sh_offset;
    for (s32 i = 0; i < count; i++, rela++) {
        uintptr_t* slot = reinterpret_cast<uintptr_t*>(base + rela->r_offset);
        if (*slot != 0) {
            continue;
        }
        u64 index = ELF64_R_SYM(rela->r_info);
        uintptr_t value = 0;
        if (index != 0) {
            s64 addend = rela->r_addend;
            const Elf64_Sym& symbol = elf.m_Symbols[index];
            if (symbol.st_size == 0 && ELF64_ST_BIND(symbol.st_info) == STB_GLOBAL) {
                value = symbol.st_value != 0 ? symbol.st_value + addend : 0;
            } else {
                u64 symValue = symbol.st_value;
                uintptr_t imageBase = elf.m_Base;
                const Elf64_Shdr& target = elf.m_Sections[symbol.st_shndx];
                value = symValue + addend + imageBase + target.sh_offset;
            }
        }
        *slot = value;
    }
}

/** Finds the sections of `image` and applies the relocations of .rodata and .data. */
void Elf::load(u8* image) {
    m_Base = reinterpret_cast<uintptr_t>(image);
    m_Sections = nullptr;
    m_RelaRodataSection = nullptr;
    m_RodataSection = nullptr;
    m_RelaDataSection = nullptr;
    m_DataSection = nullptr;
    m_SymtabSection = nullptr;
    m_StrtabSection = nullptr;
    m_SectionNames = nullptr;
    const Elf64_Ehdr* header = reinterpret_cast<const Elf64_Ehdr*>(image);
    if (header->e_shoff == 0) {
        m_Symbols = nullptr;
        m_SymbolCount = 0;
        m_GlobalBegin = 0;
        m_GlobalEnd = 0;
        return;
    }

    m_Sections = reinterpret_cast<const Elf64_Shdr*>(m_Base + header->e_shoff);
    m_SectionNames = &m_Sections[header->e_shstrndx];
    const char* names = reinterpret_cast<const char*>(m_Base + m_SectionNames->sh_offset);
    const Elf64_Shdr* section = m_Sections;
    for (u32 i = header->e_shnum; i != 0; section++, i--) {
        const char* name = section->sh_name != 0 ? names + section->sh_name : "<null>";
        if (strcmp(name, ".rela.rodata") == 0) {
            m_RelaRodataSection = section;
        } else if (strcmp(name, ".rodata") == 0) {
            m_RodataSection = section;
        } else if (strcmp(name, ".rela.data") == 0) {
            m_RelaDataSection = section;
        } else if (strcmp(name, ".data") == 0) {
            m_DataSection = section;
        } else if (strcmp(name, ".symtab") == 0) {
            m_SymtabSection = section;
        } else if (strcmp(name, ".strtab") == 0) {
            m_StrtabSection = section;
        }
    }

    m_Symbols = nullptr;
    m_SymbolCount = 0;
    m_GlobalBegin = 0;
    m_GlobalEnd = 0;
    if (m_SymtabSection != nullptr) {
        m_Symbols = reinterpret_cast<const Elf64_Sym*>(m_Base + m_SymtabSection->sh_offset);
        s32 count = static_cast<s32>(m_SymtabSection->sh_size / m_SymtabSection->sh_entsize);
        m_SymbolCount = count;
        const Elf64_Sym* sym = m_Symbols;
        for (s32 i = 0; i < count; i++, sym++) {
            if (sym->st_size != 0 && ELF64_ST_BIND(sym->st_info) == STB_GLOBAL) {
                if (m_GlobalEnd == 0) {
                    m_GlobalBegin = i;
                }
                m_GlobalEnd = i + 1;
            }
        }
    }

    Relocate(*this, m_RodataSection, m_RelaRodataSection);
    Relocate(*this, m_DataSection, m_RelaDataSection);
}

/** Has nothing to free. */
ElfFile::~ElfFile() {}

/** Loads the file and prepares its image for the lookups (loading thread). */
void ElfFile::_loadingTask() {
    File::_loadingTask();
    if (m_Data) {
        load(m_Data.get());
    }
}

/** Nothing is left to do on the main thread: the file is ready. */
void ElfFile::_setupTask() {
    onFlag(FLAG_READY);
}

}  // namespace fs
