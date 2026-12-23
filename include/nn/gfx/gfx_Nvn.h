#pragma once

// The part of the NVN C API (statically linked into main with the NintendoSDK) that the game's
// graphics code calls directly. NVN is reached through function pointers the SDK loads at start-up
// (pfnc_nvn*); the game calls them on the NVN objects behind its nn::gfx objects.

extern "C" {

struct NVNcommandBuffer;

enum NVNdrawPrimitive {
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
    NVN_BARRIER_INVALIDATE_TEXTURE_BIT = 0x10,
    NVN_BARRIER_INVALIDATE_SHADER_BIT = 0x20,
};

typedef void (*PFNNVNCOMMANDBUFFERBARRIERPROC)(NVNcommandBuffer* commandBuffer, int barrier);

extern PFNNVNCOMMANDBUFFERBARRIERPROC pfnc_nvnCommandBufferBarrier;  // 0x7102502218

struct NVNtexture;
struct NVNtextureView {
    char reserved[16];
};

typedef void (*PFNNVNCOMMANDBUFFERSETRENDERTARGETSPROC)(NVNcommandBuffer* commandBuffer, int numColors,
                                                        const NVNtexture* const* colors,
                                                        const NVNtextureView* const* colorViews,
                                                        const NVNtexture* depthStencil,
                                                        const NVNtextureView* depthStencilView);

extern PFNNVNCOMMANDBUFFERSETRENDERTARGETSPROC pfnc_nvnCommandBufferSetRenderTargets;  // 0x71025021e0

// Inline wrappers around the pointers.
inline void nvnCommandBufferDrawArrays(NVNcommandBuffer* commandBuffer, NVNdrawPrimitive mode, int first, int count) {
    pfnc_nvnCommandBufferDrawArrays(commandBuffer, mode, first, count);
}
inline void nvnCommandBufferBarrier(NVNcommandBuffer* commandBuffer, int barrier) {
    pfnc_nvnCommandBufferBarrier(commandBuffer, barrier);
}

// Clears the channels of colour target `index` that `mask` picks (1 red ... 8 alpha), one function
// for each kind of target: float, signed and unsigned integer. The loader (0x7100200240) asks the
// driver for the three by name.
typedef void (*PFNNVNCOMMANDBUFFERCLEARCOLORPROC)(NVNcommandBuffer* commandBuffer, int index, const float* color,
                                                  int mask);
typedef void (*PFNNVNCOMMANDBUFFERCLEARCOLORIPROC)(NVNcommandBuffer* commandBuffer, int index, const int* color,
                                                   int mask);
typedef void (*PFNNVNCOMMANDBUFFERCLEARCOLORUIPROC)(NVNcommandBuffer* commandBuffer, int index,
                                                    const unsigned int* color, int mask);

extern PFNNVNCOMMANDBUFFERCLEARCOLORPROC pfnc_nvnCommandBufferClearColor;      // 0x7102502050
extern PFNNVNCOMMANDBUFFERCLEARCOLORIPROC pfnc_nvnCommandBufferClearColori;    // 0x7102502058
extern PFNNVNCOMMANDBUFFERCLEARCOLORUIPROC pfnc_nvnCommandBufferClearColorui;  // 0x7102502060

inline void nvnCommandBufferClearColor(NVNcommandBuffer* commandBuffer, int index, const float* color, int mask) {
    pfnc_nvnCommandBufferClearColor(commandBuffer, index, color, mask);
}
inline void nvnCommandBufferClearColori(NVNcommandBuffer* commandBuffer, int index, const int* color, int mask) {
    pfnc_nvnCommandBufferClearColori(commandBuffer, index, color, mask);
}
inline void nvnCommandBufferClearColorui(NVNcommandBuffer* commandBuffer, int index, const unsigned int* color,
                                         int mask) {
    pfnc_nvnCommandBufferClearColorui(commandBuffer, index, color, mask);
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
// those main's loader asks the driver for.
struct NVNpolygonState;
typedef unsigned char NVNboolean;
struct NVNdepthStencilState {
    char reserved[8];
};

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
    NVN_FACE_FRONT_AND_BACK = 3,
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
// The stencil comparison of `faces` (gfx::MaskedOffscreenRenderer's depth-stencil setup passes
// 3, equal, or 6, not equal).
extern void (*pfnc_nvnDepthStencilStateSetStencilFunc)(NVNdepthStencilState* state, NVNface faces,
                                                      int func);  // 0x7102501dd0
inline void nvnCommandBufferSetRenderTargets(NVNcommandBuffer* commandBuffer, int numColors,
                                            const NVNtexture* const* colors, const NVNtextureView* const* colorViews,
                                            const NVNtexture* depthStencil, const NVNtextureView* depthStencilView) {
    pfnc_nvnCommandBufferSetRenderTargets(commandBuffer, numColors, colors, colorViews, depthStencil,
                                          depthStencilView);
}

// The texture handle of texture and sampler descriptor indices (gfx::ExtraMaterials::update).
struct NVNdevice;
typedef unsigned long long NVNtextureHandle;
extern NVNtextureHandle (*pfnc_nvnDeviceGetTextureHandle)(const NVNdevice* device, int textureID,
                                                          int samplerID);  // 0x71025013b0
inline NVNtextureHandle nvnDeviceGetTextureHandle(const NVNdevice* device, int textureID, int samplerID) {
    return pfnc_nvnDeviceGetTextureHandle(device, textureID, samplerID);
}

// The tessellation state (gfx::TessellationComponent::beginShape: a patch of 3 vertices, then
// four outer and two inner levels).
extern void (*pfnc_nvnCommandBufferSetPatchSize)(NVNcommandBuffer* commandBuffer, int size);  // 0x7102501fc0
extern void (*pfnc_nvnCommandBufferSetInnerTessellationLevels)(NVNcommandBuffer* commandBuffer,
                                                               const float* levels);  // 0x7102501fc8
extern void (*pfnc_nvnCommandBufferSetOuterTessellationLevels)(NVNcommandBuffer* commandBuffer,
                                                               const float* levels);  // 0x7102501fd0
inline void nvnCommandBufferSetPatchSize(NVNcommandBuffer* commandBuffer, int size) {
    pfnc_nvnCommandBufferSetPatchSize(commandBuffer, size);
}
inline void nvnCommandBufferSetInnerTessellationLevels(NVNcommandBuffer* commandBuffer, const float* levels) {
    pfnc_nvnCommandBufferSetInnerTessellationLevels(commandBuffer, levels);
}
inline void nvnCommandBufferSetOuterTessellationLevels(NVNcommandBuffer* commandBuffer, const float* levels) {
    pfnc_nvnCommandBufferSetOuterTessellationLevels(commandBuffer, levels);
}

// CPU access to a texture's texels (gfx::CaptureFloor::initializeTextures reads a region, changes
// it and writes it back). The pointers' addresses are not traced yet.
struct NVNcopyRegion {
    int xoffset;
    int yoffset;
    int zoffset;
    int width;
    int height;
    int depth;
};
extern void (*pfnc_nvnTextureInvalidateTexels)(const NVNtexture* texture, const NVNtextureView* view,
                                               const NVNcopyRegion* region);
extern void (*pfnc_nvnTextureReadTexels)(const NVNtexture* texture, const NVNtextureView* view,
                                         const NVNcopyRegion* region, void* data);
extern void (*pfnc_nvnTextureWriteTexels)(const NVNtexture* texture, const NVNtextureView* view,
                                          const NVNcopyRegion* region, const void* data);
extern void (*pfnc_nvnTextureFlushTexels)(const NVNtexture* texture, const NVNtextureView* view,
                                          const NVNcopyRegion* region);
inline void nvnTextureInvalidateTexels(const NVNtexture* texture, const NVNtextureView* view, const NVNcopyRegion* region) {
    pfnc_nvnTextureInvalidateTexels(texture, view, region);
}
inline void nvnTextureReadTexels(const NVNtexture* texture, const NVNtextureView* view, const NVNcopyRegion* region,
                                 void* data) {
    pfnc_nvnTextureReadTexels(texture, view, region, data);
}
inline void nvnTextureWriteTexels(const NVNtexture* texture, const NVNtextureView* view, const NVNcopyRegion* region,
                                  const void* data) {
    pfnc_nvnTextureWriteTexels(texture, view, region, data);
}
inline void nvnTextureFlushTexels(const NVNtexture* texture, const NVNtextureView* view, const NVNcopyRegion* region) {
    pfnc_nvnTextureFlushTexels(texture, view, region);
}

// Names a texture for the graphics debugger (gfx::Texture::create).
extern void (*pfnc_nvnTextureSetDebugLabel)(NVNtexture* texture, const char* label);  // 0x71025019c0
inline void nvnTextureSetDebugLabel(NVNtexture* texture, const char* label) {
    pfnc_nvnTextureSetDebugLabel(texture, label);
}

enum NVNcopyFlags {
    NVN_COPY_FLAGS_ENGINE_2D_BIT = 8,
};
extern void (*pfnc_nvnTextureViewSetDefaults)(NVNtextureView* view);  // 0x7102501938
extern void (*pfnc_nvnTextureViewSetLevels)(NVNtextureView* view, int baseLevel, int numLevels);  // 0x7102501940
extern void (*pfnc_nvnCommandBufferCopyTextureToTexture)(NVNcommandBuffer* commandBuffer, const NVNtexture* srcTexture,
                                                         const NVNtextureView* srcView, const NVNcopyRegion* srcRegion,
                                                         const NVNtexture* dstTexture, const NVNtextureView* dstView,
                                                         const NVNcopyRegion* dstRegion, int flags);  // 0x7102502180
inline void nvnTextureViewSetDefaults(NVNtextureView* view) { pfnc_nvnTextureViewSetDefaults(view); }
inline void nvnTextureViewSetLevels(NVNtextureView* view, int baseLevel, int numLevels) {
    pfnc_nvnTextureViewSetLevels(view, baseLevel, numLevels);
}
inline void nvnCommandBufferCopyTextureToTexture(NVNcommandBuffer* commandBuffer, const NVNtexture* srcTexture,
                                                 const NVNtextureView* srcView, const NVNcopyRegion* srcRegion,
                                                 const NVNtexture* dstTexture, const NVNtextureView* dstView,
                                                 const NVNcopyRegion* dstRegion, int flags) {
    pfnc_nvnCommandBufferCopyTextureToTexture(commandBuffer, srcTexture, srcView, srcRegion, dstTexture, dstView,
                                              dstRegion, flags);
}

// NVN samplers and their builder (64 bytes each in this NVN version: gfx::ExtraSampler
// allocates a sampler of 0x40 bytes and builds it in 0x40 bytes of stack). It copies a material's
// sampler with its own anisotropy.
struct NVNsampler {
    char reserved[64];
};
static_assert(sizeof(NVNsampler) == 0x40, "NVNsampler layout");
struct NVNsamplerBuilder {
    char reserved[64];
};

enum NVNminFilter {
    NVN_MIN_FILTER_LINEAR = 1,
};
enum NVNmagFilter {
};
// Only passed through from one sampler to another (values not needed).
enum NVNwrapMode : int {};
enum NVNcompareMode : int {};
enum NVNcompareFunc : int {};
enum NVNsamplerReduction : int {};
extern void (*pfnc_nvnSamplerBuilderSetDefaults)(NVNsamplerBuilder* builder);  // 0x7102501aa8
extern void (*pfnc_nvnSamplerBuilderSetDevice)(NVNsamplerBuilder* builder, NVNdevice* device);  // 0x7102501aa0
extern void (*pfnc_nvnSamplerBuilderSetMinMagFilter)(NVNsamplerBuilder* builder, NVNminFilter min, NVNmagFilter mag);  // 0x7102501ab0
extern void (*pfnc_nvnSamplerBuilderSetWrapMode)(NVNsamplerBuilder* builder, NVNwrapMode s, NVNwrapMode t, NVNwrapMode r);  // 0x7102501ab8
extern void (*pfnc_nvnSamplerBuilderSetLodClamp)(NVNsamplerBuilder* builder, float min, float max);  // 0x7102501ac0
extern void (*pfnc_nvnSamplerBuilderSetLodBias)(NVNsamplerBuilder* builder, float bias);  // 0x7102501ac8
extern void (*pfnc_nvnSamplerBuilderSetCompare)(NVNsamplerBuilder* builder, NVNcompareMode mode, NVNcompareFunc func);  // 0x7102501ad0
extern void (*pfnc_nvnSamplerBuilderSetBorderColor)(NVNsamplerBuilder* builder, const float* borderColor);  // 0x7102501ad8
extern void (*pfnc_nvnSamplerBuilderSetMaxAnisotropy)(NVNsamplerBuilder* builder, float maxAniso);  // 0x7102501af0
extern void (*pfnc_nvnSamplerBuilderSetReductionFilter)(NVNsamplerBuilder* builder, NVNsamplerReduction filter);  // 0x7102501af8
extern NVNboolean (*pfnc_nvnSamplerInitialize)(NVNsampler* sampler, const NVNsamplerBuilder* builder);  // 0x7102501b68
extern void (*pfnc_nvnSamplerGetMinMagFilter)(const NVNsampler* sampler, NVNminFilter* min, NVNmagFilter* mag);  // 0x7102501b80
extern void (*pfnc_nvnSamplerGetWrapMode)(const NVNsampler* sampler, NVNwrapMode* s, NVNwrapMode* t, NVNwrapMode* r);  // 0x7102501b88
extern void (*pfnc_nvnSamplerGetLodClamp)(const NVNsampler* sampler, float* min, float* max);  // 0x7102501b90
extern float (*pfnc_nvnSamplerGetLodBias)(const NVNsampler* sampler);  // 0x7102501b98
extern void (*pfnc_nvnSamplerGetCompare)(const NVNsampler* sampler, NVNcompareMode* mode, NVNcompareFunc* func);  // 0x7102501ba0
extern void (*pfnc_nvnSamplerGetBorderColor)(const NVNsampler* sampler, float* borderColor);  // 0x7102501ba8
extern float (*pfnc_nvnSamplerGetMaxAnisotropy)(const NVNsampler* sampler);  // 0x7102501bc0
extern NVNsamplerReduction (*pfnc_nvnSamplerGetReductionFilter)(const NVNsampler* sampler);  // 0x7102501bc8
inline void nvnSamplerBuilderSetDefaults(NVNsamplerBuilder* builder) { pfnc_nvnSamplerBuilderSetDefaults(builder); }
inline void nvnSamplerBuilderSetDevice(NVNsamplerBuilder* builder, NVNdevice* device) { pfnc_nvnSamplerBuilderSetDevice(builder, device); }
inline void nvnSamplerBuilderSetMinMagFilter(NVNsamplerBuilder* builder, NVNminFilter min, NVNmagFilter mag) { pfnc_nvnSamplerBuilderSetMinMagFilter(builder, min, mag); }
inline void nvnSamplerBuilderSetWrapMode(NVNsamplerBuilder* builder, NVNwrapMode s, NVNwrapMode t, NVNwrapMode r) { pfnc_nvnSamplerBuilderSetWrapMode(builder, s, t, r); }
inline void nvnSamplerBuilderSetLodClamp(NVNsamplerBuilder* builder, float min, float max) { pfnc_nvnSamplerBuilderSetLodClamp(builder, min, max); }
inline void nvnSamplerBuilderSetLodBias(NVNsamplerBuilder* builder, float bias) { pfnc_nvnSamplerBuilderSetLodBias(builder, bias); }
inline void nvnSamplerBuilderSetCompare(NVNsamplerBuilder* builder, NVNcompareMode mode, NVNcompareFunc func) { pfnc_nvnSamplerBuilderSetCompare(builder, mode, func); }
inline void nvnSamplerBuilderSetBorderColor(NVNsamplerBuilder* builder, const float* borderColor) { pfnc_nvnSamplerBuilderSetBorderColor(builder, borderColor); }
inline void nvnSamplerBuilderSetMaxAnisotropy(NVNsamplerBuilder* builder, float maxAniso) { pfnc_nvnSamplerBuilderSetMaxAnisotropy(builder, maxAniso); }
inline void nvnSamplerBuilderSetReductionFilter(NVNsamplerBuilder* builder, NVNsamplerReduction filter) { pfnc_nvnSamplerBuilderSetReductionFilter(builder, filter); }
inline NVNboolean nvnSamplerInitialize(NVNsampler* sampler, const NVNsamplerBuilder* builder) { return pfnc_nvnSamplerInitialize(sampler, builder); }
inline void nvnSamplerGetMinMagFilter(const NVNsampler* sampler, NVNminFilter* min, NVNmagFilter* mag) { pfnc_nvnSamplerGetMinMagFilter(sampler, min, mag); }
inline void nvnSamplerGetWrapMode(const NVNsampler* sampler, NVNwrapMode* s, NVNwrapMode* t, NVNwrapMode* r) { pfnc_nvnSamplerGetWrapMode(sampler, s, t, r); }
inline void nvnSamplerGetLodClamp(const NVNsampler* sampler, float* min, float* max) { pfnc_nvnSamplerGetLodClamp(sampler, min, max); }
inline float nvnSamplerGetLodBias(const NVNsampler* sampler) { return pfnc_nvnSamplerGetLodBias(sampler); }
inline void nvnSamplerGetCompare(const NVNsampler* sampler, NVNcompareMode* mode, NVNcompareFunc* func) { pfnc_nvnSamplerGetCompare(sampler, mode, func); }
inline void nvnSamplerGetBorderColor(const NVNsampler* sampler, float* borderColor) { pfnc_nvnSamplerGetBorderColor(sampler, borderColor); }
inline float nvnSamplerGetMaxAnisotropy(const NVNsampler* sampler) { return pfnc_nvnSamplerGetMaxAnisotropy(sampler); }
inline NVNsamplerReduction nvnSamplerGetReductionFilter(const NVNsampler* sampler) { return pfnc_nvnSamplerGetReductionFilter(sampler); }

// For gfx::Manager::draw and main. The pointers are named after their arguments there: a command
// buffer, a memory pool, an offset and 6 MB given each frame (shader scratch memory), and the
// swap chain's window with the rectangle (0, 0, width, height) of the screen (the crop).
struct NVNmemoryPool;
struct NVNwindow;

typedef void (*PFNNVNCOMMANDBUFFERSETSHADERSCRATCHMEMORYPROC)(NVNcommandBuffer* commandBuffer,
                                                              const NVNmemoryPool* pool, long offset,
                                                              unsigned long size);
typedef void (*PFNNVNWINDOWSETCROPPROC)(NVNwindow* window, int x, int y, int w, int h);

extern PFNNVNCOMMANDBUFFERSETSHADERSCRATCHMEMORYPROC pfnc_nvnCommandBufferSetShaderScratchMemory;  // 0x7102502240
extern PFNNVNWINDOWSETCROPPROC pfnc_nvnWindowSetCrop;  // 0x71025015d8

inline void nvnCommandBufferSetShaderScratchMemory(NVNcommandBuffer* commandBuffer, const NVNmemoryPool* pool,
                                                   long offset, unsigned long size) {
    pfnc_nvnCommandBufferSetShaderScratchMemory(commandBuffer, pool, offset, size);
}
inline void nvnWindowSetCrop(NVNwindow* window, int x, int y, int w, int h) { pfnc_nvnWindowSetCrop(window, x, y, w, h); }

// The colour channels a render target accepts (gfx::DarknessFilter::draw draws the darkness
// models with alpha masked out). The pointers are named after what their arguments do: a state
// reset, a state given a target index and four flags, and the state given to the command buffer;
// not checked against the SDK's table.
struct NVNchannelMaskState {
    char reserved[8];
};
extern void (*pfnc_nvnChannelMaskStateSetDefaults)(NVNchannelMaskState* state);  // 0x7102501c90
extern void (*pfnc_nvnChannelMaskStateSetChannelMask)(NVNchannelMaskState* state, int index, NVNboolean red,
                                                     NVNboolean green, NVNboolean blue, NVNboolean alpha);  // 0x7102501c98
extern void (*pfnc_nvnCommandBufferBindChannelMaskState)(NVNcommandBuffer* commandBuffer,
                                                        const NVNchannelMaskState* state);  // 0x7102501f00
inline void nvnChannelMaskStateSetDefaults(NVNchannelMaskState* state) { pfnc_nvnChannelMaskStateSetDefaults(state); }

// Blend set-up after util::InitializeBlendState (gfx::EffectDrawObj's states): a colour state given a
// target index and an on flag, and a blend state given a target index. Named after their arguments;
// not checked against the SDK's table.
struct NVNcolorState {
    char reserved[4];
};
struct NVNblendState {
    char reserved[8];
};
extern void (*pfnc_nvnColorStateSetBlendEnable)(NVNcolorState* state, int index, NVNboolean enable);  // 0x7102501c60
extern void (*pfnc_nvnBlendStateSetBlendTarget)(NVNblendState* state, int target);                    // 0x7102501be8
inline void nvnColorStateSetBlendEnable(NVNcolorState* state, int index, NVNboolean enable) {
    pfnc_nvnColorStateSetBlendEnable(state, index, enable);
}
inline void nvnBlendStateSetBlendTarget(NVNblendState* state, int target) { pfnc_nvnBlendStateSetBlendTarget(state, target); }
inline void nvnChannelMaskStateSetChannelMask(NVNchannelMaskState* state, int index, NVNboolean red, NVNboolean green,
                                              NVNboolean blue, NVNboolean alpha) {
    pfnc_nvnChannelMaskStateSetChannelMask(state, index, red, green, blue, alpha);
}
inline void nvnCommandBufferBindChannelMaskState(NVNcommandBuffer* commandBuffer, const NVNchannelMaskState* state) {
    pfnc_nvnCommandBufferBindChannelMaskState(commandBuffer, state);
}

// Device and queue set-up (gfx::Manager::initialize). Names are NVN's; the pointers' arguments
// were read off the call sites, their names off the strings main's loader (0x7100200240) looks each pointer up by.
struct NVNqueue;
struct NVNqueueBuilder {
    char reserved[0x40];
};
extern void (*pfnc_nvnDeviceSetDepthMode)(NVNdevice* device, int mode);  // 0x71025013e0 (1: near is zero)
extern void (*pfnc_nvnDeviceGetInteger)(const NVNdevice* device, int pname, int* value);  // 0x7102501398
extern void (*pfnc_nvnQueueBuilderSetDevice)(NVNqueueBuilder* builder, NVNdevice* device);  // 0x7102501470
extern void (*pfnc_nvnQueueBuilderSetDefaults)(NVNqueueBuilder* builder);  // 0x7102501478
extern void (*pfnc_nvnQueueBuilderSetCommandMemorySize)(NVNqueueBuilder* builder, unsigned long size);  // 0x7102501488
extern void (*pfnc_nvnQueueBuilderSetCommandFlushThreshold)(NVNqueueBuilder* builder, unsigned long threshold);  // 0x71025014b0
extern unsigned long (*pfnc_nvnQueueBuilderGetQueueMemorySize)(const NVNqueueBuilder* builder);  // 0x71025014a0
extern void (*pfnc_nvnQueueBuilderSetQueueMemory)(NVNqueueBuilder* builder, void* memory, unsigned long size);  // 0x71025014a8
extern int (*pfnc_nvnQueueInitialize)(NVNqueue* queue, const NVNqueueBuilder* builder);  // 0x7102501508
// Tell the device a colour (RGBA, with the format it is for) or a depth that clears are to be fast for.
extern void (*pfnc_nvnDeviceRegisterFastClearColor)(NVNdevice* device, const float* color, int format);  // 0x71025013e8
extern void (*pfnc_nvnDeviceRegisterFastClearDepth)(NVNdevice* device, float depth);  // 0x7102501400

inline void nvnDeviceSetDepthMode(NVNdevice* device, int mode) { pfnc_nvnDeviceSetDepthMode(device, mode); }
inline void nvnDeviceGetInteger(const NVNdevice* device, int pname, int* value) {
    pfnc_nvnDeviceGetInteger(device, pname, value);
}
inline void nvnQueueBuilderSetDevice(NVNqueueBuilder* builder, NVNdevice* device) {
    pfnc_nvnQueueBuilderSetDevice(builder, device);
}
inline void nvnQueueBuilderSetDefaults(NVNqueueBuilder* builder) { pfnc_nvnQueueBuilderSetDefaults(builder); }
inline void nvnQueueBuilderSetCommandMemorySize(NVNqueueBuilder* builder, unsigned long size) {
    pfnc_nvnQueueBuilderSetCommandMemorySize(builder, size);
}
inline void nvnQueueBuilderSetCommandFlushThreshold(NVNqueueBuilder* builder, unsigned long threshold) {
    pfnc_nvnQueueBuilderSetCommandFlushThreshold(builder, threshold);
}
inline unsigned long nvnQueueBuilderGetQueueMemorySize(const NVNqueueBuilder* builder) {
    return pfnc_nvnQueueBuilderGetQueueMemorySize(builder);
}
inline void nvnQueueBuilderSetQueueMemory(NVNqueueBuilder* builder, void* memory, unsigned long size) {
    pfnc_nvnQueueBuilderSetQueueMemory(builder, memory, size);
}
inline int nvnQueueInitialize(NVNqueue* queue, const NVNqueueBuilder* builder) {
    return pfnc_nvnQueueInitialize(queue, builder);
}
inline void nvnDeviceRegisterFastClearColor(NVNdevice* device, const float* color, int format) {
    pfnc_nvnDeviceRegisterFastClearColor(device, color, format);
}
inline void nvnDeviceRegisterFastClearDepth(NVNdevice* device, float depth) { pfnc_nvnDeviceRegisterFastClearDepth(device, depth); }

struct NVNbuffer;
typedef unsigned long long NVNbufferAddress;
extern int nvnPrivate0;
extern NVNbufferAddress (*pfnc_nvnBufferGetAddress)(const NVNbuffer* buffer);  // 0x71025017a0
extern void (*pfnc_nvnCommandBufferBindUniformBuffer)(NVNcommandBuffer* commandBuffer, int stage, int index,
                                                      NVNbufferAddress buffer, unsigned long size);  // 0x7102501f50
extern void (*pfnc_nvnDepthStencilStateSetDefaults)(NVNdepthStencilState* state);  // 0x7102501da8
extern void (*pfnc_nvnCommandBufferBindDepthStencilState)(NVNcommandBuffer* commandBuffer,
                                                          const NVNdepthStencilState* state);  // 0x7102501f20
extern void (*pfnc_nvnCommandBufferSetStencilValueMask)(NVNcommandBuffer* commandBuffer, NVNface faces,
                                                        int mask);  // 0x7102502100
extern void (*pfnc_nvnCommandBufferSetStencilMask)(NVNcommandBuffer* commandBuffer, NVNface faces,
                                                   int mask);  // 0x7102502108
extern void (*pfnc_nvnCommandBufferSetStencilRef)(NVNcommandBuffer* commandBuffer, NVNface faces,
                                                  int ref);  // 0x7102502110

inline NVNbufferAddress nvnBufferGetAddress(const NVNbuffer* buffer) { return pfnc_nvnBufferGetAddress(buffer); }
inline void nvnCommandBufferBindUniformBuffer(NVNcommandBuffer* commandBuffer, int stage, int index,
                                              NVNbufferAddress buffer, unsigned long size) {
    pfnc_nvnCommandBufferBindUniformBuffer(commandBuffer, stage, index, buffer, size);
}
inline void nvnDepthStencilStateSetDefaults(NVNdepthStencilState* state) {
    pfnc_nvnDepthStencilStateSetDefaults(state);
}
inline void nvnCommandBufferBindDepthStencilState(NVNcommandBuffer* commandBuffer,
                                                 const NVNdepthStencilState* state) {
    pfnc_nvnCommandBufferBindDepthStencilState(commandBuffer, state);
}
inline void nvnCommandBufferSetStencilValueMask(NVNcommandBuffer* commandBuffer, NVNface faces, int mask) {
    pfnc_nvnCommandBufferSetStencilValueMask(commandBuffer, faces, mask);
}
inline void nvnCommandBufferSetStencilMask(NVNcommandBuffer* commandBuffer, NVNface faces, int mask) {
    pfnc_nvnCommandBufferSetStencilMask(commandBuffer, faces, mask);
}
inline void nvnCommandBufferSetStencilRef(NVNcommandBuffer* commandBuffer, NVNface faces, int ref) {
    pfnc_nvnCommandBufferSetStencilRef(commandBuffer, faces, ref);
}

}  // extern "C"
