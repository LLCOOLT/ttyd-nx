#pragma once

// nn::nlib's memory streams, as save::data::Pouch reads and writes its files through them. Only
// what the game calls is declared; the sizes are not known (FIXME: the members are not mapped).

#include <cstddef>

#include "types.h"

namespace nn {
namespace nlib {

// The members are not mapped: the names are invented, the values are what the (always inlined)
// constructor stores.
class InputStream {
public:
    InputStream() {}
    virtual ~InputStream();

    u64 m_Error = 0;       // 0x08
    u64 m_Unknown10 = 0;   // 0x10
    u64 m_Unknown18 = 0;   // 0x18
    s64 m_Unknown20 = -1;  // 0x20
    u64 m_Unknown28 = 0;   // 0x28
    u64 m_Unknown30 = 0;   // 0x30
    u8 m_Unknown38 = 1;    // 0x38
    u8 m_Unknown39 = 1;    // 0x39
    u32 m_Unknown3c = 0;   // 0x3c
};
static_assert(sizeof(InputStream) == 0x40, "InputStream layout");
static_assert(offsetof(InputStream, m_Error) == 0x8, "InputStream layout");

class OutputStream {
public:
    virtual ~OutputStream();
};

// Reads `size` bytes of `buffer` (vtable 0x7100f09398).
class MemoryInputStream : public InputStream {
public:
    MemoryInputStream(const void* buffer, size_t size) : m_Buffer(buffer), m_Size(size) {}
    ~MemoryInputStream() override;

    const void* m_Buffer;  // 0x40
    size_t m_Size;         // 0x48
};
static_assert(sizeof(MemoryInputStream) == 0x50, "MemoryInputStream layout");
static_assert(offsetof(MemoryInputStream, m_Buffer) == 0x40, "MemoryInputStream layout");
static_assert(offsetof(MemoryInputStream, m_Size) == 0x48, "MemoryInputStream layout");

// Writes into the `size` bytes of `buffer` (0x710000210c).
class MemoryOutputStream : public OutputStream {
public:
    MemoryOutputStream(void* buffer, size_t size);
    ~MemoryOutputStream() override;
    // How many bytes were written.
    size_t Pos() const { return m_Pos + m_Written; }

    size_t m_Pos;
    size_t m_Written;
    u8 pad_18[0x30];
};

}  // namespace nlib
}  // namespace nn
