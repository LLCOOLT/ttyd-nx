#pragma once

// nn::nlib::msgpack::JsonStreamGenerator: nlib's writer of JSON (or MessagePack) text, one value at a
// time. Its functions are in main; each returns the generator.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace nn {
namespace nlib {

class OutputStream;

namespace msgpack {

/** How a generator writes; save::data::Pouch passes 0x100. */
struct JsonStreamGeneratorSettings {
    uint32_t m_Flags;
};

class JsonStreamGenerator {
public:
    JsonStreamGenerator() : m_Impl(nullptr) {}
    ~JsonStreamGenerator();
    /** Finishes the output. */
    int Close();
    /** Sets the generator up and starts it on `stream`. */
    int Init(const JsonStreamGeneratorSettings& settings);
    int Open(OutputStream* stream);
    /** 0 when nothing failed. */
    int GetErrorValue() const;

    JsonStreamGenerator& StartArray(size_t count);
    JsonStreamGenerator& StartMap(size_t count);
    JsonStreamGenerator& Key(const char* key, size_t length);
    JsonStreamGenerator& EndArray();
    JsonStreamGenerator& EndMap();
    JsonStreamGenerator& Boolean(bool value);
    JsonStreamGenerator& Int8(int8_t value);
    JsonStreamGenerator& Uint8(uint8_t value);
    JsonStreamGenerator& Int16(int16_t value);
    JsonStreamGenerator& Uint16(uint16_t value);
    JsonStreamGenerator& Int32(int32_t value);
    JsonStreamGenerator& Uint32(uint32_t value);
    JsonStreamGenerator& Int64(int64_t value);
    JsonStreamGenerator& Uint64(uint64_t value);
    JsonStreamGenerator& Float(float value);
    JsonStreamGenerator& String(const char* str, size_t length);
    /** Writes out what is buffered; false on an error. */
    bool Flush();

    JsonStreamGenerator& Key(const char* key) { return Key(key, strlen(key)); }
    JsonStreamGenerator& String(const char* str) { return String(str, strlen(str)); }

    void* m_Impl;  // 0x00
};
static_assert(sizeof(JsonStreamGenerator) == 0x8, "JsonStreamGenerator layout");

}  // namespace msgpack
}  // namespace nlib
}  // namespace nn
