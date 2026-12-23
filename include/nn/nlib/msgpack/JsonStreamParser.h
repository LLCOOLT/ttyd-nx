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

// Frees a parsed value: the out-of-line release of its string, array, map, binary or extension
// data (0x710000be2c; the name is invented), then the object's memory (0x710000c754).
void ReleaseMpObjectData(MpObject* object);
void FreeMpObject(void* object);

// Deletes a parser's result (inlined into the owner's reset).
struct MpObjectDeleter {
    void operator()(MpObject* object) const;
};

// nlib's UniquePtr: the sole owner of an object, freed by `D` (a member: its operator() is the
// deleter's code inlined into every reset).
template <class T, class D>
class UniquePtr {
public:
    UniquePtr() : m_Ptr(nullptr) {}
    UniquePtr(UniquePtr&& other) : m_Ptr(other.release()) {}
    ~UniquePtr() { reset(nullptr); }
    UniquePtr& operator=(UniquePtr&& other) {
        reset(other.release());
        return *this;
    }

    T* get() const { return m_Ptr; }
    T* release() {
        T* ptr = m_Ptr;
        m_Ptr = nullptr;
        return ptr;
    }
    void reset(T* ptr) {
        T* old = m_Ptr;
        m_Ptr = ptr;
        if (old != nullptr) {
            D()(old);
        }
    }

private:
    T* m_Ptr;
};

typedef UniquePtr<MpObject, MpObjectDeleter> MpObjectPtr;

// How a parser reads (field names after nlib's documentation).
struct JsonStreamParserSettings {
    size_t max_array_size;         // 0x00
    size_t max_map_size;           // 0x08
    size_t token_buffer_size;      // 0x10
    size_t max_depth;              // 0x18
    int64_t format;                // 0x20: 0 for JSON
    bool strict;                   // 0x28
};
static_assert(sizeof(JsonStreamParserSettings) == 0x30, "JsonStreamParserSettings layout");
static_assert(offsetof(JsonStreamParserSettings, strict) == 0x28, "JsonStreamParserSettings layout");

class JsonStreamParser {
public:
    // FAKE: user-provided (main sets no word at 0x0c: no zero-initialisation by `new T()`).
    JsonStreamParser() {
        m_Position.line = -1;
        m_State.flags = 0;
    }
    ~JsonStreamParser();  // 0x71000096ec

    // Sets the parser up (0x7100008930) and starts it on `stream` (0x7100008ad8).
    int Init(const JsonStreamParserSettings& settings);
    int Open(InputStream* stream);
    // Stops reading the stream (0x7100009804).
    int Close();
    // Parses the next value of `parser` (0x7100008e04); the object is the caller's to free.
    // `error` (64 bits in main) is unused by the game (always null).
    static MpObjectPtr Parse(JsonStreamParser* parser, int* error);

    // The reading position and state, each cleared whole before its first field is set.
    struct Position {
        int line;         // 0x00
        int column;       // 0x04
        uint64_t offset;  // 0x08
    };
    struct State {
        uint64_t token;   // 0x00
        uint16_t flags;   // 0x08
        uint16_t unknown0a;  // 0x0a
        uint32_t unknown0c;  // 0x0c
    };

    void* m_Impl = nullptr;  // 0x00
    int m_Error = 0;         // 0x08: save::data::JsonReader::version reads it
    int m_Unknown0c;         // 0x0c: not set by the constructor
    Position m_Position = {};  // 0x10: line -1
    State m_State = {};        // 0x20
};
static_assert(sizeof(JsonStreamParser) == 0x30, "JsonStreamParser layout");
static_assert(offsetof(JsonStreamParser, m_State) == 0x20, "JsonStreamParser layout");
static_assert(sizeof(JsonStreamParser::Position) == 0x10, "JsonStreamParser::Position layout");
static_assert(offsetof(JsonStreamParser::Position, offset) == 0x8, "JsonStreamParser::Position layout");
static_assert(sizeof(JsonStreamParser::State) == 0x10, "JsonStreamParser::State layout");
static_assert(offsetof(JsonStreamParser::State, flags) == 0x8, "JsonStreamParser::State layout");

}  // namespace msgpack
}  // namespace nlib
}  // namespace nn
