// The game's replacements for the global allocation functions, all through mem::g_Manager.

#include <stddef.h>

#include "mem/manager.h"

void* operator new(size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

void* operator new[](size_t size) { return mem::g_Manager->Alloc(size, 0x10, 0); }

// The manager is loaded before the null test (Manager::Free tests the pointer): once inlined, the load is
// unconditional where the free is, so GVN keeps the manager across a loop of frees (reloaded after each
// Free, deque destructors) and MachineCSE hoists the GOT address of mem::g_Manager above string frees.
void operator delete(void* ptr) noexcept { mem::g_Manager->Free(ptr); }

void operator delete[](void* ptr) noexcept { mem::g_Manager->Free(ptr); }
