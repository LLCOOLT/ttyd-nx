#pragma once

// nn::gfx pipeline state objects, samplers and buffers from the NintendoSDK (NVN build, statically
// linked into main). Only what the game calls is declared; sizes are inferred from where the game
// keeps them (each Finalize clears the object's last state byte).

#include <stddef.h>

#include "nn/gfx/gfx_Enum.h"
#include "nn/gfx/gfx_GpuAddress.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

struct NVNbuffer;
struct NVNpolygonState;

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice;
template <class TTarget>
class TMemoryPool;
template <class TTarget>
class TShader;
class ViewportScissorStateInfo;

// One vertex attribute of a vertex state (0x28 bytes; the offsets are those of the setters
// inlined into gfx::util::VertexLayout::initialize, 0x710025185c).
class VertexAttributeStateInfo {
public:
    void SetDefault();  // 0x71001fddc4
    void SetShaderSlot(int slot) { m_ShaderSlot = static_cast<s16>(slot); }
    void SetBufferIndex(int index) { m_BufferIndex = static_cast<u16>(index); }
    void SetOffset(ptrdiff_t offset) { m_Offset = static_cast<u32>(offset); }
    void SetFormat(AttributeFormat format) { m_Format = format; }

private:
    u8 m_SemanticIndex;   // 0x00
    u8 m_Reserved01;
    s16 m_ShaderSlot;     // 0x02
    u16 m_BufferIndex;    // 0x04
    u8 m_Reserved06[2];
    u32 m_Offset;         // 0x08
    u32 m_Format;         // 0x0c
    const char* m_pName;  // 0x10
    u8 m_Reserved18[0x28 - 0x18];
};
static_assert(sizeof(VertexAttributeStateInfo) == 0x28, "VertexAttributeStateInfo layout");

// One vertex buffer of a vertex state (0x10 bytes): its stride.
class VertexBufferStateInfo {
public:
    void SetDefault();  // 0x71001fddd8
    void SetStride(ptrdiff_t stride) { m_Stride = static_cast<s32>(stride); }

private:
    s32 m_Stride;   // 0x00
    u32 m_Divisor;  // 0x04
    u8 m_Reserved08[0x10 - 0x08];
};
static_assert(sizeof(VertexBufferStateInfo) == 0x10, "VertexBufferStateInfo layout");

// What a vertex state is made from (0x30 bytes): the attribute and buffer arrays.
class VertexStateInfo {
public:
    void SetDefault();  // 0x71001fdde0
    void SetVertexAttributeStateInfoArray(const VertexAttributeStateInfo* attributes, int count) {
        m_pAttributeArray = attributes;
        m_AttributeCount = static_cast<u16>(count);
    }
    void SetVertexBufferStateInfoArray(const VertexBufferStateInfo* buffers, int count) {
        m_BufferCount = static_cast<u16>(count);
        m_pBufferArray = buffers;
    }

private:
    u16 m_AttributeCount;                         // 0x00
    u16 m_BufferCount;                            // 0x02
    u8 m_Reserved04[0x08 - 0x04];
    const VertexAttributeStateInfo* m_pAttributeArray;  // 0x08
    const VertexBufferStateInfo* m_pBufferArray;        // 0x10
    u8 m_Reserved18[0x30 - 0x18];
};
static_assert(sizeof(VertexStateInfo) == 0x30, "VertexStateInfo layout");

enum FillMode {
    FillMode_Solid = 2,
};

enum FrontFace {
};

enum CullMode {
    CullMode_None = 0,
    CullMode_Front = 1,
    CullMode_Back = 2,
};

enum PrimitiveTopologyType {
    PrimitiveTopologyType_Triangle = 3,
};

enum BlendFactor {
    BlendFactor_Zero = 0,
    BlendFactor_One = 1,
    BlendFactor_SourceColor = 2,
    BlendFactor_SourceAlpha = 6,
    BlendFactor_OneMinusSourceAlpha = 7,
    BlendFactor_OneMinusDestinationAlpha = 9,
    BlendFactor_ConstantColor = 10,
};

enum BlendFunction {
    BlendFunction_Add = 0,
    BlendFunction_ReverseSubtract = 2,
    BlendFunction_Min = 3,
    BlendFunction_Max = 4,
};

enum ChannelMask {
    ChannelMask_Red = 1 << 0,
    ChannelMask_Green = 1 << 1,
    ChannelMask_Blue = 1 << 2,
    ChannelMask_Alpha = 1 << 3,
    ChannelMask_All = 0xf,
};

// One render target's blending (its name is in main's lambda RTTI); only the alpha blending is
// mapped.
class BlendTargetStateInfo {
public:
    void SetSourceAlphaBlendFactor(BlendFactor value) { m_SourceAlphaBlendFactor = value; }
    void SetDestinationAlphaBlendFactor(BlendFactor value) { m_DestinationAlphaBlendFactor = value; }
    void SetAlphaBlendFunction(BlendFunction value) { m_AlphaBlendFunction = value; }
    void SetChannelMask(int value) { m_ChannelMask = value; }
    // No blending, every channel written (0x71001fdd30).
    void SetDefault();
    // The flag and the colour blending are the first four bytes: bit 0 of the flag enables
    // blending, then the source factor, the destination factor and the function.
    void SetBlendEnabled(bool value) { m_Reserved0[0] = value ? (m_Reserved0[0] | 1) : (m_Reserved0[0] & ~1); }
    void SetSourceColorBlendFactor(BlendFactor value) { m_Reserved0[1] = value; }
    void SetDestinationColorBlendFactor(BlendFactor value) { m_Reserved0[2] = value; }
    void SetColorBlendFunction(BlendFunction value) { m_Reserved0[3] = value; }

private:
    u8 m_Reserved0[4];                  // the flag and the colour blending
    u8 m_SourceAlphaBlendFactor;        // 0x04
    u8 m_DestinationAlphaBlendFactor;   // 0x05
    u8 m_AlphaBlendFunction;            // 0x06
    u8 m_ChannelMask;                   // 0x07: ChannelMask bits
    u8 m_Reserved8[0x20 - 0x08];        // reserved space
};

class RasterizerStateInfo {
public:
    enum Flag {
        Flag_DepthClipEnable = 1 << 2,
        Flag_ScissorEnable = 1 << 3,
    };

    // Solid, counter-clockwise front faces, back faces culled, triangles (0x71001fdcec).
    void SetDefault();

    void SetFillMode(FillMode value) { m_FillMode = value; }
    void SetFrontFace(FrontFace value) { m_FrontFace = value; }
    void SetCullMode(CullMode value) { m_CullMode = value; }
    void SetPrimitiveTopologyType(PrimitiveTopologyType value) { m_PrimitiveTopologyType = value; }
    void SetDepthClipEnabled(bool value) { SetFlag(Flag_DepthClipEnable, value); }
    void SetScissorEnabled(bool value) { SetFlag(Flag_ScissorEnable, value); }

private:
    void SetFlag(u16 flag, bool value) { m_Flag = value ? (m_Flag | flag) : (m_Flag & ~flag); }

    u8 m_FillMode;               // 0x00
    u8 m_FrontFace;              // 0x01
    u8 m_CullMode;               // 0x02
    u8 m_PrimitiveTopologyType;  // 0x03
    u16 m_Flag;                  // 0x04
    u8 m_Reserved6[0x40 - 0x06];  // the depth bias, the multisample state and reserved space
};
static_assert(sizeof(RasterizerStateInfo) == 0x40, "RasterizerStateInfo layout");

// How the render targets blend: the target descriptions and their number.
class BlendStateInfo {
public:
    // No targets (0x71001fdd58).
    void SetDefault();
    void SetBlendTargetStateInfoArray(const BlendTargetStateInfo* targets, int count) {
        m_BlendTargetCount = count;
        m_pBlendTargetStateInfoArray = targets;
    }
    void SetIndependentBlendEnabled(bool value) {
        m_Flag = value ? (m_Flag | Flag_IndependentBlendEnable) : (m_Flag & ~Flag_IndependentBlendEnable);
    }
    void SetLogicOperationEnabled(bool value) {
        m_Flag = value ? (m_Flag | Flag_LogicOperationEnable) : (m_Flag & ~Flag_LogicOperationEnable);
    }
    void SetLogicOperation(int value) { m_LogicOperation = value; }
    void SetBlendConstant(float r, float g, float b, float a) {
        m_BlendConstant[0] = r;
        m_BlendConstant[1] = g;
        m_BlendConstant[2] = b;
        m_BlendConstant[3] = a;
    }

    // m_Flag bits.
    enum Flag : u16 {
        Flag_IndependentBlendEnable = 1 << 2,
        Flag_LogicOperationEnable = 1 << 3,
    };
    // The logic operation that sets every bit.
    static const int LogicOperation_Set = 15;

private:
    u8 m_BlendTargetCount;      // 0x00
    u8 m_LogicOperation;        // 0x01
    u16 m_Flag;                 // 0x02
    float m_BlendConstant[4];   // 0x04
    u8 m_Reserved14[0x18 - 0x14];
    const BlendTargetStateInfo* m_pBlendTargetStateInfoArray;  // 0x18
    u8 m_Reserved20[0x30 - 0x20];
};
static_assert(sizeof(BlendStateInfo) == 0x30, "BlendStateInfo layout");

namespace detail {
template <class TTarget>
class DeviceImpl;
// The implementation class that TBlendState derives from.
template <class TTarget>
class BlendStateImpl {
public:
    BlendStateImpl();   // 0x7100205cd8
    ~BlendStateImpl();  // 0x7100205ce8

    // The size of the memory a state built from `info` needs (0x7100205ccc).
    static size_t GetRequiredMemorySize(const BlendStateInfo& info);
    // Gives the state the memory for its target descriptions (0x7100205cec).
    void SetMemory(void* memory, size_t size);
    // The memory the state's target descriptions were given (0x7100205cf8).
    void* GetMemory();
    void Initialize(DeviceImpl<TTarget>* device, const BlendStateInfo& info);  // 0x7100205d00
    void Finalize(DeviceImpl<TTarget>* device);                                // 0x7100205f08

private:
    alignas(8) u8 m_Storage[0x28];
};
}  // namespace detail

template <class TTarget>
class TBlendState : public detail::BlendStateImpl<TTarget> {
    typedef detail::BlendStateImpl<TTarget> Impl;

public:
    TBlendState() {}

    static size_t GetRequiredMemorySize(const BlendStateInfo& info) { return Impl::GetRequiredMemorySize(info); }
    void SetMemory(void* memory, size_t size) { Impl::SetMemory(memory, size); }
    void* GetMemory() { return Impl::GetMemory(); }
    void Initialize(TDevice<TTarget>* device, const BlendStateInfo& info) {
        Impl::Initialize(reinterpret_cast<detail::DeviceImpl<TTarget>*>(device), info);
    }
    void Finalize(TDevice<TTarget>* device) {
        Impl::Finalize(reinterpret_cast<detail::DeviceImpl<TTarget>*>(device));
    }
};

namespace detail {
// The implementation class that TRasterizerState derives from.
template <class TTarget>
class RasterizerStateImpl {
public:
    RasterizerStateImpl();   // 0x7100205b00
    ~RasterizerStateImpl();  // 0x7100205b10

    void Initialize(DeviceImpl<TTarget>* device, const RasterizerStateInfo& info);  // 0x7100205b14
    void Finalize(DeviceImpl<TTarget>* device);                                     // 0x7100205cc4

protected:
    u8 m_Storage[0x30];
};
}  // namespace detail

template <class TTarget>
class TRasterizerState : public detail::RasterizerStateImpl<TTarget> {
    typedef detail::RasterizerStateImpl<TTarget> Impl;

public:
    TRasterizerState() {}

    void Initialize(TDevice<TTarget>* device, const RasterizerStateInfo& info) {
        Impl::Initialize(reinterpret_cast<detail::DeviceImpl<TTarget>*>(device), info);
    }
    void Finalize(TDevice<TTarget>* device) {
        Impl::Finalize(reinterpret_cast<detail::DeviceImpl<TTarget>*>(device));
    }

    // The NVN polygon state at the start of the state's data.
    ::NVNpolygonState* GetNvnPolygonState() { return reinterpret_cast<::NVNpolygonState*>(this->m_Storage); }

    // The flag byte of the state's data. Bit 1 enables depth clipping; SetRasterizerState
    // (0x71001fe69c) hands its inverse to NVN as the depth clamp.
    static const s32 FLAGS_OFFSET = 0x2d;
    static const s32 FLAG_DEPTH_CLIP_SHIFT = 1;
    static const u8 FLAG_DEPTH_CLIP = 1 << FLAG_DEPTH_CLIP_SHIFT;
    u8& GetFlags() { return this->m_Storage[FLAGS_OFFSET]; }
};

namespace detail {
// The implementation class that TVertexState derives from (only what is called by name).
template <class TTarget>
class VertexStateImpl {
public:
    void SetMemory(void* memory, size_t size);  // 0x710020615c
    void* GetMemory();                          // 0x7100206168
};
}  // namespace detail

template <class TTarget>
class TVertexState {
public:
    TVertexState();   // 0x710020614c
    ~TVertexState();  // 0x7100206158

    // The work memory a state described by `info` needs (0x71002060d0).
    static size_t GetRequiredMemorySize(const VertexStateInfo& info);
    // Gives the state its work memory (0x710020615c, VertexStateImpl::SetMemory).
    void SetMemory(void* memory, size_t size) {
        reinterpret_cast<detail::VertexStateImpl<TTarget>*>(this)->SetMemory(memory, size);
    }
    // Makes the state; `shader` may be null (0x7100206170).
    void Initialize(TDevice<TTarget>* device, const VertexStateInfo& info, const TShader<TTarget>* shader);
    void Finalize(TDevice<TTarget>* device);  // 0x71002064c0

    // The state's description, as the SDK's ToData() gives it (NVN build; SetMemory writes the
    // size at 0xc and the memory at 0x10).
    struct Data {
        u8 state;
        u8 reserved01[0x0c - 0x01];
        u32 memorySize;    // 0x0c
        void* pWorkMemory;  // 0x10
        u8 reserved18[0x20 - 0x18];
    };
    Data* ToData() { return reinterpret_cast<Data*>(m_Storage); }
    const Data* ToData() const { return reinterpret_cast<const Data*>(m_Storage); }
    void* GetMemory() const { return ToData()->pWorkMemory; }
    // The same through the SDK's implementation class, out of line (0x7100206168).
    void* GetMemory() { return reinterpret_cast<detail::VertexStateImpl<TTarget>*>(this)->GetMemory(); }

private:
    u8 m_Storage[0x20];
};

template <class TTarget>
class TViewportScissorState {
public:
    void Finalize(TDevice<TTarget>* device);  // 0x7100206694

    TViewportScissorState();   // 0x71002064dc
    ~TViewportScissorState();  // 0x71002064f4

    // The state's description, as the SDK's ToData() gives it (NVN build).
    struct Data {
        u8 state;
        u8 flag;
        u16 viewportCount;
        u8 reserved[0x10 - 0x04];
        float viewport[4];     // 0x10: x, y, width, height
        double depthRange[2];  // 0x20: near, far
        s32 scissor[4];        // 0x30: x, y, width, height
        void* workMemory;      // 0x40
    };
    Data* ToData() { return reinterpret_cast<Data*>(m_Storage); }

    // The work memory a state described by `info` needs (0x71002064c8).
    static size_t GetRequiredMemorySize(const ViewportScissorStateInfo& info);
    void SetMemory(void* memory, size_t size);  // 0x71002064f8
    void Initialize(TDevice<TTarget>* device, const ViewportScissorStateInfo& info);  // 0x7100206504

private:
    u8 m_Storage[0x48];
};

enum GpuAccess {
    GpuAccess_VertexBuffer = 1 << 2,
    GpuAccess_IndexBuffer = 1 << 3,
    GpuAccess_ConstantBuffer = 1 << 4,
    GpuAccess_Texture = 1 << 5,
    GpuAccess_Write = 1 << 1,
    GpuAccess_ColorBuffer = 1 << 7,
    GpuAccess_QueryBuffer = 1 << 11,
};

class BufferInfo {
public:
    void SetDefault();  // 0x71001fdc24

    void SetSize(size_t value) { m_Size = static_cast<u32>(value); }
    void SetGpuAccessFlags(int value) { m_GpuAccessFlag = value; }
    size_t GetSize() const { return m_Size; }

private:
    u32 m_Size;           // 0x00
    u32 m_GpuAccessFlag;  // 0x04
    u8 m_Reserved[8];
};
static_assert(sizeof(BufferInfo) == 0x10, "BufferInfo layout");

template <class TTarget>
class TBuffer {
public:
    TBuffer();   // 0x71001fe058
    ~TBuffer();  // 0x71001fe070

    // The alignment a buffer described by `info` needs in a memory pool (0x71001fdf2c).
    static size_t GetBufferAlignment(TDevice<TTarget>* device, const BufferInfo& info);

    void Initialize(TDevice<TTarget>* device, const BufferInfo& info, TMemoryPool<TTarget>* memoryPool,
                    ptrdiff_t memoryPoolOffset, size_t memoryPoolSize);  // 0x71001fe074
    void Finalize(TDevice<TTarget>* device);  // 0x71001fe154
    void* Map();                              // 0x71001fe18c
    void Unmap();                             // 0x71001fe1a0
    void FlushMappedRange(ptrdiff_t offset, size_t size);  // 0x71001fe1a4
    void GetGpuAddress(GpuAddress* address) const;          // 0x71001fe1e4
    const ::NVNbuffer* GetNvnBuffer() const { return *reinterpret_cast<const ::NVNbuffer* const*>(m_Storage + 7); }

    // The SDK keeps the object's state in its first byte; 0 until it is initialized.
    bool IsInitialized() const { return m_State != 0; }

private:
    u8 m_State;
    u8 m_Storage[0x47];
};

typedef TBlendState<DefaultApi> BlendState;
typedef TRasterizerState<DefaultApi> RasterizerState;
typedef TVertexState<DefaultApi> VertexState;
typedef TViewportScissorState<DefaultApi> ViewportScissorState;
typedef TBuffer<DefaultApi> Buffer;

class ViewportStateInfo {
public:
    void SetDefault();  // 0x71001fddec

    void SetOriginX(float value) { m_OriginX = value; }
    void SetOriginY(float value) { m_OriginY = value; }
    void SetWidth(float value) { m_Width = value; }
    void SetHeight(float value) { m_Height = value; }

private:
    float m_OriginX;  // 0x00
    float m_OriginY;  // 0x04
    float m_Width;    // 0x08
    float m_Height;   // 0x0c
    u8 m_Reserved10[0x30 - 0x10];  // the depth range and reserved space, not mapped
};
static_assert(sizeof(ViewportStateInfo) == 0x30, "ViewportStateInfo layout");

class ScissorStateInfo {
public:
    void SetDefault();  // 0x71001fddfc

    void SetOriginX(int value) { m_OriginX = value; }
    void SetOriginY(int value) { m_OriginY = value; }
    void SetWidth(int value) { m_Width = value; }
    void SetHeight(int value) { m_Height = value; }

private:
    s32 m_OriginX;  // 0x00
    s32 m_OriginY;  // 0x04
    s32 m_Width;    // 0x08
    s32 m_Height;   // 0x0c
    u8 m_Reserved10[0x10];
};
static_assert(sizeof(ScissorStateInfo) == 0x20, "ScissorStateInfo layout");

class ViewportScissorStateInfo {
public:
    enum Flag {
        Flag_ScissorEnable = 1 << 0,
    };

    void SetDefault();  // 0x71001fde04

    void SetScissorEnabled(bool value) { m_Flag = value ? (m_Flag | Flag_ScissorEnable) : (m_Flag & ~Flag_ScissorEnable); }
    void SetViewportStateInfoArray(const ViewportStateInfo* value, int count) {
        m_ViewportArray = value;
        m_ViewportCount = count;
    }
    void SetScissorStateInfoArray(const ScissorStateInfo* value, int count) {
        m_ScissorArray = value;
        m_ScissorCount = count;
    }

private:
    u8 m_Flag;                                // 0x00
    u8 m_Reserved1;
    u16 m_ViewportCount;                      // 0x02
    u16 m_ScissorCount;                       // 0x04
    u8 m_Reserved6[2];
    const ViewportStateInfo* m_ViewportArray;  // 0x08
    const ScissorStateInfo* m_ScissorArray;    // 0x10
    u8 m_Reserved18[8];
};
static_assert(sizeof(ViewportScissorStateInfo) == 0x20, "ViewportScissorStateInfo layout");

namespace util {

// A viewport-scissor state with the storage for `N` viewports (nn::gfx::util, header-only).
template <int N>
class ViewportScissorStateHolder {
public:
    ViewportScissorState& Get() { return m_State; }

    // Gives the state its work memory and builds it.
    void Initialize(TDevice<DefaultApi>* device, const ViewportScissorStateInfo& info) {
        size_t size = ViewportScissorState::GetRequiredMemorySize(info);
        m_State.SetMemory(m_Header, size);
        m_State.Initialize(device, info);
    }

private:
    u8 m_Header[8];
    ViewportScissorState m_State;  // 0x08
};

}  // namespace util

}  // namespace gfx
}  // namespace nn
