#pragma once

// nn::nlib::Nlist<T>: nlib's list of blocks. The first block holds m_FirstCapacity elements; the
// later ones hold 16, 32, 64, ... and are reached through a table. Only what game code inlines is
// declared; member names are invented (the library's are private).

#include <stddef.h>
#include <stdint.h>

namespace nn {
namespace nlib {

template <class T>
class Nlist {
public:
    struct BlockTable {
        size_t count;
        T* blocks[1];
    };

    class const_iterator {
    public:
        bool operator==(const const_iterator& rhs) const { return m_Index == rhs.m_Index; }
        bool operator!=(const const_iterator& rhs) const { return m_Index != rhs.m_Index; }
        T& operator*() const { return *m_List->At(m_Index); }
        T* operator->() const { return m_List->At(m_Index); }

        const Nlist* m_List;
        size_t m_Index;
    };

    const_iterator end() const {
        const_iterator it = {this, m_Size};
        return it;
    }
    size_t size() const { return m_Size; }

    T* At(size_t index) const {
        T* const* block;
        if (static_cast<ptrdiff_t>(index) < static_cast<ptrdiff_t>(m_FirstCapacity)) {
            block = &m_FirstBlock;
        } else {
            size_t level;
            if (index < m_FirstCapacity) {
                level = static_cast<size_t>(-1);
            } else {
                size_t rest = index - m_FirstCapacity;
                uint32_t scaled = static_cast<uint32_t>(rest) + 16;
                if (scaled < 32) {
                    level = 0;
                    index = static_cast<uint32_t>(rest);
                } else {
                    uint32_t top = 28 - __builtin_clz(scaled);
                    index = rest + (static_cast<size_t>(-16) << (top - 1)) + 16;
                    level = static_cast<size_t>(top) - 1;
                }
            }
            block = &m_Table->blocks[level];
        }
        return *block + index;
    }

    T& operator[](size_t index) const {
        if (index < m_FirstCapacity) {
            return m_FirstBlock[index];
        }
        size_t rest = index - m_FirstCapacity;
        // FAKE: block Clang 13 LSR from rewriting (uint32_t)index - m_FirstCapacity into index + zext(-m_FirstCapacity)
        uint32_t scaledBase = static_cast<uint32_t>(index) - m_FirstCapacity;
        if (!__builtin_constant_p(index)) {
            asm("" : "+r"(scaledBase));
        }
        uint32_t scaled = scaledBase + 16;
        size_t level;
        if (scaled < 32) {
            level = 0;
            index = static_cast<uint32_t>(rest);
        } else {
            uint32_t top = 28 - __builtin_clz(scaled);
            index = rest + (static_cast<size_t>(-16) << (top - 1)) + 16;
            level = static_cast<size_t>(top) - 1;
        }
        return m_Table->blocks[level][index];
    }

    T* m_FirstBlock;
    uint32_t m_FirstCapacity;
    uint32_t m_Size;
    BlockTable* m_Table;
};

}  // namespace nlib
}  // namespace nn
