#pragma once

// Tricks that make the compiler produce exactly the original's code. None of them does anything when the game runs:
// most are an empty `asm`, which only tells the optimiser "don't move code past here" or "this value may have
// changed". Every use has a `// FAKE:` comment and a row in docs/FAKES.md.
//
// With MATCHING=1 (the default) the macros expand to these tricks. With MATCHING=0 (`configure.py --no-matching`) they
// expand to nothing, so that the sources also build for other processors and compilers.
//
// There is no macro that binds a variable to a register; see docs/CONTRIBUTING.md.

#ifndef MATCHING
#define MATCHING 1
#endif

#if MATCHING

// A barrier: the optimiser moves and merges nothing across it, and it never drops the barrier.
#define FAKE_BARRIER() asm("")
// The same: Clang takes every asm without a result as volatile.
#define FAKE_BARRIER_VOLATILE() asm volatile("")
// A barrier that also counts as reading and writing all memory.
#define FAKE_CLOBBER() asm("" ::: "memory")
// Keeps the code after it apart from the code before it: an empty asm that, as far as the compiler knows, might jump
// to the next statement. Between two uses in one function, declare a local first and assign it later (a limit of Clang
// 13).
#define FAKE_NEW_BLOCK()             \
    do {                             \
        __label__ next;              \
        asm goto("" : : : : next);   \
    next:;                           \
    } while (0)
// `goto label` for the end of a loop that the optimiser shall leave as it is written.
#define FAKE_GOTO(label)              \
    do {                              \
        asm goto("" : : : : label);   \
        goto label;                   \
    } while (0)
// `x` may have changed here, as far as the optimiser knows: it forgets what it knew about the value. For whole numbers
// and pointers.
#define FAKE_VALUE(x) asm("" : "+r"(x))
#define FAKE_VALUE_VOLATILE(x) asm volatile("" : "+r"(x))
#define FAKE_VALUE2(a, b) asm("" : "+r"(a), "+r"(b))
#define FAKE_VALUE2_VOLATILE(a, b) asm volatile("" : "+r"(a), "+r"(b))
#define FAKE_VALUE5_VOLATILE(a, b, c, d, e) asm volatile("" : "+r"(a), "+r"(b), "+r"(c), "+r"(d), "+r"(e))
// The same, and the asm also counts as reading and writing all memory.
#define FAKE_VALUE2_CLOBBER(a, b) asm volatile("" : "+r"(a), "+r"(b) : : "memory")
// The same as FAKE_VALUE, and the floating-point register d0 does not keep its contents across it.
#define FAKE_VALUE_CLOBBER_D0(x) asm("" : "+r"(x) : : "d0")
// The same for a floating-point number or a vector.
#define FAKE_VALUE_FP(x) asm("" : "+w"(x))
#define FAKE_VALUE2_FP(a, b) asm("" : "+w"(a), "+w"(b))
// `x` is read here, but not changed. Keeps a value that nothing else uses.
#define FAKE_USE_VOLATILE(x) asm volatile("" : : "r"(x))
// The same for a floating-point number or a vector.
#define FAKE_USE_FP_VOLATILE(x) asm volatile("" : : "w"(x))
// `x` may have changed here and `dep` is read: what computes `dep` stays before every later use of `x`.
#define FAKE_VALUE_DEP(x, dep) asm("" : "+r"(x) : "r"(dep))
// The same for a floating-point number or a vector `x`; `dep` is one too, or in the second a whole number or pointer.
#define FAKE_VALUE_FP_DEP(x, dep) asm("" : "+w"(x) : "w"(dep))
#define FAKE_VALUE_FP_DEP_INT(x, dep) asm("" : "+w"(x) : "r"(dep))
// The whole number or pointer `x` may have changed here, and the vectors `a` and `b` are read.
#define FAKE_VALUE_USE2_FP(x, a, b) asm("" : "+r"(x) : "w"(a), "w"(b))
// Only sets `x`, a local nothing reads.
#define FAKE_SET_VOLATILE(x) asm volatile("" : "=r"(x))
// A promise instead of an asm: the first number of the vector `v` is not NaN. It stands between loading the vector and
// reading its parts, so that the vector is loaded as a whole and not number by number.
#define FAKE_KEEP_VECTOR(v) __builtin_assume((v)[0] == (v)[0])
// A promise instead of an asm: `p` is a multiple of 16. It uses the address, so that the optimiser no longer takes the
// object as known to nobody else (docs/FAKES.md, MemAllocator::construct).
#define FAKE_CAPTURE_ALIGNED16(p) __builtin_assume((reinterpret_cast<__UINTPTR_TYPE__>(p) & 15) == 0)
// A promise instead of an asm: `x` is not negative. It keeps the calculation of `x` where it is written (docs/FAKES.md,
// fs::Manager::preLoad).
#define FAKE_ASSUME_NONNEG(x) __builtin_assume((x) >= 0)
// A promise instead of an asm: `p` is not null. The compiler can leave out later tests of `p` for null.
#define FAKE_ASSUME_NOT_NULL(p) __builtin_assume((p) != nullptr)
// The bool `x` with an annotation, which changes the order in which the parts of an `|` are read.
#define FAKE_ORDER_FLAG(x) static_cast<bool>(__builtin_annotation(static_cast<u32>(x), "fake"))

#else

#define FAKE_BARRIER() ((void)0)
#define FAKE_BARRIER_VOLATILE() ((void)0)
#define FAKE_CLOBBER() ((void)0)
#define FAKE_NEW_BLOCK() ((void)0)
#define FAKE_GOTO(label) goto label
#define FAKE_VALUE(x) ((void)(x))
#define FAKE_VALUE_VOLATILE(x) ((void)(x))
#define FAKE_VALUE2(a, b) ((void)(a), (void)(b))
#define FAKE_VALUE2_VOLATILE(a, b) ((void)(a), (void)(b))
#define FAKE_VALUE5_VOLATILE(a, b, c, d, e) ((void)(a), (void)(b), (void)(c), (void)(d), (void)(e))
#define FAKE_VALUE2_CLOBBER(a, b) ((void)(a), (void)(b))
#define FAKE_VALUE_CLOBBER_D0(x) ((void)(x))
#define FAKE_VALUE_FP(x) ((void)(x))
#define FAKE_VALUE2_FP(a, b) ((void)(a), (void)(b))
#define FAKE_USE_VOLATILE(x) ((void)(x))
#define FAKE_USE_FP_VOLATILE(x) ((void)(x))
#define FAKE_KEEP_VECTOR(v) ((void)0)
#define FAKE_CAPTURE_ALIGNED16(p) ((void)(p))
#define FAKE_ASSUME_NONNEG(x) ((void)(x))
#define FAKE_ASSUME_NOT_NULL(p) ((void)(p))
#define FAKE_ORDER_FLAG(x) (x)
#define FAKE_VALUE_DEP(x, dep) ((void)(x), (void)(dep))
#define FAKE_VALUE_FP_DEP(x, dep) ((void)(x), (void)(dep))
#define FAKE_VALUE_FP_DEP_INT(x, dep) ((void)(x), (void)(dep))
#define FAKE_VALUE_USE2_FP(x, a, b) ((void)(x), (void)(a), (void)(b))
#define FAKE_SET_VOLATILE(x) ((x) = 0)

#endif
