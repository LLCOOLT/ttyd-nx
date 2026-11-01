#pragma once

// nn::MemoryResource from the NintendoSDK, the SDK's polymorphic allocator interface (the shape of
// std::pmr::memory_resource). Its destructor (0x7100302f40) is an empty function of the SDK.

#include <stddef.h>

namespace nn {

class MemoryResource {
public:
    static const size_t DefaultAlignment = 0x10;

    virtual ~MemoryResource() {}

    void* allocate(size_t bytes, size_t alignment = DefaultAlignment) { return do_allocate(bytes, alignment); }
    void deallocate(void* p, size_t bytes, size_t alignment = DefaultAlignment) {
        do_deallocate(p, bytes, alignment);
    }
    bool is_equal(const MemoryResource& other) const { return do_is_equal(other); }

protected:
    virtual void* do_allocate(size_t bytes, size_t alignment) = 0;
    virtual void do_deallocate(void* p, size_t bytes, size_t alignment) = 0;
    virtual bool do_is_equal(const MemoryResource& other) const = 0;
};

}  // namespace nn
