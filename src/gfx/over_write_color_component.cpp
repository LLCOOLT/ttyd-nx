// gfx::OverWriteColorComponent.

#include "gfx/model_component.h"

#include "nn/util/util_MathTypes.h"
#include <cstring>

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
    const f32* albedo = reinterpret_cast<const f32*>(&m_Albedo);
    f32 albedoZ = albedo[2];
    f32 alpha = m_Alpha;
    std::memcpy(&constants->m_Albedo, albedo, 2 * sizeof(f32));
    constants->m_Albedo.z = albedoZ;
    constants->m_Alpha = alpha;
    f32 emission = m_Emission;
    bool opaque = m_BlendType == BLEND_TYPE_OPAQUE;
    f32 emissionAlpha = m_EmissionAlpha;
    f32 usesAlpha = opaque ? 0.0f : 1.0f;
    constants->m_Emission = emission;
    constants->m_EmissionAlpha = emissionAlpha;
    constants->m_UsesAlpha = usesAlpha;
    constants->pad_1c = 0;
    m_UniformBuffer.unmap();
}

// 0x71009ec93c
void OverWriteColorComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (!m_Enable) {
        return;
    }
    if ((m_BlendType == BLEND_TYPE_SHADER_18 && shaderType != 0x18) ||
        (m_BlendType == BLEND_TYPE_SHADER_19 && shaderType != 0x19)) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_UniformBuffer.getGpuAddress(&address);
    u64 size = m_UniformBuffer.m_Size;
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, size);
}

}  // namespace gfx
