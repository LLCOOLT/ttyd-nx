#pragma once

// nn::font::CharStrmReader from the NintendoSDK: reads one character at a time from a text, with
// the read function for the font's encoding (a member function pointer). Inline in the SDK
// headers; the read functions live in the SDK code linked into main (UTF-16: 0x71001b9358).

#include <stdint.h>

namespace nn {
namespace font {

class CharStrmReader {
public:
    typedef uint32_t (CharStrmReader::*ReadNextCharFunc)();

    explicit CharStrmReader(ReadNextCharFunc func) : m_pCharStrm(nullptr), m_ReadFunc(func) {}
    CharStrmReader(const CharStrmReader& other) : m_pCharStrm(other.m_pCharStrm), m_ReadFunc(other.m_ReadFunc) {}

    const void* GetCurrentPos() const { return m_pCharStrm; }
    uint32_t Next() { return (this->*m_ReadFunc)(); }
    void Set(const char* stream) { m_pCharStrm = stream; }
    void Set(const uint16_t* stream) { m_pCharStrm = stream; }

private:
    const void* m_pCharStrm;
    const ReadNextCharFunc m_ReadFunc;
};

}  // namespace font
}  // namespace nn
