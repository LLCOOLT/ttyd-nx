#pragma once

// gfx::ParamArchive: what a render object's exchangeParams (RenderObj slot 14) reads its
// parameters from or writes them to: a property set of an archive (fs::ArchiveProperties, keys
// below a directory prefix) or a table of values by hashed name. No RTTI names either class;
// the names are invented (NAME_PROVENANCE.md). The exchange functions (0x710032e96c-0x710032f05c)
// are not decompiled yet.

#include <string>

#include "fs/archive_property_file.h"
#include "gfx/render_obj.h"
#include "nn/util/util_Vector.h"
#include "types.h"

namespace gfx {

// Up to 320 values by the hash of their name, and the directory prefix of the names.
class ParamTable {
public:
    struct Entry {
        u32 m_Hash;
        f32 m_Value;
    };

    static const s32 ENTRY_COUNT = 320;

    Entry m_Entries[ENTRY_COUNT];  // 0x000
    u8 pad_a00[0xdc0 - 0xa00];
    size_t m_Count;                // 0xdc0
    u8 pad_dc8[0xe00 - 0xdc8];
    std::string m_Prefix;          // 0xe00
};

class ParamArchive {
public:
    // FAKE: the push and pop read m_Property afresh each time. With a plain load the optimiser
    // reuses the value one pop read in the next pop or push, where main loads it again.
    fs::ArchiveProperties::Property* loadProperty() const {
        return *const_cast<fs::ArchiveProperties::Property* const volatile*>(&m_Property);
    }

    // Enters directory `name` for the names that follow.
    void pushPrefix(const char* name) {
        fs::ArchiveProperties::Property* property = loadProperty();
        if (property != nullptr) {
            property->pushPrefix(name);
        } else if (m_Table != nullptr) {
            std::string& prefix = m_Table->m_Prefix;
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
        } else if (m_Table != nullptr) {
            std::string& prefix = m_Table->m_Prefix;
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
    void exchange(const char* name, nn::util::Vector4fType* value, nn::util::Vector4fType defaultValue);  // 0x710032f05c

    fs::ArchiveProperties::Property* m_Property;  // 0x00
    ParamTable* m_Table;                          // 0x08
    bool m_IsReading;                             // 0x10: the object's values are overwritten
};

}  // namespace gfx
