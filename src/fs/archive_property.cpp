// The named values of fs::ArchiveProperties::Property. This file is separate from the parser: the
// callers still compute the length that add() ignores.

#define FS_ARCHIVE_PROPERTY_CPP
#include "fs/archive_property_file.h"

namespace fs {

/** Adds a value under a name. The length is not used. */
ArchiveProperties::Value* ArchiveProperties::Property::add(const char* name, size_t) {
    Value* value = new Value();
    value->m_Name.assign(name);
    // The key is copied into the table: the pair's first is const, so moving the pair copies it.
    m_Named.insert(std::pair<const std::string, std::unique_ptr<Value> >(name, std::unique_ptr<Value>(value)));
    return value;
}

}  // namespace fs
