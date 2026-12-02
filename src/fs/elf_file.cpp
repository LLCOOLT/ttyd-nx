#include "fs/elf_file.h"

#include <string.h>

#include "fs/demangle.h"

namespace fs {

// 0x7100301db0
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
                uintptr_t addr = m_Base + symbol->st_value;
                return reinterpret_cast<void*>(addr + m_Sections[symbol->st_shndx].sh_offset);
            }
        }
    }
    return nullptr;
}

// The address a relocation stores: an undefined global (no size) is absolute, any other symbol
// is relative to the start of its section in the image.
static uintptr_t RelocationValue(const Elf& elf, const Elf64_Rela& rela) {
    u32 index = ELF64_R_SYM(rela.r_info);
    if (index == 0) {
        return 0;
    }
    const Elf64_Sym& symbol = elf.m_Symbols[index];
    if (symbol.st_size == 0 && ELF64_ST_BIND(symbol.st_info) == STB_GLOBAL) {
        return symbol.st_value != 0 ? symbol.st_value + rela.r_addend : 0;
    }
    return symbol.st_value + rela.r_addend + elf.m_Base + elf.m_Sections[symbol.st_shndx].sh_offset;
}

// Applies the relocations of `relaSection` to `section` (the slots already filled are kept).
static void Relocate(const Elf& elf, const Elf64_Shdr* section, const Elf64_Shdr* relaSection, uintptr_t image) {
    s32 count = 0;
    if (relaSection->sh_entsize != 0) {
        count = static_cast<s32>(relaSection->sh_size / relaSection->sh_entsize);
    }
    const Elf64_Rela* relas = reinterpret_cast<const Elf64_Rela*>(image + relaSection->sh_offset);
    for (s32 i = 0; i < count; i++) {
        uintptr_t* slot = reinterpret_cast<uintptr_t*>(image + section->sh_offset + relas[i].r_offset);
        if (*slot == 0) {
            *slot = RelocationValue(elf, relas[i]);
        }
    }
}

// 0x7100301798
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
        m_GlobalEnd = 0;
        m_Symbols = nullptr;
        m_SymbolCount = 0;
        return;
    }

    m_Sections = reinterpret_cast<const Elf64_Shdr*>(image + header->e_shoff);
    m_SectionNames = &m_Sections[header->e_shstrndx];
    const Elf64_Shdr* relaRodata = nullptr;
    const Elf64_Shdr* rodata = nullptr;
    const Elf64_Shdr* relaData = nullptr;
    const Elf64_Shdr* data = nullptr;
    const Elf64_Shdr* symtab = nullptr;
    const char* names = reinterpret_cast<const char*>(image + m_SectionNames->sh_offset);
    const Elf64_Shdr* section = m_Sections;
    for (u32 i = header->e_shnum; i != 0; i--, section++) {
        const char* name = section->sh_name != 0 ? names + section->sh_name : "<null>";
        if (strcmp(name, ".rela.rodata") == 0) {
            m_RelaRodataSection = relaRodata = section;
        } else if (strcmp(name, ".rodata") == 0) {
            m_RodataSection = rodata = section;
        } else if (strcmp(name, ".rela.data") == 0) {
            m_RelaDataSection = relaData = section;
        } else if (strcmp(name, ".data") == 0) {
            m_DataSection = data = section;
        } else if (strcmp(name, ".symtab") == 0) {
            m_SymtabSection = symtab = section;
        } else if (strcmp(name, ".strtab") == 0) {
            m_StrtabSection = section;
        }
    }

    m_Symbols = nullptr;
    m_GlobalEnd = 0;
    m_SymbolCount = 0;
    if (symtab != nullptr) {
        m_Symbols = reinterpret_cast<const Elf64_Sym*>(image + symtab->sh_offset);
        s32 count = 0;
        if (symtab->sh_entsize != 0) {
            count = static_cast<s32>(symtab->sh_size / symtab->sh_entsize);
        }
        m_SymbolCount = count;
        s32 globals = 0;
        for (s32 i = 0; i < count; i++) {
            if (m_Symbols[i].st_size != 0 && ELF64_ST_BIND(m_Symbols[i].st_info) == STB_GLOBAL) {
                if (globals == 0) {
                    m_GlobalBegin = i;
                }
                globals = i + 1;
                m_GlobalEnd = globals;
            }
        }
    }

    if (rodata != nullptr && relaRodata != nullptr) {
        Relocate(*this, rodata, relaRodata, m_Base);
    }
    if (data != nullptr && relaData != nullptr) {
        Relocate(*this, data, relaData, m_Base);
    }
}

// 0x7100301ba0
ElfFile::~ElfFile() {}

void ElfFile::_loadingTask() {
    File::_loadingTask();
    if (m_Data) {
        load(m_Data.get());
    }
}

void ElfFile::_setupTask() { onFlag(FLAG_READY); }

}  // namespace fs
