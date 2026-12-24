#pragma once

// The parts of the zstd library's public API (zstd.h, 1.4/1.5) that the game calls. The library itself is part of the
// game's program file, but its code is not in this repository.

#include <stddef.h>

extern "C" {

typedef void* (*ZSTD_allocFunction)(void* opaque, size_t size);
typedef void (*ZSTD_freeFunction)(void* opaque, void* address);

typedef struct {
    ZSTD_allocFunction customAlloc;
    ZSTD_freeFunction customFree;
    void* opaque;
} ZSTD_customMem;

typedef struct {
    const void* src;
    size_t size;
    size_t pos;
} ZSTD_inBuffer;

typedef struct {
    void* dst;
    size_t size;
    size_t pos;
} ZSTD_outBuffer;

typedef struct ZSTD_DCtx_s ZSTD_DCtx;
typedef ZSTD_DCtx ZSTD_DStream;

#define ZSTD_FRAMEHEADERSIZE_MAX 18

/** The unpacked size that the header of the frame at `src` gives. */
unsigned long long ZSTD_getFrameContentSize(const void* src, size_t srcSize);
/** Unpacks all of `src` into `dst` at once; the size written, or an error code. */
size_t ZSTD_decompress(void* dst, size_t dstCapacity, const void* src, size_t compressedSize);
/** Makes a stream for unpacking piece by piece, with its memory from `customMem`. */
ZSTD_DStream* ZSTD_createDStream_advanced(ZSTD_customMem customMem);
/** Frees a stream. */
size_t ZSTD_freeDStream(ZSTD_DStream* zds);
/** Starts a stream over for a new frame. */
size_t ZSTD_initDStream(ZSTD_DStream* zds);
/** Unpacks as much of `input` as fits into `output` and moves both positions on; 0 at the end of a frame. */
size_t ZSTD_decompressStream(ZSTD_DStream* zds, ZSTD_outBuffer* output, ZSTD_inBuffer* input);
}
