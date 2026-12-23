#pragma once

// fs::Memory: the nn::MemoryResource that file data is allocated from by default: heap 1 of the
// game's memory manager. snd::Memory derives from it.

#include "nn/nn_MemoryResource.h"

namespace fs {

class Memory : public nn::MemoryResource {
public:
    ~Memory() override;

protected:
    void* do_allocate(size_t bytes, size_t alignment) override;
    void do_deallocate(void* p, size_t bytes, size_t alignment) override;
    bool do_is_equal(const nn::MemoryResource& other) const override;
};

// The default memory of file data. Defined in a unit.
extern Memory g_Memory;

}  // namespace fs
