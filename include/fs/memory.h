#pragma once

// fs::Memory: the nn::MemoryResource that file data is allocated from by default: heap 1 of the
// game's memory manager. snd::Memory derives from it.

#include "nn/nn_MemoryResource.h"

namespace fs {

class Memory : public nn::MemoryResource {
public:
    ~Memory() override;  // deleting destructor 0x7100938520

protected:
    void* do_allocate(size_t bytes, size_t alignment) override;                // 0x71009384d8
    void do_deallocate(void* p, size_t bytes, size_t alignment) override;      // 0x71009384ec
    bool do_is_equal(const nn::MemoryResource& other) const override;          // 0x7100938518
};

// The default memory of file data (0x7100ebffd8). Defined in a unit not decompiled yet.
extern Memory g_Memory;

}  // namespace fs
