#pragma once

// nn::gfx devices from the NintendoSDK (NVN build). The first member is the NVN device pointer.
// The size is not known; the game's gfx::Manager embeds the device at offset 0 and keeps its next
// known member at 0x3040.

#include "nn/gfx/gfx_Variation.h"
#include "types.h"

namespace nn {
namespace gfx {

template <class TTarget>
class TDevice {
private:
    u8 m_Storage[0x3040];
};

typedef TDevice<DefaultApi> Device;

}  // namespace gfx
}  // namespace nn
