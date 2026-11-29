// The named values of fs::ArchiveProperties::Property. This file is separate from the parser: the
// callers still compute the length that add() ignores.

#include "fs/archive_property_file.h"

namespace fs {

// 0x7100234564
ArchiveProperties::Value* ArchiveProperties::Property::add(const char* name, size_t) {
    std::unique_ptr<Value> value(new Value());
    value->m_Name.assign(name);
    Value* result = value.get();
    m_Named.emplace(std::string(name), std::move(value));
    return result;
}

}  // namespace fs
