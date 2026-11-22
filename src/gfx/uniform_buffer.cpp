// gfx::UniformBuffer.

#include "gfx/uniform_buffer.h"

namespace gfx {

void UniformBuffer::finalize() {
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (nn::gfx::Buffer& buffer : m_Buffers) {
        if (buffer.IsInitialized()) {
            buffer.Finalize(device);
        }
    }
}

}  // namespace gfx
