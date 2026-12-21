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

namespace {

// The partition's cursors, kept in .bss as in the GameCube release (0x7102554c30-0x7102554c50):
// the low and high cursors, the first element greater than the pivot, the last element and the
// element being swapped.
void** s_Lo;
void** s_Hi;
void** s_Gt;
void** s_Tail;
void* s_Swap;

inline void Swap(void** a, void** b) {
    s_Swap = *a;
    *a = *b;
    *b = s_Swap;
}

}  // namespace

// A quicksort of the pointers with a three-way partition: two and three elements are sorted
// directly, up to 39 around the median of three, more around the median of a sample found by
// quickselect. The smaller side recurses, the larger one loops (GameCube system.c's fsort).
// 0x71003ff360
void qqsortPointers(void** ptrs, size_t num) {
    void** base = ptrs;
    size_t n = num;
    do {
        void** mid;
        s_Tail = &base[n - 1];
        if (n == 2) {
            if (s_Compare(*base, *s_Tail) > 0) {
                s_Swap = *base;
                *base = *s_Tail;
                *s_Tail = s_Swap;
            }
            return;
        }
        if (n == 4) {
            s_Lo = base;
            mid = s_Gt = s_Tail;
            s_Hi = s_Tail - 1;
        } else if (n < 40) {
            // The median of three.
            mid = &base[n / 2];
            s32 firstLast = s_Compare(*base, *s_Tail);
            s32 firstMid = s_Compare(*base, *mid);
            if (firstLast > 0) {
                if (firstMid < 0) {
                    s_Swap = *s_Tail;
                    *s_Tail = *mid;
                    *mid = *base;
                    *base = s_Swap;
                } else if (s_Compare(*mid, *s_Tail) < 0) {
                    s_Swap = *base;
                    *base = *mid;
                    *mid = *s_Tail;
                    *s_Tail = s_Swap;
                } else {
                    s_Swap = *base;
                    *base = *s_Tail;
                    *s_Tail = s_Swap;
                }
            } else if (firstMid > 0) {
                Swap(base, mid);
            } else if (s_Compare(*mid, *s_Tail) > 0) {
                s_Swap = *mid;
                *mid = *s_Tail;
                *s_Tail = s_Swap;
            }
            if (n == 3) {
                return;
            }
            s_Lo = base + 1;
            s_Gt = s_Tail;
            s_Hi = s_Tail - 1;
        } else {
            // The sample: one element in g. Its size tests the low half of n through a shift (n << 32),
            // which keeps main's `csinc` select; testing `s` itself folds it into a `cset`.
            s32 s = n;
            if ((n << 32) != 0) {
                s = 1;
            }
            size_t g = n / s;
            mid = &base[g * (s / 2)];
            s_Tail = &base[g * (s - 1)];
            void** first = base;
            // Quickselect the median of the sample into *mid.
            do {
                void** pivot = &first[(s_Tail - first) / 2 / g * g];
                s_Gt = s_Tail;
                s_Hi = s_Tail;
                s_Lo = first;
                while (s_Hi >= s_Lo) {
                sbody:
                    s32 c = s_Compare(*s_Hi, *pivot);
                    if (c > 0) {
                        s_Gt = s_Hi;
                    } else if (c < 0) {
                        s32 d;
                        while (true) {
                            if (s_Lo >= s_Hi) {
                                goto sampled;
                            }
                            d = s_Compare(*s_Lo, *pivot);
                            if (d >= 0) {
                                break;
                            }
                            s_Lo += g;
                        }
                        s_Swap = *s_Lo;
                        *s_Lo = *s_Hi;
                        *s_Hi = s_Swap;
                        if (d > 0) {
                            s_Gt = s_Hi;
                        } else {
                            pivot = s_Hi;
                        }
                        s_Lo += g;
                        s_Hi -= g;
                        if (s_Hi >= s_Lo) {
                            goto sbody;
                        }
                        break;
                    }
                    s_Hi -= g;
                }
            sampled:
                if (s_Gt < pivot) {
                    Swap(s_Gt, pivot);
                    s_Gt += g;
                }
                if (s_Gt <= mid) {
                    first = s_Gt;
                } else if (s_Hi >= mid) {
                    s_Tail = s_Hi;
                } else {
                    break;
                }
            } while (first < s_Tail);
            s_Lo = base;
            s_Hi = s_Gt = s_Tail = &base[n - 1];
        }
        // The three-way partition around *mid.
        if (s_Hi >= s_Lo) {
            do {
            body:
            s32 c = s_Compare(*s_Hi, *mid);
            if (c > 0) {
                s_Gt = s_Hi;
            } else if (c < 0) {
                s32 d;
                while (true) {
                    if (s_Lo >= s_Hi) {
                        goto partitioned;
                    }
                    d = s_Compare(*s_Lo, *mid);
                    if (d >= 0) {
                        break;
                    }
                    s_Lo++;
                }
                s_Swap = *s_Lo;
                *s_Lo = *s_Hi;
                *s_Hi = s_Swap;
                if (d > 0) {
                    s_Gt = s_Hi;
                } else {
                    mid = s_Hi;
                }
                s_Lo++;
                s_Hi--;
                if (s_Hi >= s_Lo) {
                    goto body;
                }
                break;
            }
            s_Hi--;
            } while (s_Hi >= s_Lo);
        }
    partitioned:
        if (s_Gt < mid) {
            s_Swap = *s_Gt;
            *s_Gt++ = *mid;
            *mid = s_Swap;
        }
        // Recurse into the smaller side, loop on the larger.
        if (s_Hi - base < s_Tail - s_Gt) {
            s_Lo = s_Hi;
            s_Hi = base;
            base = s_Gt;
        } else {
            s_Lo = s_Tail;
            s_Tail = s_Hi;
            s_Hi = s_Gt;
        }
        n = s_Tail - base + 1;
        if (s_Lo > s_Hi) {
            qqsortPointers(s_Hi, s_Lo - s_Hi + 1);
        }
    } while (n > 1);
}
