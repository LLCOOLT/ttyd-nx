#pragma once

// nn::nlib's memory streams, as save::data::Pouch reads and writes its files through them. Only
// what the game calls is declared; the sizes are not known (FIXME: the members are not mapped).

#include <cstddef>

#include "types.h"

namespace nn {
namespace nlib {

class InputStream {
public:
    virtual ~InputStream();
};

class OutputStream {
public:
    virtual ~OutputStream();
};

// Reads `size` bytes of `buffer` (vtable 0x7100f09398).
class MemoryInputStream : public InputStream {
public:
    MemoryInputStream(const void* buffer, size_t size);
    ~MemoryInputStream() override;

    u8 pad_08[0x50];
};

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
