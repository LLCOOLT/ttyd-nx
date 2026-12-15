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
    return reinterpret_cast<u64>(GetSectionData(&m_Sections[symbol->shndx])) + symbol->value +
           addend;
}

void ElfLoader::Relocate(const ElfSection* rela, const ElfSection* target) {
    s32 count = GetEntryCount(rela);
    const ElfRela* entries = reinterpret_cast<const ElfRela*>(GetSectionData(rela));
    u8* data = const_cast<u8*>(GetSectionData(target));
    for (s32 i = 0; i < count; i++) {
        u64* slot = reinterpret_cast<u64*>(data + entries[i].offset);
        if (*slot == 0) {
            *slot = GetSymbolAddress(entries[i].GetSymbol(), entries[i].addend);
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
        m_Sections = reinterpret_cast<const ElfSection*>(m_Image + header->shoff);
        m_SectionNames = &m_Sections[header->shstrndx];
        const char* names = reinterpret_cast<const char*>(GetSectionData(m_SectionNames));
        for (u32 i = 0; i < header->shnum; i++) {
            const ElfSection* section = &m_Sections[i];
            const char* name = section->name != 0 ? names + section->name : "<null>";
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
    if (m_Symtab != nullptr) {
        m_Symbols = reinterpret_cast<const ElfSymbol*>(GetSectionData(m_Symtab));
        m_SymbolCount = GetEntryCount(m_Symtab);
        s32 end = 0;
        for (s32 i = 0; i < m_SymbolCount; i++) {
            if (m_Symbols[i].size != 0 && m_Symbols[i].IsGlobal()) {
                if (end == 0) {
                    m_FirstGlobal = i;
                }
                end = i + 1;
                m_GlobalEnd = end;
            }
        }
    }

    if (m_Rodata != nullptr && m_RelaRodata != nullptr) {
        Relocate(m_RelaRodata, m_Rodata);
    }
    if (m_Data != nullptr && m_RelaData != nullptr) {
        Relocate(m_RelaData, m_Data);
    }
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
