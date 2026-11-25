#include "sys/qqsort.h"

#include <cstring>

namespace {

// The comparison of the sort in progress (0x710254cb88), the pointers to the elements
// (0x7102546988) and the element being moved (0x710254c988).
QQSortCompare s_Compare;
void* s_Pointers[0xc00];
u8 s_Moving[0x200];

}  // namespace

void qqsort(void* base, size_t num, size_t size, QQSortCompare compare) {
    s_Compare = compare;
    // An early return here lays the return block out after the test instead of at the end.
    if (num >= 2) {
        {
            void** slot = s_Pointers;
            u8* elem = static_cast<u8*>(base);
            for (size_t i = 0; i < num; i++) {
                *slot++ = elem;
                elem += size;
            }
        }
        qqsortPointers(s_Pointers, num);
        // Move each element to its place, one cycle of the permutation at a time. The loop tests
        // its count at the end, and the element is declared before its slot: both show in the
        // registers.
        size_t i = 1;
        u8* elem = static_cast<u8*>(base);
        void** slot = s_Pointers;
        do {
            void* src = *slot;
            if (src != nullptr && src != elem) {
                std::memcpy(s_Moving, elem, size);
                void** cur = slot;
                u8* dst = elem;
                do {
                    std::memcpy(dst, src, size);
                    dst = static_cast<u8*>(*cur);
                    *cur = nullptr;
                    cur = &s_Pointers[(dst - static_cast<u8*>(base)) / size];
                    src = *cur;
                } while (src != elem);
                std::memcpy(dst, s_Moving, size);
                *cur = nullptr;
            }
            elem += size;
            slot++;
        } while (i++ < num);
    }
}
