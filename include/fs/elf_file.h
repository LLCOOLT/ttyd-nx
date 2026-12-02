#pragma once

// fs::Elf: a view of an ELF image in memory, used for the game's data modules (`.elf` files
// such as contents:/data/map/<area>/<map>.elf). It finds the sections it needs and looks up
// exported data by symbol name. fs::ElfFile is a file holding such an image.

#include <elf.h>
#include <stdint.h>
#include <string.h>

#include <string>
#include <string_view>
#include <unordered_map>

#include "fs/file.h"
#include "types.h"

namespace fs {

class Elf {
public:
    Elf() {
        m_GlobalEnd = 0;
        m_GlobalBegin = 0;
        m_SymbolCount = 0;
        m_Symbols = nullptr;
        m_SectionNames = nullptr;
        m_StrtabSection = nullptr;
        m_SymtabSection = nullptr;
        m_DataSection = nullptr;
        m_RelaDataSection = nullptr;
        m_RodataSection = nullptr;
        m_RelaRodataSection = nullptr;
        m_Sections = nullptr;
        m_Base = 0;
    }

    // Finds the sections of `image` and applies the relocations of .rodata and .data (0x7100301798).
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
    // The records of the table ElfFile::buildLookup indexed, by name.
    std::unordered_map<std::string_view, void*> m_Lookup;
};

class ElfFile : public File, public Elf {
public:
    ElfFile(Manager* manager, const char* name, nn::MemoryResource* memory) : File(manager, name, memory) {}
    ~ElfFile() override;  // 0x7100301ba0

    void _loadingTask() override;  // 0x7100301d40
    void _setupTask() override;    // 0x7100301d78

    // Indexes the records of the exported table `symbol` (T records, the name first, a null
    // name ending them) by name, and keeps the table's name (wld::Manager::loadData; instances
    // 0x71002f2b1c, 0x71002f2c64).
    template <class T>
    void buildLookup(const char* symbol) {
        m_Lookup.clear();
        for (T* record = static_cast<T*>(getSymbol(symbol)); record->id != nullptr; record++) {
            m_Lookup[std::string_view(record->id)] = record;
        }
        m_Name = symbol;
    }

    // The record `id` of the exported table `symbol`: from m_Lookup when it indexes it, else by
    // walking the table (the field's data lookups, wld::fld::item::GetData and the like).
    template <class T>
    const T* findRecord(const char* symbol, const char* id) {
        auto it = m_Lookup.find(std::string_view(id, strlen(id)));
        if (it != m_Lookup.end() && it->second != nullptr) {
            return static_cast<const T*>(it->second);
        }
        const T* record = static_cast<const T*>(getSymbol(symbol));
        if (record == nullptr) {
            return nullptr;
        }
        for (; record->id != nullptr; record++) {
            if (strcmp(record->id, id) == 0) {
                return record;
            }
        }
        return nullptr;
    }

    // The table m_Lookup indexes.
    std::string m_Name;
};

}  // namespace fs
