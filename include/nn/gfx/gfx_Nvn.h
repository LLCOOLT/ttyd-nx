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

// NVNbarrierBits: what nvnCommandBufferBarrier waits for or invalidates.
enum NVNbarrierBits {
    NVN_BARRIER_ORDER_PRIMITIVES_BIT = 0x1,
    NVN_BARRIER_ORDER_FRAGMENTS_BIT = 0x2,
    NVN_BARRIER_ORDER_FRAGMENTS_TILED_BIT = 0x4,
    NVN_BARRIER_ORDER_INDIRECT_DATA_BIT = 0x8,
    NVN_BARRIER_INVALIDATE_TEXTURE_BIT = 0x10,
};

typedef void (*PFNNVNCOMMANDBUFFERBARRIERPROC)(NVNcommandBuffer* commandBuffer, int barrier);

extern PFNNVNCOMMANDBUFFERBARRIERPROC pfnc_nvnCommandBufferBarrier;  // 0x7102502218

struct NVNtexture;
struct NVNtextureView;

typedef void (*PFNNVNCOMMANDBUFFERSETRENDERTARGETSPROC)(NVNcommandBuffer* commandBuffer, int numColors,
                                                        const NVNtexture* const* colors,
                                                        const NVNtextureView* const* colorViews,
                                                        const NVNtexture* depthStencil,
                                                        const NVNtextureView* depthStencilView);

extern PFNNVNCOMMANDBUFFERSETRENDERTARGETSPROC pfnc_nvnCommandBufferSetRenderTargets;  // 0x71025021e0

// The SDK's inline wrappers around the pointers.
inline void nvnCommandBufferDrawArrays(NVNcommandBuffer* commandBuffer, NVNdrawPrimitive mode, int first, int count) {
    pfnc_nvnCommandBufferDrawArrays(commandBuffer, mode, first, count);
}
inline void nvnCommandBufferBarrier(NVNcommandBuffer* commandBuffer, int barrier) {
    pfnc_nvnCommandBufferBarrier(commandBuffer, barrier);
}

// Called with a command buffer and a name before each draw element (element::Manager::drawPicked).
// Taken to be nvnCommandBufferInsertDebugMarker: one string, and nothing pops a group afterwards.
typedef void (*PFNNVNCOMMANDBUFFERINSERTDEBUGMARKERPROC)(NVNcommandBuffer* commandBuffer, const char* description);

extern PFNNVNCOMMANDBUFFERINSERTDEBUGMARKERPROC pfnc_nvnCommandBufferInsertDebugMarker;  // 0x71025022e8

inline void nvnCommandBufferInsertDebugMarker(NVNcommandBuffer* commandBuffer, const char* description) {
    pfnc_nvnCommandBufferInsertDebugMarker(commandBuffer, description);
}

// The NVN states at the start of nn::gfx's rasterizer and depth-stencil state objects. The game
// changes them in place between draws (element::Manager::applyStates). The pointers' names are
// taken from what the arguments do, not checked against the SDK's table.
struct NVNpolygonState;
typedef unsigned char NVNboolean;
struct NVNdepthStencilState;

enum NVNpolygonMode {
    NVN_POLYGON_MODE_FILL = 2,
};

enum NVNdepthFunc {
    NVN_DEPTH_FUNC_LESS = 2,
    NVN_DEPTH_FUNC_EQUAL = 3,
};

enum NVNface {
    NVN_FACE_FRONT = 1,
    NVN_FACE_BACK = 2,
};

enum NVNstencilOp {
    NVN_STENCIL_OP_KEEP = 1,
    NVN_STENCIL_OP_ZERO = 2,
    NVN_STENCIL_OP_REPLACE = 3,
};

extern void (*pfnc_nvnPolygonStateSetCullFace)(NVNpolygonState* state, int face);                 // 0x7102501d68
extern void (*pfnc_nvnPolygonStateSetPolygonMode)(NVNpolygonState* state, NVNpolygonMode mode);  // 0x7102501d78
extern void (*pfnc_nvnDepthStencilStateSetDepthTestEnable)(NVNdepthStencilState* state, NVNboolean enable);   // 0x7102501db0
extern void (*pfnc_nvnDepthStencilStateSetDepthWriteEnable)(NVNdepthStencilState* state, NVNboolean enable);  // 0x7102501db8
extern void (*pfnc_nvnDepthStencilStateSetDepthFunc)(NVNdepthStencilState* state, NVNdepthFunc func);   // 0x7102501dc0
extern void (*pfnc_nvnDepthStencilStateSetStencilTestEnable)(NVNdepthStencilState* state, NVNboolean enable);  // 0x7102501dc8
extern void (*pfnc_nvnDepthStencilStateSetStencilOp)(NVNdepthStencilState* state, NVNface faces, NVNstencilOp stencilFail,
                                                    NVNstencilOp depthFail, NVNstencilOp depthPass);  // 0x7102501dd8

inline void nvnPolygonStateSetCullFace(NVNpolygonState* state, int face) {
    pfnc_nvnPolygonStateSetCullFace(state, face);
}
inline void nvnPolygonStateSetPolygonMode(NVNpolygonState* state, NVNpolygonMode mode) {
    pfnc_nvnPolygonStateSetPolygonMode(state, mode);
}
inline void nvnDepthStencilStateSetDepthTestEnable(NVNdepthStencilState* state, NVNboolean enable) {
    pfnc_nvnDepthStencilStateSetDepthTestEnable(state, enable);
}
inline void nvnDepthStencilStateSetDepthWriteEnable(NVNdepthStencilState* state, NVNboolean enable) {
    pfnc_nvnDepthStencilStateSetDepthWriteEnable(state, enable);
}
inline void nvnDepthStencilStateSetDepthFunc(NVNdepthStencilState* state, NVNdepthFunc func) {
    pfnc_nvnDepthStencilStateSetDepthFunc(state, func);
}
inline void nvnDepthStencilStateSetStencilTestEnable(NVNdepthStencilState* state, NVNboolean enable) {
    pfnc_nvnDepthStencilStateSetStencilTestEnable(state, enable);
}
inline void nvnDepthStencilStateSetStencilOp(NVNdepthStencilState* state, NVNface faces, NVNstencilOp stencilFail,
                                             NVNstencilOp depthFail, NVNstencilOp depthPass) {
    pfnc_nvnDepthStencilStateSetStencilOp(state, faces, stencilFail, depthFail, depthPass);
}
inline void nvnCommandBufferSetRenderTargets(NVNcommandBuffer* commandBuffer, int numColors,
                                            const NVNtexture* const* colors, const NVNtextureView* const* colorViews,
                                            const NVNtexture* depthStencil, const NVNtextureView* depthStencilView) {
    pfnc_nvnCommandBufferSetRenderTargets(commandBuffer, numColors, colors, colorViews, depthStencil,
                                          depthStencilView);
}

}  // extern "C"
