#pragma once

// nn::gfx start-up from the NintendoSDK (NVN build): the descriptions the game fills in before it
// makes the device, the swap chain, the fences, the semaphores and the descriptor pools. Each
// is zeroed by its constructor, then SetDefault.

#include "nn/gfx/gfx_Enum.h"
#include "types.h"

namespace nn {
namespace vi {
struct Layer;
}
namespace gfx {

void Initialize();  // 0x71002072a0 (empty)

class DeviceInfo {
public:
    DeviceInfo() : m_Reserved0(), m_DebugMode(0), m_Reserved8() {}
    void SetDefault();  // 0x71001fdc48
    void SetDebugMode(s32 mode) { m_DebugMode = mode; }

private:
    u8 m_Reserved0[4];
    s32 m_DebugMode;  // 0x04
    u8 m_Reserved8[0x38];
};
static_assert(sizeof(DeviceInfo) == 0x40, "DeviceInfo");

class SwapChainInfo {
public:
    SwapChainInfo() : m_BufferCount(0), m_Reserved1(), m_Format(0), m_Width(0), m_Height(0), m_Reserved10(), m_Layer(nullptr), m_Reserved20() {}
    void SetDefault();  // 0x71001fde1c
    void SetBufferCount(s32 value) { m_BufferCount = static_cast<u8>(value); }
    void SetFormat(ImageFormat value) { m_Format = value; }
    void SetWidth(s32 value) { m_Width = value; }
    void SetHeight(s32 value) { m_Height = value; }
    void SetLayer(vi::Layer* value) { m_Layer = value; }

private:
    u8 m_BufferCount;  // 0x00
    u8 m_Reserved1[3];
    u32 m_Format;      // 0x04
    s32 m_Width;       // 0x08
    s32 m_Height;      // 0x0c
    u8 m_Reserved10[8];
    vi::Layer* m_Layer;  // 0x18
    u8 m_Reserved20[0x20];
};
static_assert(sizeof(SwapChainInfo) == 0x40, "SwapChainInfo");

class FenceInfo {
public:
    FenceInfo() : m_Reserved() {}
    void SetDefault();  // 0x71001fde40

private:
    u8 m_Reserved[0x10];
};

class SemaphoreInfo {
public:
    SemaphoreInfo() : m_Reserved() {}
    void SetDefault();  // 0x71001fde44

private:
    u8 m_Reserved[0x10];
};

enum DescriptorPoolType {
    DescriptorPoolType_BufferView = 0,
    DescriptorPoolType_TextureView = 1,
    DescriptorPoolType_Sampler = 2,
};

class DescriptorPoolInfo {
public:
    DescriptorPoolInfo() : m_Type(0), m_Reserved1(), m_SlotCount(0), m_Reserved8() {}
    void SetDefault();  // 0x71001fdc3c
    void SetDescriptorPoolType(DescriptorPoolType value) { m_Type = static_cast<u8>(value); }
    void SetSlotCount(s32 value) { m_SlotCount = value; }

private:
    u8 m_Type;       // 0x00
    u8 m_Reserved1[3];
    s32 m_SlotCount;  // 0x04
    u8 m_Reserved8[0x18];
};
static_assert(sizeof(DescriptorPoolInfo) == 0x20, "DescriptorPoolInfo");

}  // namespace gfx
}  // namespace nn
