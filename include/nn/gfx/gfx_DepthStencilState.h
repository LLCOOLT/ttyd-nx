#pragma once

// nn::gfx depth-stencil states from the NintendoSDK (NVN build, statically linked into main).

#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice;

enum ComparisonFunction {
    ComparisonFunction_Never = 0,
    ComparisonFunction_Less = 1,
    ComparisonFunction_Equal = 2,
    ComparisonFunction_LessEqual = 3,
    ComparisonFunction_Greater = 4,
    ComparisonFunction_NotEqual = 5,
    ComparisonFunction_GreaterEqual = 6,
    ComparisonFunction_Always = 7,
};

class DepthStencilStateInfo {
public:
    enum Flag {
        Flag_DepthTestEnable = 1 << 0,
        Flag_DepthWriteEnable = 1 << 1,
        Flag_StencilTestEnable = 1 << 2,
        Flag_DepthBoundsTestEnable = 1 << 3,
    };

    void SetDefault();  // 0x71001fdd90

    void SetDepthComparisonFunction(ComparisonFunction value) { m_DepthComparisonFunction = value; }
    void SetDepthTestEnabled(bool value) { SetFlag(Flag_DepthTestEnable, value); }
    void SetDepthWriteEnabled(bool value) { SetFlag(Flag_DepthWriteEnable, value); }
    void SetStencilTestEnabled(bool value) { SetFlag(Flag_StencilTestEnable, value); }

private:
    void SetFlag(u16 flag, bool value) { m_Flag = value ? (m_Flag | flag) : (m_Flag & ~flag); }

    u8 m_DepthComparisonFunction;  // 0x00
    u8 m_StencilReadMask;          // 0x01
    u8 m_StencilWriteMask;         // 0x02
    u8 m_Reserved3;
    u16 m_Flag;                    // 0x04
    u8 m_Reserved6[0x40 - 0x06];   // the stencil face states and reserved space, not mapped
};

template <class TTarget>
class TDepthStencilState {
public:
    TDepthStencilState();   // 0x7100205f10
    ~TDepthStencilState();  // 0x7100205f20

    void Initialize(TDevice<TTarget>* device, const DepthStencilStateInfo& info);  // 0x7100205f24
    void Finalize(TDevice<TTarget>* device);  // 0x71002060c8

private:
    u8 m_Storage[0x1c];
};

typedef TDepthStencilState<DefaultApi> DepthStencilState;

}  // namespace gfx
}  // namespace nn
