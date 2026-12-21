#pragma once

// Inline-asm FAKEs (docs/FAKES.md). Every empty `asm` that steers code generation goes through one of
// these macros, never a raw `asm`. With MATCHING=1 (the default; configure.py) they expand to the exact
// asm statements that produce the original's code. With MATCHING=0 (`configure.py --no-matching`) they
// expand to nothing, so the sources stay valid for other CPUs and compilers (MSVC) and modders can turn
// every fake off with one switch. Each use still carries its `// FAKE:` comment and a FAKES.md row.
//
// None of the asm emits an instruction: they are optimiser barriers or "this value is used/modified here".
//
// Register pinning (a possible future FAKE_PIN(x, reg)) is on hold and has no macro.

#ifndef MATCHING
#define MATCHING 1
#endif

#if MATCHING

// Compiler barrier for the optimiser: nothing is moved or merged across it (not volatile: can be dropped
// with dead code or duplicated).
#define FAKE_BARRIER() asm("")
// Same, but kept and never duplicated or removed.
#define FAKE_BARRIER_VOLATILE() asm volatile("")
// Also assumes memory was read and written.
#define FAKE_CLOBBER() asm("" ::: "memory")
// `x` is read and rewritten here: the optimiser forgets what it knew about the value and keeps it in a
// general register ("+r") up to this point.
#define FAKE_VALUE(x) asm("" : "+r"(x))
#define FAKE_VALUE_VOLATILE(x) asm volatile("" : "+r"(x))
#define FAKE_VALUE2(a, b) asm("" : "+r"(a), "+r"(b))
#define FAKE_VALUE2_VOLATILE(a, b) asm volatile("" : "+r"(a), "+r"(b))
// The same for a floating-point value in a vector/FP register ("+w", AArch64).
#define FAKE_VALUE_FP(x) asm("" : "+w"(x))
// `x` is read here (an unused argument kept alive); it is not modified.
#define FAKE_USE_VOLATILE(x) asm volatile("" : : "r"(x))
// The same for a floating-point value in a vector/FP register ("w", AArch64).
#define FAKE_USE_FP_VOLATILE(x) asm volatile("" : : "w"(x))
// Not asm: `v` (a float32x4_t local just loaded from memory) has a non-NaN lane 0. The assume sits between
// the vector load and its lane extracts, so VectorCombine keeps one `ldr q` + lane moves instead of
// scalar loads. Read every lane from `v` after it.
#define FAKE_KEEP_VECTOR(v) __builtin_assume((v)[0] == (v)[0])
// Not asm: reads `p`'s address (a capture of whatever it points into) in an assume that folds away once
// `p` is known 16-byte aligned. Inlined through a __restrict pointer before it folds, the accesses after
// it lose that pointer's noalias scope (docs/FAKES.md, MemAllocator::construct).
#define FAKE_CAPTURE_ALIGNED16(p) __builtin_assume((reinterpret_cast<__UINTPTR_TYPE__>(p) & 15) == 0)
// Not asm: `x` (an integer that is never negative, e.g. a pointer difference end - first) is >= 0. The
// assume keeps `x`'s computation alive where it is written, so a later identical computation is merged into
// it instead of being sunk past a branch (docs/FAKES.md, fs::Manager::preLoad $_4).
#define FAKE_ASSUME_NONNEG(x) __builtin_assume((x) >= 0)

#else

#define FAKE_BARRIER() ((void)0)
#define FAKE_BARRIER_VOLATILE() ((void)0)
#define FAKE_CLOBBER() ((void)0)
#define FAKE_VALUE(x) ((void)(x))
#define FAKE_VALUE_VOLATILE(x) ((void)(x))
#define FAKE_VALUE2(a, b) ((void)(a), (void)(b))
#define FAKE_VALUE2_VOLATILE(a, b) ((void)(a), (void)(b))
#define FAKE_VALUE_FP(x) ((void)(x))
#define FAKE_USE_VOLATILE(x) ((void)(x))
#define FAKE_USE_FP_VOLATILE(x) ((void)(x))
#define FAKE_KEEP_VECTOR(v) ((void)0)
#define FAKE_CAPTURE_ALIGNED16(p) ((void)(p))
#define FAKE_ASSUME_NONNEG(x) ((void)(x))

#endif
