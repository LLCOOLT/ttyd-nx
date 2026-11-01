#pragma once

// The part of the NVN C API (statically linked into main with the NintendoSDK) that the game's
// graphics code calls directly. NVN is reached through function pointers the SDK loads at start-up
// (pfnc_nvn*); the game calls them on the NVN objects behind its nn::gfx objects.

extern "C" {

struct NVNcommandBuffer;

enum NVNdrawPrimitive {
    NVN_DRAW_PRIMITIVE_POINTS = 0,
    NVN_DRAW_PRIMITIVE_LINES = 1,
    NVN_DRAW_PRIMITIVE_LINE_LOOP = 2,
    NVN_DRAW_PRIMITIVE_LINE_STRIP = 3,
    NVN_DRAW_PRIMITIVE_TRIANGLES = 4,
    NVN_DRAW_PRIMITIVE_TRIANGLE_STRIP = 5,
};

typedef void (*PFNNVNCOMMANDBUFFERDRAWARRAYSPROC)(NVNcommandBuffer* commandBuffer, NVNdrawPrimitive mode,
                                                  int first, int count);

extern PFNNVNCOMMANDBUFFERDRAWARRAYSPROC pfnc_nvnCommandBufferDrawArrays;  // 0x7102502008

// The SDK's inline wrappers around the pointers.
inline void nvnCommandBufferDrawArrays(NVNcommandBuffer* commandBuffer, NVNdrawPrimitive mode, int first, int count) {
    pfnc_nvnCommandBufferDrawArrays(commandBuffer, mode, first, count);
}

}  // extern "C"
