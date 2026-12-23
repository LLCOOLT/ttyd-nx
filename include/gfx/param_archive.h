#pragma once

// gfx::ParamArchive: what a render object's exchangeParams (RenderObj slot 14) reads its
// parameters from or writes them to: a property set of an archive (fs::ArchiveProperties, keys
// below a directory prefix) or a table of values by hashed name. No RTTI names either class;
// the names are invented (NAME_PROVENANCE.md).

#include <string>

#include "fs/archive_property_file.h"
#include "gfx/render_obj.h"
#include "nn/util/util_MathTypes.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

// Values by the hash of their name: up to 320 floats (bools and ints are stored as floats), 32
// 3-vectors and 8 4-vectors, and the directory prefix of the names.
class ParamTable {
public:
    struct Entry {
        u32 m_Hash;
        f32 m_Value;
    };
    struct Vector3Entry {
        u32 m_Hash;
        nn::util::Float3 m_Value;
    };
    struct Vector4Entry {
        u32 m_Hash;
        nn::util::Float4 m_Value;
    };

    static const s32 ENTRY_COUNT = 320;
    static const s32 VECTOR3_ENTRY_COUNT = 32;
    static const s32 VECTOR4_ENTRY_COUNT = 8;
    static const s32 STRING_ENTRY_COUNT = 8;

    // A text of up to 31 characters by the hash of its name.
    struct StringEntry {
        u32 m_Hash;
        char m_Value[0x20];
    };

    // The CRC-32 of the prefix followed by `name` (0x7100967788).
    u32 getHash(const char* name) const;
    // The 3-vector entry of `hash`, or null (0x7100967508).
    Vector3Entry* findVector3(u32 hash);
    // Sets the text of `name` to `value`, adding an entry while there is room (0x71009678ec).
    // The callers pass the size of their buffer, which the copy does not use.
    void setString(const char* name, const char* value, size_t size);

    Entry* find(u32 hash) {
        for (s32 i = 0; i < ENTRY_COUNT; i++) {
            if (m_Entries[i].m_Hash == hash) {
                return &m_Entries[i];
            }
        }
        return nullptr;
    }
    StringEntry* findString(u32 hash) {
        for (s32 i = 0; i < STRING_ENTRY_COUNT; i++) {
            if (m_StringEntries[i].m_Hash == hash) {
                return &m_StringEntries[i];
            }
        }
        return nullptr;
    }
    Vector4Entry* findVector4(u32 hash) {
        for (s32 i = 0; i < VECTOR4_ENTRY_COUNT; i++) {
            if (m_Vector4Entries[i].m_Hash == hash) {
                return &m_Vector4Entries[i];
            }
        }
        return nullptr;
    }

    Entry m_Entries[ENTRY_COUNT];                       // 0x000
    Vector3Entry m_Vector3Entries[VECTOR3_ENTRY_COUNT];  // 0xa00
    Vector4Entry m_Vector4Entries[VECTOR4_ENTRY_COUNT];  // 0xc00
    StringEntry m_StringEntries[STRING_ENTRY_COUNT];    // 0xca0
    size_t m_Count;                                     // 0xdc0
    size_t m_Vector3Count;                              // 0xdc8
    size_t m_Vector4Count;                              // 0xdd0
    size_t m_StringCount;                               // 0xdd8
    u8 pad_de0[0xe00 - 0xde0];
    std::string m_Prefix;                               // 0xe00
};
static_assert(offsetof(ParamTable, m_Prefix) == 0xe00, "ParamTable layout");

class ParamArchive {
public:
    // FAKE: the push and pop read m_Property afresh each time. With a plain load the optimiser
    // reuses the value one pop read in the next pop or push, where main loads it again.
    fs::ArchiveProperties::Property* loadProperty() const {
        return *const_cast<fs::ArchiveProperties::Property* const volatile*>(&m_Property);
    }
    ParamTable* loadTable() const {
        return *const_cast<ParamTable* const volatile*>(&m_Table);
    }

    // Enters directory `name` for the names that follow.
    void pushPrefix(const char* name) {
        fs::ArchiveProperties::Property* property = loadProperty();
        if (property != nullptr) {
            property->pushPrefix(name);
        } else if (ParamTable* table = loadTable()) {
            std::string& prefix = table->m_Prefix;
            prefix.append(name);
            prefix.append("/");
        }
    }

    // The same, for the numbered directories of a list ("eventData0").
    // FAKE: a second copy of pushPrefix that reads m_Property plainly. The volatile load of the
    // other is scheduled after the name's c_str() in DarknessFilter::exchangeParams, where main
    // loads the property first.
    void pushItemPrefix(const char* name) {
        fs::ArchiveProperties::Property* property = m_Property;
        if (property != nullptr) {
            property->pushPrefix(name);
        } else if (ParamTable* table = loadTable()) {
            std::string& prefix = table->m_Prefix;
            prefix.append(name);
            prefix.append("/");
        }
    }

    // Leaves the directory entered last.
    void popPrefix() {
        fs::ArchiveProperties::Property* property = loadProperty();
        if (property != nullptr) {
            std::string& prefix = property->m_Prefix;
            size_t pos = prefix.find_last_of("/", prefix.size() - 2);
            if (pos != std::string::npos) {
                prefix.erase(pos + 1);
            }
        } else if (ParamTable* table = loadTable()) {
            std::string& prefix = table->m_Prefix;
            size_t pos = prefix.find_last_of("/", prefix.size() - 2);
            if (pos != std::string::npos) {
                prefix.erase(pos + 1);
            }
        }
    }

    // Reads `*value` (keeping it when the name is missing) or writes it; `defaultValue` is what a
    // table write stores.
    void exchange(const char* name, f32* value, f32 defaultValue);                  // 0x710032e96c
    void exchange(const char* name, nn::util::Vector3fType* value, nn::util::Vector3fType defaultValue);  // 0x710032eb34
    void exchange(const char* name, bool* value, bool defaultValue);                // 0x710032ecec
    void exchange(const char* name, s32* value, s32 defaultValue);                  // 0x710032eeb8
    inline void exchange(const char* name, u32* value, u32 defaultValue);
    void exchange(const char* name, nn::util::Vector4fType* value, nn::util::Vector4fType defaultValue);  // 0x710032f05c

    // Reads `*value` from the text of `entry` (keeping `defaultValue` without one) or writes it
    // there. Only inlined copies exist.
    void exchangeText(fs::ArchiveProperties::Value* entry, f32* value, f32 defaultValue);
    void exchangeText(fs::ArchiveProperties::Value* entry, nn::util::Vector3fType* value,
                      nn::util::Vector3fType defaultValue);
    void exchangeText(fs::ArchiveProperties::Value* entry, bool* value, bool defaultValue);
    void exchangeText(fs::ArchiveProperties::Value* entry, s32* value, s32 defaultValue);
    inline void exchangeText(fs::ArchiveProperties::Value* entry, u32* value, u32 defaultValue);
    void exchangeText(fs::ArchiveProperties::Value* entry, nn::util::Vector4fType* value,
                      nn::util::Vector4fType defaultValue);

    fs::ArchiveProperties::Property* m_Property;  // 0x00
    ParamTable* m_Table;                          // 0x08
    bool m_IsReading;                             // 0x10: the object's values are overwritten
};
static_assert(sizeof(ParamArchive) == 0x18, "ParamArchive layout");
static_assert(offsetof(ParamArchive, m_IsReading) == 0x10, "ParamArchive layout");

// An archive over one set of the start-up data (TileBasedObj's dark flame, the renderer's
// optimization set), filled in by a look-up after it is made. Its push and pop read the
// property plainly (main reuses the property a pop read in the next push and skips a known-null
// table's push), the table as ParamArchive does.
class StartupParamArchive : public ParamArchive {
public:
    void pushPrefix(const char* name) {
        fs::ArchiveProperties::Property* property = m_Property;
        if (property != nullptr) {
            property->pushPrefix(name);
        } else if (ParamTable* table = loadTable()) {
            std::string& prefix = table->m_Prefix;
            prefix.append(name);
            prefix.append("/");
        }
    }

    void popPrefix() {
        fs::ArchiveProperties::Property* property = m_Property;
        if (property != nullptr) {
            std::string& prefix = property->m_Prefix;
            size_t pos = prefix.find_last_of("/", prefix.size() - 2);
            if (pos != std::string::npos) {
                prefix.erase(pos + 1);
            }
        } else if (ParamTable* table = loadTable()) {
            std::string& prefix = table->m_Prefix;
            size_t pos = prefix.find_last_of("/", prefix.size() - 2);
            if (pos != std::string::npos) {
                prefix.erase(pos + 1);
            }
        }
    }
};

inline void ParamArchive::exchangeText(fs::ArchiveProperties::Value* entry, u32* value, u32 defaultValue) {
    if (m_IsReading) {
        const char* text = entry->m_Text.get();
        if (text == nullptr) {
            *value = defaultValue;
        } else {
            sscanf(text, "%u", value);
        }
    } else {
        entry->set("%u", *value);
    }
}

inline void ParamArchive::exchange(const char* name, u32* value, u32 defaultValue) {
    fs::ArchiveProperties::Property* property = m_Property;
    if (property != nullptr) {
        if (m_IsReading) {
            fs::ArchiveProperties::Value* entry = property->get(name, true, true);
            if (entry != nullptr) {
                exchangeText(entry, value, defaultValue);
            } else {
                *value = defaultValue;
            }
        } else {
            exchangeText(property->get(name, true, false), value, defaultValue);
        }
        return;
    }
    ParamTable* table = m_Table;
    if (table == nullptr) {
        return;
    }
    if (m_IsReading) {
        ParamTable::Entry* tableEntry = table->find(table->getHash(name));
        *value = tableEntry != nullptr ? static_cast<u32>(tableEntry->m_Value) : defaultValue;
    } else {
        f32 written = static_cast<f32>(*value);
        u32 hash = table->getHash(name);
        ParamTable::Entry* tableEntry = table->find(hash);
        if (tableEntry != nullptr) {
            tableEntry->m_Value = written;
        } else if (table->m_Count < ParamTable::ENTRY_COUNT) {
            table->m_Entries[table->m_Count].m_Hash = hash;
            table->m_Entries[table->m_Count].m_Value = written;
            table->m_Count++;
        }
    }
}

}  // namespace gfx
