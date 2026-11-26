// gfx::ModelFadeComponent.

#include "gfx/model_component.h"

namespace gfx {

ModelFadeComponent::~ModelFadeComponent() {
    m_Constants.finalize();
}

void ModelFadeComponent::beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) {
    if (variant != 0xb && variant != 0xc) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_Constants.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, m_Constants.m_Size);
}

}  // namespace gfx
