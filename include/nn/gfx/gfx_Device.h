#pragma once

// nn::gfx devices from the NintendoSDK (NVN build): the state, the NVN device pointer, the NVN
// device (0x3000 bytes) and the user pointer. The game's gfx::Manager embeds the device at offset
// 0 and keeps its own members from 0x3018 on.

#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice {
private:
    u8 m_Storage[0x3018];
};

typedef TDevice<DefaultApi> Device;

}  // namespace gfx
}  // namespace nn
