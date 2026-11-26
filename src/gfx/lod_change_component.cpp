// gfx::LodChangeComponent.

#include "gfx/lod_change_component.h"

namespace gfx {

LodChangeComponent::~LodChangeComponent() {
    m_Constants.finalize();
    m_SecondConstants.finalize();
}

void LodChangeComponent::beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) {
    if (variant != 0x15 || !m_Enable) {
        return;
    }
    const nn::gfx::Buffer& constants = type != 0x12 ? m_Constants.m_Buffers[m_Constants.m_Current]
                                                    : m_SecondConstants.m_Buffers[m_SecondConstants.m_Current];
    nn::gfx::GpuAddress address;
    constants.GetGpuAddress(&address);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, CONSTANTS_SIZE);
}

}  // namespace gfx
