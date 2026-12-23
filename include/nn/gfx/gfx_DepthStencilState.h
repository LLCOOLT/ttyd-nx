#pragma once

// nn::gfx depth-stencil states from the NintendoSDK (NVN build, statically linked into main).

#include "nn/gfx/gfx_Variation.h"
#include "types.h"

struct NVNdepthStencilState;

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

enum StencilOperation {
    StencilOperation_Keep = 0,
    StencilOperation_Zero = 1,
    StencilOperation_Replace = 2,
    StencilOperation_IncrementClamp = 3,
    StencilOperation_DecrementClamp = 4,
    StencilOperation_Invert = 5,
};

// One face's stencil test.
class StencilStateInfo {
public:
    void SetDefault();  // 0x71001fdd80

    void SetStencilFailOperation(StencilOperation value) { m_StencilFailOperation = value; }
    void SetDepthFailOperation(StencilOperation value) { m_DepthFailOperation = value; }
    void SetDepthPassOperation(StencilOperation value) { m_DepthPassOperation = value; }
    void SetComparisonFunction(ComparisonFunction value) { m_ComparisonFunction = value; }
    void SetStencilRef(s32 value) { m_StencilRef = value; }

private:
    u8 m_StencilFailOperation;  // 0x00
    u8 m_DepthFailOperation;    // 0x01
    u8 m_DepthPassOperation;    // 0x02
    u8 m_ComparisonFunction;    // 0x03
    u8 m_StencilRef;            // 0x04
    u8 m_Reserved5[11];
};
static_assert(sizeof(StencilStateInfo) == 0x10, "StencilStateInfo layout");

class DepthStencilStateInfo {
public:
    enum Flag {
        Flag_DepthTestEnable = 1 << 0,
        Flag_DepthWriteEnable = 1 << 1,
        Flag_StencilTestEnable = 1 << 2,
    };

    void SetDefault();  // 0x71001fdd90

    void SetDepthComparisonFunction(ComparisonFunction value) { m_DepthComparisonFunction = value; }
    void SetDepthTestEnabled(bool value) { SetFlag(Flag_DepthTestEnable, value); }
    void SetDepthWriteEnabled(bool value) { SetFlag(Flag_DepthWriteEnable, value); }
    void SetStencilTestEnabled(bool value) { SetFlag(Flag_StencilTestEnable, value); }
    void SetStencilReadMask(s32 value) { m_StencilReadMask = value; }
    void SetStencilWriteMask(s32 value) { m_StencilWriteMask = value; }

    StencilStateInfo& EditFrontStencilStateInfo() { return m_FrontStencil; }
    StencilStateInfo& EditBackStencilStateInfo() { return m_BackStencil; }

private:
    void SetFlag(u16 flag, bool value) { m_Flag = value ? (m_Flag | flag) : (m_Flag & ~flag); }

    u8 m_DepthComparisonFunction;  // 0x00
    u8 m_StencilReadMask;          // 0x01
    u8 m_StencilWriteMask;         // 0x02
    u8 m_Reserved3;
    u16 m_Flag;                    // 0x04
    u8 m_Reserved6[2];
    StencilStateInfo m_FrontStencil;  // 0x08
    StencilStateInfo m_BackStencil;   // 0x18
    u8 m_Reserved28[0x40 - 0x28];  // the depth bounds and reserved space, not mapped
};
static_assert(sizeof(DepthStencilStateInfo) == 0x40, "DepthStencilStateInfo layout");

namespace detail {
template <class TTarget>
class DeviceImpl;
// The implementation class that TDepthStencilState derives from.
template <class TTarget>
class DepthStencilStateImpl {
public:
    DepthStencilStateImpl();   // 0x7100205f10
    ~DepthStencilStateImpl();  // 0x7100205f20

    void Initialize(DeviceImpl<TTarget>* device, const DepthStencilStateInfo& info);  // 0x7100205f24
    void Finalize(DeviceImpl<TTarget>* device);                                       // 0x71002060c8

protected:
    u8 m_Storage[0x1c];
};
}  // namespace detail

template <class TTarget>
class TDepthStencilState : public detail::DepthStencilStateImpl<TTarget> {
    typedef detail::DepthStencilStateImpl<TTarget> Impl;

public:
    TDepthStencilState() {}

    void Initialize(TDevice<TTarget>* device, const DepthStencilStateInfo& info) {
        Impl::Initialize(reinterpret_cast<detail::DeviceImpl<TTarget>*>(device), info);
    }
    void Finalize(TDevice<TTarget>* device) {
        Impl::Finalize(reinterpret_cast<detail::DeviceImpl<TTarget>*>(device));
    }

    // The state's data (the SDK's ToData()): the NVN state, then the stencil masks and references
    // nn::gfx applies when the state is set.
    struct Data {
        u8 nvnDepthStencilState[8];  // 0x00
        u32 nvnStencilValueMask;     // 0x08
        u32 nvnStencilMask;          // 0x0c
        u32 nvnStencilBackRef;       // 0x10
        u32 nvnStencilFrontRef;      // 0x14
    };
    Data* ToData() { return reinterpret_cast<Data*>(this->m_Storage); }
    ::NVNdepthStencilState* GetNvnDepthStencilState() { return reinterpret_cast<::NVNdepthStencilState*>(this->m_Storage); }
};

typedef TDepthStencilState<DefaultApi> DepthStencilState;

}  // namespace gfx
}  // namespace nn
