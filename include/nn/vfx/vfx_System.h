#pragma once

// nn::vfx::System from NintendoWare's effect runtime (statically linked into main): only the
// draw-path callbacks the game sets are declared. For the names see docs/NAME_PROVENANCE.md.

#include "nn/gfx/gfx_CommandBuffer.h"
#include "nn/gfx/gfx_GpuAddress.h"
#include "nn/gfx/gfx_Texture.h"
#include "nn/util/util_MathTypes.h"
#include "types.h"

namespace nn {
namespace vfx {

class Emitter;
class Handle;

// One of the eight draw-path callback slots.
enum DrawPathCallbackId {
    DrawPathCallbackId_7 = 6,
};

// A mask of draw paths (bit n is draw path n).
typedef u32 DrawPathFlag;

// What a draw-path callback is given before the emitters of its path are drawn.
namespace detail {

// The runtime's per-frame GPU buffer (only what eft's custom shader callback calls).
class TemporaryBuffer {
public:
    // Space of `size` bytes for this frame, its GPU address in `*pOutAddress`; null when the
    // buffer is not set up or `size` is 0 (0x71001e73e4).
    void* Map(nn::gfx::GpuAddress* pOutAddress, size_t size);
};

// An emitter's compiled shader (only what eft's custom shader callback calls).
class Shader {
public:
    // Binds `address` as custom uniform block `id` of the vertex and pixel stages, where the
    // shader has one (0x71001d67ec).
    bool BindCustomUniformBlock(nn::gfx::CommandBuffer* pCommandBuffer, u32 id,
                                const nn::gfx::GpuAddress* address, size_t size);
};

}  // namespace detail

// What the draw of an emitter passes down (only the temporary buffer is laid out).
struct DrawParameterArg {
    u8 pad_00[0x30];
    detail::TemporaryBuffer* pTemporaryBuffer;  // 0x30
};
static_assert(offsetof(DrawParameterArg, pTemporaryBuffer) == 0x30, "DrawParameterArg layout");

struct RenderStateSetArg {
    nn::gfx::CommandBuffer* pCommandBuffer;  // 0x00
    Emitter* pEmitter;                       // 0x08
    s32 shaderType;                          // 0x10
    void* pUserParam;                        // 0x18
    void* pad_20;                            // 0x20
    DrawParameterArg* pDrawParameterArg;     // 0x28

    // The emitter's shader of this draw's type; null for type 3 (0x71001c0174).
    detail::Shader* GetShader();
};
static_assert(sizeof(RenderStateSetArg) == 0x30, "RenderStateSetArg layout");
static_assert(offsetof(RenderStateSetArg, pDrawParameterArg) == 0x28, "RenderStateSetArg layout");

typedef void (*DrawPathRenderStateSetCallback)(RenderStateSetArg& arg);

// What the custom action callbacks of an emitter are given (only what eft's light callbacks read
// is laid out).
struct EmitterPostCalcArg {
    Emitter* pEmitter;  // 0x00
};
struct ParticleEmitArg {
    void* pUserData;    // 0x00: the particle's user data, set by the callback
    u8 pad_08[0x10 - 0x08];
    Emitter* pEmitter;  // 0x10
};
static_assert(sizeof(ParticleEmitArg) == 0x18, "ParticleEmitArg layout");
static_assert(offsetof(ParticleEmitArg, pEmitter) == 0x10, "ParticleEmitArg layout");
struct ParticleRemoveArg {
    void* pUserData;    // 0x00
    u8 pad_08[0x10 - 0x08];
    Emitter* pEmitter;  // 0x10
};
static_assert(sizeof(ParticleRemoveArg) == 0x18, "ParticleRemoveArg layout");
static_assert(offsetof(ParticleRemoveArg, pEmitter) == 0x10, "ParticleRemoveArg layout");
struct ParticleCalcArg {
    void* pUserData;    // 0x00
    u8 pad_08[0x10 - 0x08];
    Emitter* pEmitter;  // 0x10
    f32 m_018;          // 0x18: particle frame
    f32 m_01c;          // 0x1c: particle life
    s32 particleIndex;  // 0x20: index into the emitter's particle arrays
    u32 pad_24;
};
static_assert(sizeof(ParticleCalcArg) == 0x28, "ParticleCalcArg layout");
static_assert(offsetof(ParticleCalcArg, particleIndex) == 0x20, "ParticleCalcArg layout");
// What the custom field callback is given.
struct CustomFieldArg {
    void* pParticle;    // 0x00
    Emitter* pEmitter;  // 0x08
};
static_assert(sizeof(CustomFieldArg) == 0x10, "CustomFieldArg layout");
static_assert(offsetof(CustomFieldArg, pEmitter) == 0x8, "CustomFieldArg layout");

// The callbacks of one custom action or custom shader slot (0x58 bytes, eleven pointers). The game
// sets the ones it uses and leaves the rest null; only those are named. Slot 0 holds a function
// that returns true (0x71001c01a0) in every set.
typedef bool (*ParticleEmitCallback)(ParticleEmitArg& arg);
typedef bool (*ParticleRemoveCallback)(ParticleRemoveArg& arg);
typedef void (*ParticleCalcCallback)(ParticleCalcArg& arg);
typedef void (*EmitterPostCalcCallback)(EmitterPostCalcArg& arg);
typedef bool (*RenderStateSetCallback)(RenderStateSetArg& arg);
typedef bool (*CustomFieldCalcCallback)(CustomFieldArg& arg);
bool CallbackReturnsTrue(void* arg);  // 0x71001c01a0

struct CallbackSet {
    // All empty; System::SetCallback fills slot 0.
    CallbackSet() : m_Default(nullptr), m_Slot1(nullptr), m_Slot2(nullptr),
                    m_Slot3(nullptr), m_EmitterPostCalc(nullptr), m_Slot5(nullptr), m_Slot6(nullptr),
                    m_ParticleEmit(nullptr), m_ParticleRemove(nullptr), m_ParticleCalc(nullptr),
                    m_RenderStateSetOrCustomField(nullptr) {}

    void* m_Default;                          // 0x00
    void* m_Slot1;                            // 0x08
    void* m_Slot2;                            // 0x10
    void* m_Slot3;                            // 0x18
    EmitterPostCalcCallback m_EmitterPostCalc;  // 0x20
    void* m_Slot5;                            // 0x28
    void* m_Slot6;                            // 0x30
    ParticleEmitCallback m_ParticleEmit;      // 0x38
    ParticleRemoveCallback m_ParticleRemove;  // 0x40
    ParticleCalcCallback m_ParticleCalc;      // 0x48
    // The render state callback of a custom shader slot, or the custom field callback of the last.
    void* m_RenderStateSetOrCustomField;      // 0x50
};

// The callback slots the game fills: the custom actions use 0-4, the custom shaders 9-15.
enum CallbackId {
    CallbackId_CustomAction1 = 0,
    CallbackId_CustomAction2 = 1,
    CallbackId_CustomAction3 = 2,
    CallbackId_CustomAction4 = 3,
    CallbackId_CustomAction5 = 4,
    CallbackId_CustomShader2 = 9,
    CallbackId_CustomShader3 = 10,
    CallbackId_CustomShader4 = 11,
    CallbackId_CustomShader5 = 12,
    CallbackId_CustomShader6 = 13,
    CallbackId_CustomShader7 = 14,
    CallbackId_CustomShader8 = 15,
    CallbackId_Max = 16,
};

// What the system is created with (0x58 bytes at eft::Manager +0x8). The setters are inline in the
// SDK; the member names follow them.
class Heap;

class Config {
public:
    Config()
        : m_pGfxDevice(nullptr),
          m_pSystemHeap(nullptr),
          m_pDynamicHeap(nullptr),
          m_EmitterCount(0x40),
          m_EmitterSetCount(0x20),
          m_ResourceCount(0x20),
          m_StripeCount(0x20),
          m_SuperStripeCount(8),
          m_GpuBufferAlignment(0x10000),
          m_ProcessingCount(0),
          m_DoubleBufferSize(0x400),
          m_GroupCount(1),
          m_IsEnableDoubleBuffer(true),
          m_IsEnableComputeShaderBatchProcess(false),
          m_GpuBufferSize(0x100000) {
        pad_44[0] = 0;
        pad_4c[0] = 0;
        pad_4e[0] = 0;
    }
    virtual ~Config() {}

    void SetGfxDevice(nn::gfx::Device* device) { m_pGfxDevice = device; }
    void SetEffectHeap(Heap* heap) { m_pSystemHeap = heap; }
    void SetEffectDynamicHeap(Heap* heap) { m_pDynamicHeap = heap; }
    void SetEmitterCount(s32 count) { m_EmitterCount = count; }
    void SetEmitterSetCount(s32 count) { m_EmitterSetCount = count; }
    void SetResourceCount(s32 count) { m_ResourceCount = count; }
    void SetStripeCount(s32 count) { m_StripeCount = count; }
    void SetSuperStripeCount(s32 count) { m_SuperStripeCount = count; }
    void SetGpuBufferSize(size_t size) { m_GpuBufferSize = size; }
    void SetEnableComputeShaderBatchProcess(bool enable) { m_IsEnableComputeShaderBatchProcess = enable; }

    nn::gfx::Device* m_pGfxDevice;  // 0x08
    Heap* m_pSystemHeap;            // 0x10
    Heap* m_pDynamicHeap;           // 0x18
    s32 m_EmitterCount;             // 0x20
    s32 m_EmitterSetCount;          // 0x24
    s32 m_ResourceCount;            // 0x28
    s32 m_StripeCount;              // 0x2c
    s32 m_SuperStripeCount;         // 0x30
    u8 pad_34[0x38 - 0x34];
    s32 m_GpuBufferAlignment;       // 0x38
    s32 m_ProcessingCount;          // 0x3c
    s32 m_DoubleBufferSize;         // 0x40
    u8 pad_44[0x48 - 0x44];         // a byte at 0x44, cleared
    s32 m_GroupCount;               // 0x48
    u8 pad_4c[1];                   // cleared
    bool m_IsEnableDoubleBuffer;    // 0x4d
    u8 pad_4e[1];                   // cleared
    bool m_IsEnableComputeShaderBatchProcess;  // 0x4f
    size_t m_GpuBufferSize;         // 0x50
};
static_assert(sizeof(Config) == 0x58, "Config layout");
static_assert(offsetof(Config, m_SuperStripeCount) == 0x30, "Config layout");
static_assert(offsetof(Config, m_GpuBufferSize) == 0x50, "Config layout");

// The camera the system draws with (built on the stack by eft::Manager::setCamera).
struct ViewParam {
    // The view, projection and view-projection matrices, the eye and the near and far planes
    // (inlined in main).
    void Set(const nn::util::MatrixRowMajor4x3fType& viewMatrix, const nn::util::MatrixRowMajor4x4fType& projMatrix,
             const nn::util::Vector3fType& eyePos, f32 nearZ, f32 farZ) {
        float32x4_t r0 = vsetq_lane_f32(0.0f, viewMatrix._m.val[0], 3);
        float32x4_t r1 = vsetq_lane_f32(0.0f, viewMatrix._m.val[1], 3);
        float32x4_t r2 = vsetq_lane_f32(0.0f, viewMatrix._m.val[2], 3);
        float32x4_t r3 = vsetq_lane_f32(1.0f, viewMatrix._m.val[3], 3);

        float32x4x2_t xz = vzipq_f32(r0, r2);
        float32x4x2_t yw = vzipq_f32(r1, r3);
        float32x4x2_t c01 = vzipq_f32(xz.val[0], yw.val[0]);
        float32x4x2_t c23 = vzipq_f32(xz.val[1], yw.val[1]);

        m_ViewMtxCol._m.val[0] = c01.val[0];
        m_ViewMtxCol._m.val[1] = c01.val[1];
        m_ViewMtxCol._m.val[2] = c23.val[0];
        m_ViewMtxCol._m.val[3] = c23.val[1];

        float32x4x2_t pxz = vzipq_f32(projMatrix._m.val[0], projMatrix._m.val[2]);
        float32x4x2_t pyw = vzipq_f32(projMatrix._m.val[1], projMatrix._m.val[3]);
        float32x2x2_t pc0 = {{vget_low_f32(pxz.val[0]), vget_low_f32(pyw.val[0])}};
        float32x2x2_t pc1 = {{vget_high_f32(pxz.val[0]), vget_high_f32(pyw.val[0])}};
        float32x2x2_t pc2 = {{vget_low_f32(pxz.val[1]), vget_low_f32(pyw.val[1])}};
        float32x2x2_t pc3 = {{vget_high_f32(pxz.val[1]), vget_high_f32(pyw.val[1])}};
        vst2_f32(m_ProjMtxCol.m[0], pc0);
        vst2_f32(m_ProjMtxCol.m[1], pc1);
        vst2_f32(m_ProjMtxCol.m[2], pc2);
        vst2_f32(m_ProjMtxCol.m[3], pc3);

        float32x4x4_t projCol = {{
            vcombine_f32(pc0.val[0], pc0.val[1]),
            vcombine_f32(pc1.val[0], pc1.val[1]),
            vcombine_f32(pc2.val[0], pc2.val[1]),
            vcombine_f32(pc3.val[0], pc3.val[1]),
        }};
        m_ViewProjMtxCol._m = nn::util::neon::MatrixMultiply4x4(projCol, m_ViewMtxCol._m);

        m_ViewMtx._m.val[0] = viewMatrix._m.val[0];
        m_ViewMtx._m.val[1] = viewMatrix._m.val[1];
        m_ViewMtx._m.val[2] = r2;
        m_ViewMtx._m.val[3] = {0.0f, 0.0f, 0.0f, 1.0f};

        m_LookAt.x = vgetq_lane_f32(viewMatrix._m.val[0], 2);
        m_LookAt.y = vgetq_lane_f32(viewMatrix._m.val[1], 2);
        m_LookAt.z = vgetq_lane_f32(viewMatrix._m.val[2], 2);
        m_LookAt.w = 0.0f;

        nn::util::VectorStore(reinterpret_cast<nn::util::Float3*>(&m_EyePos), eyePos);
        m_EyePos.w = 0.0f;

        m_NearZ = nearZ;
        m_FarZ = farZ;
        m_NearFarProduct = nearZ * farZ;
        m_FarMinusNear = farZ - nearZ;
        m_Unk130 = 1.0f;
        m_Unk134 = 1.0f;
        m_Unk138 = 0.0001f;
    }

    nn::util::MatrixRowMajor4x4fType m_ViewMtxCol;      // 0x00
    nn::util::FloatColumnMajor4x4 m_ProjMtxCol;         // 0x40
    nn::util::MatrixRowMajor4x4fType m_ViewProjMtxCol;  // 0x80
    nn::util::MatrixRowMajor4x4fType m_ViewMtx;         // 0xc0
    nn::util::Float4 m_LookAt;                          // 0x100
    nn::util::Float4 m_EyePos;                          // 0x110
    f32 m_NearZ;                                        // 0x120
    f32 m_FarZ;                                         // 0x124
    f32 m_NearFarProduct;                               // 0x128
    f32 m_FarMinusNear;                                 // 0x12c
    f32 m_Unk130;                                       // 0x130
    f32 m_Unk134;                                       // 0x134
    f32 m_Unk138;                                       // 0x138
    u32 m_Unk13c;                                       // 0x13c
};
static_assert(sizeof(ViewParam) == 0x140, "ViewParam layout");
static_assert(offsetof(ViewParam, m_EyePos) == 0x110, "ViewParam layout");
static_assert(offsetof(ViewParam, m_FarMinusNear) == 0x12c, "ViewParam layout");

// What the emitter culling callback is given.
struct EmitterCalcLodArg {
    Emitter* pEmitter;  // 0x00
};
static_assert(sizeof(EmitterCalcLodArg) == 0x8, "EmitterCalcLodArg layout");

typedef bool (*EmitterCalcLodCallback)(void* arg);
typedef bool (*RegisterTextureViewSlot)(nn::gfx::DescriptorSlot* slot,
                                        const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view, void* userData);
typedef bool (*RegisterSamplerSlot)(nn::gfx::DescriptorSlot* slot, const nn::gfx::Sampler& sampler, void* userData);
typedef void (*UnregisterTextureViewSlot)(nn::gfx::DescriptorSlot* slot,
                                          const nn::gfx::TTextureView<nn::gfx::DefaultApi>& view, void* userData);

// A resource (.ptcl) entered into the system. Only what the game calls is declared.
class Resource {
public:
    // Hands the views of the resource's textures to `callback` for descriptor slots, or takes them
    // back (0x71001d4958, 0x71001d4c64).
    void RegisterTextureViewToDescriptorPool(RegisterTextureViewSlot callback, void* userData);
    void UnregisterTextureViewFromDescriptorPool(UnregisterTextureViewSlot callback, void* userData);

    u8 pad_00[0x09];
    bool m_IsSetup;  // 0x09
};
static_assert(offsetof(Resource, m_IsSetup) == 0x9, "Resource layout");

// Whether Calculate swaps the emitters' GPU buffers (the values are not known).
enum BufferSwapMode {
    BufferSwapMode_Swap = 1,
};

// The draw paths each group's emitters use, per processing block (the SDK's names are not known;
// EffectDrawObj::draw 0x7100256cf0 inlines the scans of System::IsHas*Emitter over them).
struct ProcessingFlags {
    u8 pad_00[0x08];
    DrawPathFlag m_RenderingFlags[64];     // 0x008: per group
    u8 pad_108[0x7a8 - 0x108];
    s64 m_CustomShaderUserParam;  // 0x7a8
    s64 m_CustomActionUserParam;  // 0x7b0
    DrawPathFlag m_CustomShaderFlags[64];  // 0x7b8: per group
    DrawPathFlag m_CustomActionFlags[64];  // 0x8b8: per group
    u8 pad_9b8[0x9e8 - 0x9b8];
};
static_assert(sizeof(ProcessingFlags) == 0x9e8, "ProcessingFlags size");

struct ProcessingFlagList {
    u8 pad_00[0x08];
    s32 m_Count;                 // 0x08
    ProcessingFlags* m_pItems;   // 0x10
};
static_assert(sizeof(ProcessingFlagList) == 0x18, "ProcessingFlagList layout");
static_assert(offsetof(ProcessingFlagList, m_pItems) == 0x10, "ProcessingFlagList layout");

class System {
public:
    // The system's lifetime and frame (library functions, not counted).
    explicit System(const Config& config);  // 0x71001dd970
    virtual ~System();
    void RegisterTextureViewToDescriptorPool(RegisterTextureViewSlot callback, void* userData);  // 0x71001e0408
    void RegisterSamplerToDescriptorPool(RegisterSamplerSlot callback, void* userData);          // 0x71001e0414
    void SetEmitterCalcLodCallback(EmitterCalcLodCallback callback) { m_EmitterCalcLodCallback = callback; }
    void BeginFrame();                                                   // 0x71001df034
    void Calculate(s32 groupId, f32 frameRate, bool swapBuffer);         // 0x71001df534
    void SetViewParam(s32 processingIndex, const ViewParam* viewParam);  // 0x71001df598
    void Draw(s32 processingIndex, nn::gfx::CommandBuffer* pCommandBuffer, s32 groupId, DrawPathFlag flag,
              bool doComputeShaderProcess, bool doDraw, void* pUserParam);  // 0x71001df63c
    void AddSortBuffer(s32 processingIndex, s32 groupId, DrawPathFlag flag);  // 0x71001df8ec
    void DrawSortBuffer(s32 processingIndex, nn::gfx::CommandBuffer* pCommandBuffer, bool doDraw,
                        void* pUserParam);  // 0x71001dfa14
    // Whether an emitter of group `groupId` draws in, uses a custom shader in, or runs a custom
    // action in a draw path of `flag` (inlined in main: a scan of the per-thread flags).
    bool IsHasRenderingEmitter(s32 groupId, DrawPathFlag flag) const {
        for (s32 i = 0; i < m_ProcessingCount; i++) {
            if (m_pProcessingFlags[i].m_RenderingFlags[groupId] & flag) {
                return true;
            }
        }
        return false;
    }
    bool IsHasCustomShaderEmitter(s32 groupId, DrawPathFlag flag) const {
        for (s32 i = 0; i < m_ProcessingCount; i++) {
            if (m_pProcessingFlags[i].m_CustomShaderFlags[groupId] & flag) {
                return true;
            }
        }
        return false;
    }
    bool IsHasCustomActionEmitter(s32 groupId, DrawPathFlag flag) const {
        for (s32 i = 0; i < m_ProcessingCount; i++) {
            if (m_pProcessingFlags[i].m_CustomActionFlags[groupId] & flag) {
                return true;
            }
        }
        return false;
    }

    // Sets the callbacks of slot `id` (inlined in main), with CallbackReturnsTrue as slot 0.
    void SetCallback(CallbackId id, CallbackSet callbacks) {
        m_IsCallbackSet[id] = true;
        m_CallbackSets[id] = callbacks;
        m_CallbackSets[id].m_Default = reinterpret_cast<void*>(CallbackReturnsTrue);
    }

    // The layout between is not mapped: only these members are named.
        s32 m_ProcessingCount;               // 0x08
    ProcessingFlags* m_pProcessingFlags;  // 0x10: one per processing index
    u8 pad_18[0x35 - 0x18];
    bool m_HasStreamOutEmitter;  // 0x35
    u8 pad_36[0x68 - 0x36];
    u8 pad_68[0x70 - 0x68];
    u8 pad_70[0x98 - 0x70];
    Resource** m_pResources;     // 0x98
    u8 pad_a0[0x7a8 - 0xa0];
    u8 pad_7a8[0x8c8 - 0x7a8];
    bool m_IsCallbackSet[CallbackId_Max];  // 0x8c8
    u8 pad_8d8[0x8e0 - 0x8d8];
    CallbackSet m_CallbackSets[CallbackId_Max];  // 0x8e0
    u8 pad_e60[0x11f8 - 0xe60];
    EmitterCalcLodCallback m_EmitterCalcLodCallback;  // 0x11f8
    u8 pad_1200[0x1708 - 0x1200];

    // Enters the resource binary `binary` as resource `resourceId` (0x71001de9c8) and takes it out
    // again (0x71001de94c).
    bool EntryResource(Heap* heap, void* binary, s32 resourceId, bool delayCompile, Resource* residentResource);
    void ClearResource(Heap* heap, s32 resourceId);
    // Resource `resourceId`, or null while it is not set up (inlined in main: the resource array
    // at 0x98 and the resource's flag at 0x09).
    Resource* GetResource(s32 resourceId) const {
        Resource* resource = m_pResources[resourceId];
        return resource->m_IsSetup ? resource : nullptr;
    }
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
    // 0x71001df534 and 0x71001dfccc (the eft manager's frame).
    void Calculate(s32 groupId, f32 frameRate, BufferSwapMode mode);
    void SwapBuffer();
};

static_assert(sizeof(CallbackSet) == 0x58, "");
static_assert(sizeof(System) == 0x1708, "");

}  // namespace vfx
}  // namespace nn
