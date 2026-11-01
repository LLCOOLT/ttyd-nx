#pragma once

// fs::Elf: a view of an ELF image in memory, used for the game's data modules (`.elf` files
// such as contents:/data/map/<area>/<map>.elf). It finds the sections it needs and looks up
// exported data by symbol name. fs::ElfFile is a file holding such an image.

#include <elf.h>
#include <stdint.h>

#include <string>
#include <unordered_map>

#include "fs/file.h"
#include "types.h"

namespace fs {

class Elf {
public:
    // Finds the sections of `image` (0x7100301798). Not decompiled yet.
    void load(u8* image);
    // The address of the global object named `name` (0x7100301db0). A name with "::" is
    // compared with the demangled symbol names.
    void* getSymbol(const char* name) const;

    // The address of the image; the section offsets are relative to it.
    uintptr_t m_Base;
    const Elf64_Shdr* m_Sections;
    const Elf64_Shdr* m_RelaRodataSection;
    const Elf64_Shdr* m_RodataSection;
    const Elf64_Shdr* m_RelaDataSection;
    const Elf64_Shdr* m_DataSection;
    const Elf64_Shdr* m_SymtabSection;
    const Elf64_Shdr* m_StrtabSection;
    const Elf64_Shdr* m_SectionNames;
    const Elf64_Sym* m_Symbols;
    s32 m_SymbolCount;
    // The global symbols are m_Symbols[m_GlobalBegin] up to m_GlobalEnd (exclusive).
    s32 m_GlobalBegin;
    s32 m_GlobalEnd;
    // Filled and read elsewhere; only the destructor is seen here.
    std::unordered_map<u64, void*> m_Lookup;
};

class ElfFile : public File, public Elf {
public:
    ElfFile(Manager* manager, const char* name, nn::MemoryResource* memory) : File(manager, name, memory) {}
    ~ElfFile() override;  // 0x7100301ba0

    void _loadingTask() override;  // 0x7100301d40
    void _setupTask() override;    // 0x7100301d78

    std::string m_Name;
};

}  // namespace fs
