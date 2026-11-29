#pragma once

// The parts of the zstd library's public API (zstd.h, 1.4/1.5) that the game calls. The library
// itself is linked into main (0x710000xxxx) and is not decompiled here.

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

unsigned long long ZSTD_getFrameContentSize(const void* src, size_t srcSize);  // 0x710000df50
size_t ZSTD_decompress(void* dst, size_t dstCapacity, const void* src, size_t compressedSize);  // 0x710000e8b0
ZSTD_DStream* ZSTD_createDStream_advanced(ZSTD_customMem customMem);           // 0x710000f1e0
size_t ZSTD_freeDStream(ZSTD_DStream* zds);                                    // 0x710000f2d0
size_t ZSTD_initDStream(ZSTD_DStream* zds);                                    // 0x710000f380
size_t ZSTD_decompressStream(ZSTD_DStream* zds, ZSTD_outBuffer* output,
                             ZSTD_inBuffer* input);                            // 0x710000f3d0
}
