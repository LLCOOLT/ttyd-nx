#pragma once

// nn::vfx::System from NintendoWare's effect runtime (statically linked into main): only the
// draw-path callbacks the game sets are declared. Names follow the runtime's public API.

#include "nn/gfx/gfx_CommandBuffer.h"
#include "types.h"

namespace nn {
namespace vfx {

class Emitter;
class Handle;

// One of the eight draw-path callback slots.
enum DrawPathCallbackId {
    DrawPathCallbackId_1 = 0,
    DrawPathCallbackId_2 = 1,
    DrawPathCallbackId_3 = 2,
    DrawPathCallbackId_4 = 3,
    DrawPathCallbackId_5 = 4,
    DrawPathCallbackId_6 = 5,
    DrawPathCallbackId_7 = 6,
    DrawPathCallbackId_8 = 7,
    DrawPathCallbackId_MaxCallbackIdCount = 8,
};

// A mask of draw paths (bit n is draw path n).
typedef u32 DrawPathFlag;

// What a draw-path callback is given before the emitters of its path are drawn.
struct RenderStateSetArg {
    nn::gfx::CommandBuffer* pCommandBuffer;  // 0x00
    Emitter* pEmitter;                       // 0x08
    s32 shaderType;                          // 0x10
    void* pUserParam;                        // 0x18
};

typedef void (*DrawPathRenderStateSetCallback)(RenderStateSetArg& arg);

class System {
public:
    // The id of the emitter set called `name` in resource `resourceId`, or -1 (0x71001dfd24).
    s32 SearchEmitterSetId(const char* name, s32 resourceId) const;
    // Creates emitter set `emitterSetId` of resource `resourceId` in group `groupId` and points
    // `handle` at it; false when it could not (0x71001dedd0).
    bool CreateEmitterSetId(Handle* handle, s32 emitterSetId, s32 resourceId, s32 groupId, void*,
                            bool);
    // Sets the callback of slot `id` and the draw paths it applies to (0x71001dfd44).
    void SetDrawPathRenderStateSetCallback(DrawPathCallbackId id, DrawPathFlag flag,
                                           DrawPathRenderStateSetCallback callback);
    // Runs the compute pass of the stream-out emitters (calculation type 2) of the draw paths in
    // `flag`, then invalidates the shader memory (0x71001dfe98; the name is ours, not the SDK's).
    void DispatchStreamOutEmitters(nn::gfx::CommandBuffer* pCommandBuffer, void* pUserParam, DrawPathFlag flag);
};

}  // namespace vfx
}  // namespace nn
