// gfx::models::FillObj.

#include "gfx/models/fill_obj.h"

#include "gfx/manager.h"

namespace gfx {
namespace models {

FillObj::~FillObj() {
    m_VertexState.Finalize(&g_Manager->m_Device);
    nn::gfx::Device* device = &g_Manager->m_Device;
    for (nn::gfx::Buffer& buffer : m_ConstantBuffers) {
        if (buffer.IsInitialized()) {
            buffer.Finalize(device);
        }
    }
    m_IndexBuffer.Finalize(device);
    m_RasterizerState.Finalize(&g_Manager->m_Device);
    m_DepthStencilState.Finalize(&g_Manager->m_Device);
    m_BlendState.Finalize(&g_Manager->m_Device);
    m_Memory->destroy();
}

}  // namespace models
}  // namespace gfx
