#pragma once

// Containers of the pouch (save data) code. The RTTI names them: pouch::detail::allocator<T>
// inside std::scoped_allocator_adaptor, pouch::detail::unordered_map and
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

// The buffer (0x710250d4d8) comes from the default heap, the allocator (0x710250d4e0) manages it.
extern std::unique_ptr<u8[]> g_HeapBuffer;
extern nn::mem::StandardAllocator g_Heap;

// The allocator, set up on first use. Defined in src/pouch/switch.cpp, not inline: the other units
// get it at link time only, after allocate() is inlined into its callers, and keep the byte count
// computed before the set-up test as main does (vector<u32>::__append in the save data's reader).
nn::mem::StandardAllocator& GetHeap();

template <class T>
class allocator {
public:
    typedef T value_type;

    allocator() {}
    template <class U>
    allocator(const allocator<U>&) {}

    T* allocate(size_t n) {
        // The byte count first: main has it before GetHeap()'s set-up test where n is not a constant.
        size_t size = n * sizeof(T);
        return static_cast<T*>(GetHeap().Allocate(size));
    }
    void deallocate(T* ptr, size_t) { g_Heap.Free(ptr); }
};

template <class T, class U>
inline bool operator==(const allocator<T>&, const allocator<U>&) { return true; }
template <class T, class U>
inline bool operator!=(const allocator<T>&, const allocator<U>&) { return false; }

template <class T>
using scoped_allocator = std::scoped_allocator_adaptor<allocator<T> >;

typedef std::basic_string<char, std::char_traits<char>, scoped_allocator<char> > string;

template <class K, class V, class Hash = std::hash<K>, class Equal = std::equal_to<K>,
          class Allocator = scoped_allocator<std::pair<const K, V> > >
class unordered_map : public std::unordered_map<K, V, Hash, Equal, Allocator> {
public:
    unordered_map() = default;
    unordered_map(const unordered_map&) = default;
    unordered_map(unordered_map&&) = default;
    unordered_map& operator=(const unordered_map&) = default;
    unordered_map& operator=(unordered_map&&) = default;
    virtual ~unordered_map() {}
};

template <class T, class A = scoped_allocator<T> >
class vector : public std::vector<T, A> {
public:
    virtual ~vector() {}
};

}  // namespace detail
}  // namespace pouch
