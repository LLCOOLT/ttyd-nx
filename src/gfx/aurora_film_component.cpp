// gfx::AuroraFilmComponent.

#include "gfx/aurora_film_component.h"

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

AuroraFilmComponent::~AuroraFilmComponent() {}

// 0x71009d517c
void AuroraFilmComponent::calc() {
    for (size_t i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        s32 materialIndex = (g3dModel->GetShape(0) + i)->GetResource()->GetMaterialIndex();
        std::string name(m_Model->m_Materials[materialIndex]->m_ShaderAssign->GetShadingModelName());
        if (name == m_ShadingModel) {
            m_Model->setShapeEffectParams(i, m_Phase, 0.0f, 0.0f);
        }
    }
}

// 0x71009d53a8
void AuroraFilmComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (collectType != 9 || m_Constants == nullptr) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_Constants->getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0xc, nn::gfx::ShaderStage_Vertex, address, m_Constants->m_Size);
    buffer.current().SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, address, m_Constants->m_Size);
}

}  // namespace gfx
