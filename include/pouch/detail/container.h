#pragma once

// Containers of the pouch (save data) code. The RTTI names them: pouch::detail::allocator<T>
// inside std::scoped_allocator_adaptor, pouch::detail::unordered_map<K, V> and
// pouch::detail::vector<T>, each derived from the libc++ container with a virtual destructor.
// Every block comes from one 8 MiB nn::mem::StandardAllocator that is set up on first use.

#include <memory>
#include <scoped_allocator>
#include <string>
#include <unordered_map>
#include <vector>

#include "nn/mem/mem_StandardAllocator.h"
#include "types.h"

namespace pouch {
namespace detail {

const size_t HEAP_SIZE = 0x800000;

// FAKE: hidden visibility. The original reaches both objects with adrp/add, never through the
// GOT, from this unit and from the save code; whole-program optimisation made them local there.
// The buffer (0x710250d4d8) comes from the default heap, the allocator (0x710250d4e0) manages it.
extern std::unique_ptr<u8[]> g_HeapBuffer __attribute__((visibility("hidden")));
extern nn::mem::StandardAllocator g_Heap __attribute__((visibility("hidden")));

inline nn::mem::StandardAllocator& GetHeap() {
    if (!g_HeapBuffer) {
        g_HeapBuffer.reset(new u8[HEAP_SIZE]());
        g_Heap.Initialize(g_HeapBuffer.get(), HEAP_SIZE);
    }
    return g_Heap;
}

template <class T>
class allocator {
public:
    typedef T value_type;

    allocator() {}
    template <class U>
    allocator(const allocator<U>&) {}

    T* allocate(size_t n) { return static_cast<T*>(GetHeap().Allocate(n * sizeof(T))); }
    void deallocate(T* ptr, size_t) { g_Heap.Free(ptr); }
};

template <class T, class U>
inline bool operator==(const allocator<T>&, const allocator<U>&) { return true; }
template <class T, class U>
inline bool operator!=(const allocator<T>&, const allocator<U>&) { return false; }

template <class T>
using scoped_allocator = std::scoped_allocator_adaptor<allocator<T> >;

typedef std::basic_string<char, std::char_traits<char>, scoped_allocator<char> > string;

template <class K, class V>
class unordered_map
    : public std::unordered_map<K, V, std::hash<K>, std::equal_to<K>, scoped_allocator<std::pair<const K, V> > > {
public:
    unordered_map() = default;
    unordered_map(const unordered_map&) = default;
    unordered_map(unordered_map&&) = default;
    unordered_map& operator=(const unordered_map&) = default;
    unordered_map& operator=(unordered_map&&) = default;
    virtual ~unordered_map() {}
};

template <class T>
class vector : public std::vector<T, scoped_allocator<T> > {
public:
    virtual ~vector() {}
};

}  // namespace detail
}  // namespace pouch
