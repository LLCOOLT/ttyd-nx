#pragma once

// nn::nlib::msgpack::JsonStreamGenerator: nlib's writer of JSON (or MessagePack) text, one value
// at a time. Its functions are in main (0x71000053b8 to 0x7100008930); each returns the generator.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace nn {
namespace nlib {
namespace msgpack {

class JsonStreamGenerator {
public:
    JsonStreamGenerator& StartArray(size_t count);                // 0x71000053b8
    JsonStreamGenerator& StartMap(size_t count);                  // 0x71000055b4
    JsonStreamGenerator& Key(const char* key, size_t length);     // 0x7100006610
    JsonStreamGenerator& EndArray();                              // 0x710000662c
    JsonStreamGenerator& EndMap();                                // 0x71000068dc
    JsonStreamGenerator& Boolean(bool value);                     // 0x7100006b8c
    JsonStreamGenerator& Int8(int8_t value);                      // 0x7100006dfc
    JsonStreamGenerator& Uint8(uint8_t value);                    // 0x7100007068
    JsonStreamGenerator& Int16(int16_t value);                    // 0x71000072c4
    JsonStreamGenerator& Uint16(uint16_t value);                  // 0x71000075a4
    JsonStreamGenerator& Int32(int32_t value);                    // 0x7100007848
    JsonStreamGenerator& Uint32(uint32_t value);                  // 0x7100007b68
    JsonStreamGenerator& Int64(int64_t value);                    // 0x7100007e30
    JsonStreamGenerator& Uint64(uint64_t value);                  // 0x710000818c
    JsonStreamGenerator& Float(float value);                      // 0x7100008480
    JsonStreamGenerator& String(const char* str, size_t length);  // 0x7100008744
    // Writes out what is buffered; false on an error (0x7100005284).
    bool Flush();

    JsonStreamGenerator& Key(const char* key) { return Key(key, strlen(key)); }
    JsonStreamGenerator& String(const char* str) { return String(str, strlen(str)); }
};

}  // namespace msgpack
}  // namespace nlib
}  // namespace nn
