#pragma once

// fs::ArchiveProperties: the property sets of an archive, read from a text file. The file starts
// with a hexadecimal count, then one "%x:%x" line (id and length) per set, then the sets: lines of
// "key:value". A set stores its values by name, or by the CRC-32 of the name when its keys are
// hashed. fs::ArchivePropertyFile is the file that fills one.

#include <stddef.h>
#include <string.h>

#include <map>
#include <memory>
#include <string>
#include <unordered_map>

#include "fs/file.h"
#include "types.h"

namespace fs {

class ArchiveProperties {
public:
    struct Value {
        ~Value() { m_Text.reset(); }

        // Formats the text (0x7100234140).
        void set(const char* format, ...);
        void setText(const char* text) {
            size_t length = strlen(text);
            m_Text.reset(new char[length + 1]());
            strcpy(m_Text.get(), text);
        }

        std::string m_Name;
        std::unique_ptr<char[]> m_Text;
    };

    class Property;

    inline ~ArchiveProperties();

    std::map<u32, std::unique_ptr<Property> > m_Properties;
};

}  // namespace fs

#if MATCHING && !defined(FS_ARCHIVE_PROPERTY_CPP)
namespace std {
inline namespace __1 {
template <>
struct pair<const basic_string<char, char_traits<char>, allocator<char> >,
            unique_ptr<fs::ArchiveProperties::Value, default_delete<fs::ArchiveProperties::Value> > > {
    typedef const basic_string<char, char_traits<char>, allocator<char> > first_type;
    typedef unique_ptr<fs::ArchiveProperties::Value, default_delete<fs::ArchiveProperties::Value> > second_type;

    first_type first;
    second_type second;

    pair(pair const&) = default;
    pair(pair&&) = default;

    template <class _U1, class _U2>
    pair(_U1&& __u1, _U2&& __u2) : first(std::forward<_U1>(__u1)), second(std::forward<_U2>(__u2)) {}

    template <class _U1, class _U2>
    pair(pair<_U1, _U2>&& __p)
        : first(std::forward<_U1>(__p.first)), second(std::forward<_U2>(__p.second)) {}

    // FAKE: keep pair::~pair() (0x71002356cc) out-of-line so __hash_table::__deallocate_node
    // stays small and inlines into Property::~Property() (0x7100234248).
    __attribute__((noinline)) ~pair() {}
};
}  // namespace __1
}  // namespace std
#endif

namespace fs {

class ArchiveProperties::Property {
public:
    Property() : m_Prefix("/"), m_HashedKeys(true) {}
    ~Property() {  // 0x7100234248
        m_Named.clear();
        m_Hashed.clear();
    }

    // Adds a value under a hashed key (0x7100234430).
    Value* add(s32 key);
    // Adds a value under a name (0x7100234564). The length is not used.
    Value* add(const char* name, size_t length);
    // The value at `key`, below the current prefix when `relative` is set; it is created
    // unless `noCreate` is set (0x7100234f48).
    Value* get(const char* key, bool relative, bool noCreate);
    // Appends a formatted directory and "/" to the prefix (0x71002350a4).
    void pushPrefix(const char* format, ...);

    std::unordered_map<std::string, std::unique_ptr<Value> > m_Named;
    std::map<s32, std::unique_ptr<Value> > m_Hashed;
    std::string m_Prefix;
    // The last key looked up.
    std::string m_Key;
    bool m_HashedKeys;
};

inline ArchiveProperties::~ArchiveProperties() { m_Properties.clear(); }

class ArchivePropertyFile : public File, public ArchiveProperties {
public:
    ArchivePropertyFile(Manager* manager, const char* name, nn::MemoryResource* memory) : File(manager, name, memory) {}
    ~ArchivePropertyFile() override;  // 0x710023514c

    // Parses the data (0x71002351e4).
    void _setupTask() override;
    bool _needsSetup() override;  // 0x71002356ac
};

}  // namespace fs
