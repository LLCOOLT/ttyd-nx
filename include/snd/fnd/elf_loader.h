#pragma once

// snd::fnd::ElfLoader: reads the sound data file, a relocatable ELF object, in place. Load finds
// the sections by name, applies the relocations of .rodata and .data, and records the global
// symbols; FindSymbol looks a symbol up by name ("snd::data::s_slotDataList" through
// FindQualifiedSymbol, which compares demangled `_ZN...E` names) and caches what it found.
// snd::Memory makes one when it first looks up a table. The class name is invented.

#include <map>
#include <string>

#include "types.h"

namespace snd {
namespace fnd {

// The ELF64 records the loader reads.
struct ElfHeader {
    u8 ident[16];
    u16 type;
    u16 machine;
    u32 version;
    u64 entry;
    u64 phoff;
    u64 shoff;
    u32 flags;
    u16 ehsize;
    u16 phentsize;
    u16 phnum;
    u16 shentsize;
    u16 shnum;
    u16 shstrndx;
};

struct ElfSection {
    u32 name;
    u32 type;
    u64 flags;
    u64 addr;
    u64 offset;
    u64 size;
    u32 link;
    u32 info;
    u64 addralign;
    u64 entsize;
};

struct ElfSymbol {
    // The binding in the high nibble of `info`.
    static const u8 BIND_GLOBAL = 0x10;

    bool IsGlobal() const { return (info & 0xf0) == BIND_GLOBAL; }

    u32 name;
    u8 info;
    u8 other;
    u16 shndx;
    u64 value;
    u64 size;
};

struct ElfRela {
    u32 GetSymbol() const { return info >> 32; }

    u64 offset;
    u64 info;
    s64 addend;
};

class ElfLoader {
public:
    // (0x710005ee74)
    ElfLoader(const void* image, size_t size);

    // Reads the sections of `image` and relocates it (0x710005eea4).
    void Load(const void* image);
    // The address of the global symbol `name`, or null (0x710005f310), and the same for a
    // qualified C++ name (0x710005f68c).
    void* FindSymbol(const char* name);
    void* FindQualifiedSymbol(const char* name);

private:
    // The section's data in the image.
    // An integer sum: main adds the image to the offset (offset first) wherever it is inlined.
    const u8* GetSectionData(const ElfSection* section) const {
        return reinterpret_cast<const u8*>(section->offset + reinterpret_cast<u64>(m_Image));
    }
    // The number of entries of a table section.
    static s32 GetEntryCount(const ElfSection* section) {
        return section->size / section->entsize;  // main divides with no zero check
    }
    // Where a symbol points: past its section's start, or its own value for an undefined global.
    u64 GetSymbolAddress(u32 index, s64 addend) const;
    void Relocate(const ElfSection* target, const ElfSection* rela);

    const u8* m_Image;
    const ElfSection* m_Sections;
    const ElfSection* m_RelaRodata;
    const ElfSection* m_Rodata;
    const ElfSection* m_RelaData;
    const ElfSection* m_Data;
    const ElfSection* m_Symtab;
    const ElfSection* m_Strtab;
    const ElfSection* m_SectionNames;
    const ElfSymbol* m_Symbols;
    s32 m_SymbolCount;
    // The globals with a size lie in [m_FirstGlobal, m_GlobalEnd).
    s32 m_FirstGlobal;
    s32 m_GlobalEnd;
    // A map type of its own: main's sound file unit keeps a file-local copy of its __tree::destroy
    // (0x71003c1418, `this` dropped), apart from fs::ResFile's map<std::string, void*>.
    std::map<std::string, const void*> m_Cache;
};

}  // namespace fnd
}  // namespace snd
