#pragma once

// nn::nlib::msgpack::JsonStreamParser: nlib's reader of JSON (or MessagePack) text into MpObjects.
// Its functions are in main (0x7100008930 onward). Only what save::data::JsonReader calls is
// declared; the member names are invented (the library's are private).

#include <stddef.h>
#include <stdint.h>

namespace nn {
namespace nlib {

class InputStream;

namespace msgpack {

class MpObject;

// How a parser reads (field names after nlib's documentation).
struct JsonStreamParserSettings {
    size_t max_array_size;     // 0x00
    size_t max_map_size;       // 0x08
    size_t token_buffer_size;  // 0x10
    size_t max_depth;          // 0x18
    int format;                // 0x20: 0 for JSON
    bool strict;               // 0x24
};

class JsonStreamParser {
public:
    JsonStreamParser() = default;
    ~JsonStreamParser();  // 0x71000096ec

    // Sets the parser up (0x7100008930) and starts it on `stream` (0x7100008ad8).
    int Init(const JsonStreamParserSettings& settings);
    int Open(InputStream* stream);
    // Stops reading the stream (0x7100009804).
    int Close();
    // Parses the next value of `parser` (0x7100008e04).
    // FIXME: main returns nlib's UniquePtr<MpObject> (in x8); the object is the caller's to free.
    static MpObject* Parse(JsonStreamParser* parser, bool peek);

    void* m_Impl = nullptr;  // 0x00
    int m_Error = 0;         // 0x08: save::data::JsonReader::version reads it
    int m_Line = -1;         // 0x10
    int m_Column = 0;        // 0x14
    uint64_t m_Reserved[2] = {};  // 0x18
    uint16_t m_Flags = 0;    // 0x28
};

}  // namespace msgpack
}  // namespace nlib
}  // namespace nn
