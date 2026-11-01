// gfx::Manager.

#include "gfx/manager.h"

#include <algorithm>

#include "gfx/command_buffer.h"

namespace gfx {

void Manager::destroyCommandBuffer(CommandBuffer* buffer) {
    m_CommandBuffers.erase(std::remove(m_CommandBuffers.begin(), m_CommandBuffers.end(), buffer),
                           m_CommandBuffers.end());
    delete buffer;
}

}  // namespace gfx
