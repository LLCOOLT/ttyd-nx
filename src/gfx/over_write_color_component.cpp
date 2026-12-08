// gfx::OverWriteColorComponent.

#include "gfx/model_component.h"

#include "nn/util/util_MathTypes.h"

namespace gfx {

namespace {

// The constants of the colour's draw (OverWriteColorComponent::CONSTANTS_SIZE bytes).
struct OverWriteColorConstants {
    nn::util::Float3 m_Albedo;
    f32 m_Alpha;
    f32 m_Emission;
    f32 m_EmissionAlpha;
    f32 m_UsesAlpha;  // 0 for blend type 2, 1 for the others
    u32 pad_1c;
};

}  // namespace

OverWriteColorComponent::OverWriteColorComponent() = default;

// 0x71009ec7b0
OverWriteColorComponent::~OverWriteColorComponent() {
    m_UniformBuffer.finalize();
}

// 0x71009ec8a8
void OverWriteColorComponent::calc() {
    OverWriteColorConstants* constants = m_UniformBuffer.map<OverWriteColorConstants>();
    nn::util::VectorStore(&constants->m_Albedo, m_Albedo);
    constants->m_Alpha = m_Alpha;
    constants->m_Emission = m_Emission;
    constants->m_EmissionAlpha = m_EmissionAlpha;
    constants->m_UsesAlpha = m_BlendType == 2 ? 0.0f : 1.0f;
    constants->pad_1c = 0;
    m_UniformBuffer.unmap();
}

// 0x71009ec93c
void OverWriteColorComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (!m_Enable) {
        return;
    }
    if ((m_BlendType == 0 && shaderType != 0x18) || (m_BlendType == 1 && shaderType != 0x19)) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_UniformBuffer.getGpuAddress(&address);
    u64 size = m_UniformBuffer.m_Size;
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, size);
}

}  // namespace gfx
