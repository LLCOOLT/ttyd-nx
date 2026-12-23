#include "snd/voice.h"

#include <string.h>

#include "snd/fnd/elf_loader.h"

namespace snd {

// 0x710005ed18: the deleting destructor of VoiceBase (a trap: VoiceBase is never deleted itself).

// 0x710005eca0: VoiceBase's destructor, inline in snd/voice.h (Voice's destructor inlines it).

// 0x710005ed1c: VoiceBase::GetRuntimeTypeInfo, from SND_RUNTIME_TYPEINFO_ROOT in snd/voice.h.

namespace fnd {

// 0x710005ee74
ElfLoader::ElfLoader(const void* image, size_t size)
    : m_Image(nullptr), m_Sections(nullptr), m_RelaRodata(nullptr), m_Rodata(nullptr),
      m_RelaData(nullptr), m_Data(nullptr), m_Symtab(nullptr), m_Strtab(nullptr),
      m_SectionNames(nullptr), m_Symbols(nullptr), m_SymbolCount(0), m_FirstGlobal(0),
      m_GlobalEnd(0) {
    Load(image);
}

u64 ElfLoader::GetSymbolAddress(u32 index, s64 addend) const {
    if (index == 0) {
        return 0;
    }
    const ElfSymbol* symbol = &m_Symbols[index];
    if (symbol->size == 0 && symbol->IsGlobal()) {
        return symbol->value != 0 ? symbol->value + addend : 0;
    }
    // Main reads the value, then the image and the section table, before it sums the address.
    u64 value = symbol->value;
    const u8* image = m_Image;
    const ElfSection* sections = m_Sections;
    return value + addend + reinterpret_cast<u64>(image) + sections[symbol->shndx].offset;
}

// Fills in the addresses of a module's section from its relocation table. Places that already hold a value are left
// alone.
void ElfLoader::Relocate(const ElfSection* target, const ElfSection* rela) {
    // Main loads the target section before the relocations, as fs::ElfFile's Relocate takes them.
    if (target == nullptr || rela == nullptr) {
        return;
    }
    s32 count = GetEntryCount(rela);
    const ElfRela* entries = reinterpret_cast<const ElfRela*>(GetSectionData(rela));
    u8* data = const_cast<u8*>(GetSectionData(target));
    const ElfRela* entry = entries;
    for (s32 i = 0; i < count; i++, entry++) {
        u64* slot = reinterpret_cast<u64*>(entry->offset + reinterpret_cast<u64>(data));
        if (*slot == 0) {
            *slot = GetSymbolAddress(entry->GetSymbol(), entry->addend);
        }
    }
}

// 0x710005eea4
void ElfLoader::Load(const void* image) {
    m_Image = static_cast<const u8*>(image);
    m_Sections = nullptr;
    m_RelaRodata = nullptr;
    m_Rodata = nullptr;
    m_RelaData = nullptr;
    m_Data = nullptr;
    m_Symtab = nullptr;
    m_Strtab = nullptr;
    m_SectionNames = nullptr;

    const ElfHeader* header = static_cast<const ElfHeader*>(image);
    if (header->shoff != 0) {
        m_Sections = reinterpret_cast<const ElfSection*>(header->shoff + reinterpret_cast<u64>(m_Image));
        m_SectionNames = &m_Sections[header->shstrndx];
        // An integer sum, as in FindSymbol: main adds the name offset to (offset + image).
        u64 names = m_SectionNames->offset + reinterpret_cast<u64>(m_Image);
        u32 count = header->shnum;
        const ElfSection* section = m_Sections;
        for (u32 i = count; i != 0; section++, i--) {
            const char* name = section->name != 0 ? reinterpret_cast<const char*>(names + section->name) : "<null>";
            if (strcmp(name, ".rela.rodata") == 0) {
                m_RelaRodata = section;
            } else if (strcmp(name, ".rodata") == 0) {
                m_Rodata = section;
            } else if (strcmp(name, ".rela.data") == 0) {
                m_RelaData = section;
            } else if (strcmp(name, ".data") == 0) {
                m_Data = section;
            } else if (strcmp(name, ".symtab") == 0) {
                m_Symtab = section;
            } else if (strcmp(name, ".strtab") == 0) {
                m_Strtab = section;
            }
        }
    }

    m_Symbols = nullptr;
    m_GlobalEnd = 0;
    m_SymbolCount = 0;
    m_FirstGlobal = 0;
    if (m_Symtab != nullptr) {
        m_Symbols = reinterpret_cast<const ElfSymbol*>(GetSectionData(m_Symtab));
        m_SymbolCount = GetEntryCount(m_Symtab);
        // The index is declared before the end: main sets up the loop's index first.
        s32 i = 0;
        s32 end = 0;
        const ElfSymbol* symbol = m_Symbols;
        for (; i < m_SymbolCount; i++, symbol++) {
            if (symbol->size != 0 && symbol->IsGlobal()) {
                if (end == 0) {
                    m_FirstGlobal = i;
                }
                end = i + 1;
                m_GlobalEnd = end;
            }
        }
    }

    Relocate(m_Rodata, m_RelaRodata);
    Relocate(m_Data, m_RelaData);
}

// 0x710005f310
void* ElfLoader::FindSymbol(const char* name) {
    std::map<std::string, const void*>::iterator it = m_Cache.find(name);
    if (it != m_Cache.end()) {
        return const_cast<void*>(it->second);
    }
    if (m_GlobalEnd == 0) {
        return nullptr;
    }
    // Integer sums keep main's operand order (pointer arithmetic would merge into image + (offset + x)).
    u64 strings = m_Strtab->offset + reinterpret_cast<u64>(m_Image);
    const ElfSymbol* symbol = &m_Symbols[m_FirstGlobal];
    for (s32 i = m_FirstGlobal; i < m_GlobalEnd; i++, symbol++) {
        if (symbol->name != 0 && symbol->IsGlobal() && symbol->size != 0 &&
            strcmp(name, reinterpret_cast<const char*>(strings + symbol->name)) == 0) {
            void* address = reinterpret_cast<void*>(symbol->value + reinterpret_cast<u64>(m_Image) +
                                                    m_Sections[symbol->shndx].offset);
            m_Cache[name] = address;
            return address;
        }
    }
    m_Cache[name] = nullptr;
    return nullptr;
}

// 0x710005f68c
void* ElfLoader::FindQualifiedSymbol(const char* name) {
    std::map<std::string, const void*>::iterator it = m_Cache.find(name);
    if (it != m_Cache.end()) {
        return const_cast<void*>(it->second);
    }
    if (strstr(name, "::") == nullptr) {
        return FindSymbol(name);
    }
    if (m_GlobalEnd == 0) {
        return nullptr;
    }
    u64 strings = m_Strtab->offset + reinterpret_cast<u64>(m_Image);
    const ElfSymbol* symbol = &m_Symbols[m_FirstGlobal];
    for (s32 i = m_FirstGlobal; i < m_GlobalEnd; i++, symbol++) {
        if (symbol->name == 0 || !symbol->IsGlobal() || symbol->size == 0) {
            continue;
        }
        // Spells a nested name "_ZN3snd4data14s_slotDataListE" as "snd::data::s_slotDataList".
        std::string demangled;
        const char* mangled = reinterpret_cast<const char*>(strings + symbol->name);
        if (mangled[0] == '_' && mangled[1] == 'Z' && mangled[2] == 'N') {
            s32 pos = 3;
            while (mangled[pos] != 'E') {
                s32 length = 0;
                do {
                    length = length * 10 + (static_cast<u8>(mangled[pos]) - '0');
                    pos++;
                } while (mangled[pos] >= '0' && mangled[pos] <= '9');
                demangled.append(mangled + pos, length);
                pos += length;
                if (mangled[pos] == 'E') {
                    break;
                }
                demangled.append("::");
            }
        }
        if (demangled.compare(name) == 0) {
            void* address = reinterpret_cast<void*>(symbol->value + reinterpret_cast<u64>(m_Image) +
                                                    m_Sections[symbol->shndx].offset);
            m_Cache[name] = address;
            return address;
        }
    }
    m_Cache[name] = nullptr;
    return nullptr;
}

}  // namespace fnd
}  // namespace snd
