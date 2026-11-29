#pragma once

// snd::fnd::Crc32List: a table of names hashed with snd::fnd::CalcCrc32 (class names from RTTI),
// kept in the sound library's memory and guarded by a recursive mutex like snd::fnd::FastAlloc.
// Only its destructor is decompiled; the members past the table are not known yet.

#include "nn/os/os_Mutex.h"
#include "snd/proxy.h"
#include "types.h"

namespace snd {
namespace fnd {

class Crc32List {
public:
    // The table's storage.
    class List {
    public:
        List() : m_Hashes(nullptr), m_Count(0), m_Capacity(0) {}
        // Frees the table and finalizes the mutex (0x710003b7dc, 0x710003b830).
        virtual ~List();

        void Destroy() {
            if (m_Hashes != nullptr) {
                snd::Free(m_Hashes);
                m_Hashes = nullptr;
            }
        }

        u32* m_Hashes;              // 0x08
        u32 m_Count;                // 0x10
        u32 m_Capacity;             // 0x14
        nn::os::MutexType m_Mutex;  // 0x18
    };

    Crc32List() : m_Initialized(false) {}
    // (0x710002da74, 0x710003b71c)
    virtual ~Crc32List();

    List m_List;          // 0x08
    bool m_Initialized;   // 0x40
};

}  // namespace fnd
}  // namespace snd
