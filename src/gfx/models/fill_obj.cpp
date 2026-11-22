// gfx::models::FillObj.

#include "gfx/models/fill_obj.h"

#include "gfx/element.h"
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

bool FillObj::collect(element::Manager& manager, CollectType type) const {
    element::DrawFunc draw = [this](CommandBuffer& buffer, ModelShaderType shaderType) {
        const_cast<FillObj*>(this)->draw(buffer);
    };
    element::ElementArg arg;
    arg.m_Name = m_Name;
    arg.m_CollectType = 2;
    arg.m_SubType = 2;
    arg.m_Pass = 2;
    arg.m_Depth = m_ElementDepth;
    manager.add(std::move(draw), arg);
    return true;
}

}  // namespace models
}  // namespace gfx
