// The game's replacements for the global allocation functions, all through mem::g_Manager.

#include <stddef.h>

#include "mem/manager.h"

void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

void* operator new[](size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

void operator delete(void* ptr) noexcept {
    if (ptr != nullptr) {
        mem::g_Manager->GetAllocator(0)->Free(ptr);
    }
}

void operator delete[](void* ptr) noexcept {
    if (ptr != nullptr) {
        mem::g_Manager->GetAllocator(0)->Free(ptr);
    }
}
