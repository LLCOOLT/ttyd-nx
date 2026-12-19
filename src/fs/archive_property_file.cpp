#include "fs/archive_property_file.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "fake.h"
#include "fs/crc32.h"

namespace fs {

namespace {

// The start of the next line, after "\n" or "\r\n"; `end` when there is none.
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

}  // namespace

void ArchiveProperties::Value::set(const char* format, ...) {
    char text[0x200];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text) - 1, format, args);
    va_end(args);
    text[sizeof(text) - 1] = '\0';
    setText(text);
}

// 0x7100234430
ArchiveProperties::Value* ArchiveProperties::Property::add(s32 key) {
    std::unique_ptr<Value> value(new Value());
    Value* result = value.get();
    m_Hashed.insert(std::make_pair(key, std::move(value)));
    return result;
}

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

ArchivePropertyFile::~ArchivePropertyFile() {}

// 0x71002351e4
void ArchivePropertyFile::_setupTask() {
    char* data = reinterpret_cast<char*>(m_Data.get());
    s64 size = m_Size;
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
        std::unique_ptr<Property> property(new Property());
        if (length > 9) {
            char* bodyEnd = body + length;
            char* text = body + 9;
            while (text < bodyEnd) {
                char* p = text;
                for (; p < bodyEnd; p++) {
                    if (*p == '\r') {
                        if (p[1] == '\n') {
                            break;
                        }
                    } else if (*p == ':' || *p == '\n') {
                        break;
                    }
                }
                if (p >= bodyEnd) {
                    break;
                }
                if (*p != ':') {
                    text = p + (*p == '\r' ? 2 : 1);
                    continue;
                }
                *p = '\0';
                Value* value;
                if (property->m_HashedKeys) {
                    s32 key = 0;
                    sscanf(text, "%x", &key);
                    value = property->add(key);
                    // FAKE: FAKE_BARRIER (docs/FAKES.md): main keeps the hex key's arm apart.
                    FAKE_BARRIER();
                } else {
                    value = property->add(text, strlen(text));
                }
                *p = ':';
                char* valueText = p + 1;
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
                value->setText(valueText);
                *q = saved;
                text = q + skip;
            }
        }
        m_Properties.emplace(id, std::move(property));
        body += length;
        line = next;
    }
    onFlag(FLAG_READY);
}

bool ArchivePropertyFile::_needsSetup() { return true; }

}  // namespace fs

// 0x7100234248: ArchiveProperties::Property::~Property, defined inline in fs/archive_property_file.h.
