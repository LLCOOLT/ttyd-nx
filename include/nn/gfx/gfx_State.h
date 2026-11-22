#pragma once

// nn::gfx pipeline state objects, samplers and buffers from the NintendoSDK (NVN build, statically
// linked into main). Only what the game calls is declared; sizes are inferred from where the game
// keeps them (each Finalize clears the object's last state byte).

#include <stddef.h>

#include "nn/gfx/gfx_GpuAddress.h"
#include "nn/gfx/gfx_Sampler.h"
#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice;
template <class TTarget>
class TMemoryPool;

enum FillMode {
    FillMode_Wireframe = 1,
    FillMode_Solid = 2,
};

enum FrontFace {
    FrontFace_Ccw = 0,
    FrontFace_Cw = 1,
};

enum CullMode {
    CullMode_None = 0,
    CullMode_Front = 1,
    CullMode_Back = 2,
};

enum PrimitiveTopologyType {
    PrimitiveTopologyType_Point = 1,
    PrimitiveTopologyType_Line = 2,
    PrimitiveTopologyType_Triangle = 3,
};

enum BlendFactor {
    BlendFactor_Zero = 0,
    BlendFactor_One = 1,
};

enum BlendFunction {
    BlendFunction_Add = 0,
    BlendFunction_Subtract = 1,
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
        Flag_RasterDisable = 1 << 0,
        Flag_MultisampleEnable = 1 << 1,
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

template <class TTarget>
class TBlendState {
public:
    TBlendState();   // 0x7100205cd8
    ~TBlendState();  // 0x7100205ce8

    // The memory the state's target descriptions were given (0x7100205cf8).
    void* GetMemory();
    void Finalize(TDevice<TTarget>* device);  // 0x7100205f08

private:
    u8 m_Storage[0x28];
};

template <class TTarget>
class TRasterizerState {
public:
    TRasterizerState();   // 0x7100205b00
    ~TRasterizerState();  // 0x7100205b10

    void Initialize(TDevice<TTarget>* device, const RasterizerStateInfo& info);  // 0x7100205b14
    void Finalize(TDevice<TTarget>* device);  // 0x7100205cc4

private:
    u8 m_Storage[0x30];
};

template <class TTarget>
class TVertexState {
public:
    TVertexState();   // 0x710020614c
    ~TVertexState();  // 0x7100206158

    void Finalize(TDevice<TTarget>* device);  // 0x71002064c0

private:
    u8 m_Storage[0x20];
};

template <class TTarget>
class TViewportScissorState {
public:
    void Finalize(TDevice<TTarget>* device);  // 0x7100206694

private:
    u8 m_Storage[0x48];
};

enum GpuAccess {
    GpuAccess_VertexBuffer = 1 << 2,
    GpuAccess_IndexBuffer = 1 << 3,
    GpuAccess_ConstantBuffer = 1 << 4,
    GpuAccess_Texture = 1 << 5,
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

namespace util {

// A viewport-scissor state with the storage for `N` viewports (nn::gfx::util, header-only).
template <int N>
class ViewportScissorStateHolder {
public:
    ViewportScissorState& Get() { return m_State; }

private:
    u8 m_Header[8];
    ViewportScissorState m_State;  // 0x08
};

}  // namespace util

}  // namespace gfx
}  // namespace nn
