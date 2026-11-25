// gfx::Manager.

#include "gfx/manager.h"

#include <algorithm>

#include "gfx/command_buffer.h"
#include "gfx/render_obj.h"

namespace gfx {

void Manager::calcPostRenderObjs() {
    for (Renderer::Entry& entry : m_Renderer->m_Entries) {
        RenderObj* obj = entry.m_Obj.get();
        if (!obj->isHidden()) {
            obj->calcPost();
        }
    }
}

void Manager::destroyCommandBuffer(CommandBuffer* buffer) {
    m_CommandBuffers.erase(std::remove(m_CommandBuffers.begin(), m_CommandBuffers.end(), buffer),
                           m_CommandBuffers.end());
    delete buffer;
}

}  // namespace gfx
