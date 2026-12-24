// fs::ArchivePropertyFile: reads the property sets of an archive (its settings, as "key:value" lines).

#include "fs/archive_property_file.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "fs/crc32.h"

namespace fs {

namespace {

/** The start of the next line, after "\n" or "\r\n"; `end` when there is none. */
const char* NextLine(const char* text, const char* end) {
    for (; text < end; text++) {
        if (*text == '\r') {
            if (text[1] == '\n') {
                return text + 2;
            }
        } else if (*text == '\n') {
            return text + 1;
        }
    }
    return end;
}

/** The hexadecimal number at `text`; 0 when there is none. */
s32 ParseHex(const char* text) {
    s32 key = 0;
    sscanf(text, "%x", &key);
    return key;
}

}  // namespace

/** Formats the text. */
void ArchiveProperties::Value::set(const char* format, ...) {
    char text[0x200];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text) - 1, format, args);
    va_end(args);
    text[sizeof(text) - 1] = '\0';
    setText(text);
}

/** Adds an empty value under the hashed key `key`. */
ArchiveProperties::Value* ArchiveProperties::Property::add(s32 key) {
    std::unique_ptr<Value> value(new Value());
    Value* result = value.get();
    m_Hashed.insert(std::make_pair(key, std::move(value)));
    return result;
}

/**
 * The value at `key`, below the current prefix when `relative` is set; it is created unless `noCreate`
 * is set.
 */
ArchiveProperties::Value* ArchiveProperties::Property::get(const char* key, bool relative, bool noCreate) {
    if (relative && !m_Prefix.empty()) {
        m_Key = m_Prefix;
        m_Key.append(key);
    } else {
        m_Key.assign(key);
    }
    if (m_HashedKeys) {
        const char* text = m_Key.c_str();
        s32 hash = crc32(0, text, strlen(text));
        std::map<s32, std::unique_ptr<Value> >::iterator it = m_Hashed.find(hash);
        if (it != m_Hashed.end()) {
            return it->second.get();
        }
        if (!noCreate) {
            return add(hash);
        }
    } else {
        std::unordered_map<std::string, std::unique_ptr<Value> >::iterator it = m_Named.find(m_Key);
        if (it != m_Named.end()) {
            return it->second.get();
        }
        if (!noCreate) {
            const char* text = m_Key.c_str();
            return add(text, strlen(text));
        }
    }
    return nullptr;
}

/** Appends a formatted directory and "/" to the prefix. */
void ArchiveProperties::Property::pushPrefix(const char* format, ...) {
    char text[0x200];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text) - 1, format, args);
    va_end(args);
    text[sizeof(text) - 1] = '\0';
    m_Prefix.append(text);
    m_Prefix.append("/");
}

/** Has nothing to free but its members. */
ArchivePropertyFile::~ArchivePropertyFile() {}

/**
 * Builds a property set from its `length` bytes at `body`: 9 bytes that are skipped, then the
 * "key:value" lines.
 */
ArchiveProperties::Property* LoadProperty(char* body, u32 length) {
    ArchiveProperties::Property* property = new ArchiveProperties::Property();
    if (length > 9) {
        char* bodyEnd = body + length;
        char* text = body + 9;
        while (text < bodyEnd) {
            char* p = text;
            char* nextText = nullptr;
            for (; p < bodyEnd; p++) {
                if (*p == '\n') {
                    nextText = p + 1;
                    break;
                } else if (*p == '\r') {
                    if (p[1] == '\n') {
                        nextText = p + 2;
                        break;
                    }
                } else if (*p == ':') {
                    break;
                }
            }
            if (nextText != nullptr) {
                text = nextText;
                continue;
            }
            if (p >= bodyEnd) {
                break;
            }
            char* valueText = p + 1;
            *p = '\0';
            ArchiveProperties::Value* value;
            if (property->m_HashedKeys) {
                value = property->add(ParseHex(text));
            } else {
                value = property->add(text, strlen(text));
            }
            *p = ':';
            char* q = valueText;
            for (; q < bodyEnd; q++) {
                if (*q == '\r') {
                    if (q[1] == '\n') {
                        break;
                    }
                } else if (*q == '\n') {
                    break;
                }
            }
            if (q >= bodyEnd) {
                break;
            }
            char saved = *q;
            s32 skip = saved == '\r' ? 2 : 1;
            *q = '\0';
            text = q + skip;
            value->setText(valueText);
            *q = saved;
        }
    }
    return property;
}

void ParseArchiveProperties(ArchivePropertyFile* self);
/**
 * Reads the property list: 3 bytes that are skipped, a count, a line "id:length" for each property, then their data one
 * after the other. The numbers are hexadecimal.
 */
void ParseArchiveProperties(ArchivePropertyFile* self) {
    char* data = reinterpret_cast<char*>(self->m_Data.get());
    s64 size = self->m_Size;
    u32 count = 0;
    const char* end = data + size;
    sscanf(data + 3, "%x", &count);
    const char* line = NextLine(data + 3, end);
    char* body = const_cast<char*>(line) + count * 0x12;
    for (u32 i = 0; i < count; i++) {
        u32 id = 0;
        u32 length = 0;
        sscanf(line, "%x:%x", &id, &length);
        const char* next = NextLine(line, end);
        std::unique_ptr<ArchiveProperties::Property> property(LoadProperty(body, length));
        self->m_Properties.insert(std::make_pair(id, std::move(property)));
        body += length;
        line = next;
    }
}

/** Reads the property list once the file is loaded. */
void ArchivePropertyFile::_setupTask() {
    ParseArchiveProperties(this);
    onFlag(FLAG_READY);
}

/** The file is ready only after _setupTask. */
bool ArchivePropertyFile::_needsSetup() {
    return true;
}

}  // namespace fs
