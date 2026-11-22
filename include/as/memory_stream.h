#pragma once

// as::MemoryStream (RTTI name): an AngelScript binary stream that reads a compiled script from
// memory (as::Manager allocates them from its m_StreamAlloc pool to load byte code). Writing
// is not supported.

#include "angelscript.h"
#include "types.h"

namespace as {

class MemoryStream : public asIBinaryStream {
public:
    int Read(void* ptr, asUINT size) override;
    int Write(const void* ptr, asUINT size) override;

    ~MemoryStream() override;

    const u8* m_Buffer;
    s32 m_Size;
    s32 m_Position;
};

}  // namespace as
