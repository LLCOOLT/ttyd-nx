#pragma once

// nn::gfx devices from the NintendoSDK (NVN build): the state, the NVN device pointer, the NVN
// device (0x3000 bytes) and the user pointer. The game's gfx::Manager embeds the device at offset
// 0 and keeps its own members from 0x3018 on.

#include "nn/gfx/gfx_Variation.h"
#include "types.h"

struct NVNdevice;

namespace nn {
namespace gfx {

class DeviceInfo;

namespace detail {
template <class TTarget>
class DeviceImpl;
}  // namespace detail

template <class TTarget>
class TDevice {
public:
    TDevice();  // 0x71002072a4 (clears the storage)
    // Opens the NVN device (0x71002072c0).
    void Initialize(const DeviceInfo& info);
    // The NVN device, as the game reads it: the first word of the device (gfx::ExtraMaterials::update).
    NVNdevice* ToNvnDevice() const { return m_pNvnDevice; }

private:
    NVNdevice* m_pNvnDevice;
    u8 m_Storage[0x3018 - sizeof(NVNdevice*)];
};

typedef TDevice<DefaultApi> Device;

}  // namespace gfx
}  // namespace nn
