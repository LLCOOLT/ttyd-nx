// The game's replacements for the global allocation functions, all through mem::g_Manager.

#include <stddef.h>

#include "mem/manager.h"

/** Takes memory from the first heap. */
void* operator new(size_t size) {
    return mem::g_Manager->Alloc(size, 0x10, 0);
}

/** Takes memory from the first heap. */
void* operator new[](size_t size) {
    return mem::g_Manager->Alloc(size, 0x10, 0);
}

/** Gives memory back to the first heap; null is allowed. */
void operator delete(void* ptr) noexcept {
    mem::g_Manager->Free(ptr);
}

/** Gives memory back to the first heap; null is allowed. */
void operator delete[](void* ptr) noexcept {
    mem::g_Manager->Free(ptr);
}
