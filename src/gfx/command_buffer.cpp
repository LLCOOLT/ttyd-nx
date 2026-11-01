// gfx::CommandBuffer.

#include "gfx/command_buffer.h"

#include "gfx/manager.h"

namespace gfx {

void CommandBuffer::destroy() {
    m_Manager->destroyCommandBuffer(this);
}

}  // namespace gfx
