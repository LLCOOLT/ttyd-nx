// gfx::OverWriteColorComponent: draws a model's materials in one colour or with a filter over them.

#include "gfx/model_component.h"

#include "nn/util/util_MathTypes.h"
#include <cstring>

namespace gfx {

namespace {

/** The constants of the colour's draw (OverWriteColorComponent::CONSTANTS_SIZE bytes). */
struct OverWriteColorConstants {
    nn::util::Float3 m_Albedo;
    f32 m_Alpha;
    f32 m_Emission;
    f32 m_EmissionAlpha;
    f32 m_UsesAlpha;  // 0 for blend type 2, 1 for the others
    u32 reserved_1c;
};

}  // namespace

OverWriteColorComponent::OverWriteColorComponent() = default;

OverWriteColorComponent::~OverWriteColorComponent() {
    m_UniformBuffer.finalize();
}

/** Writes the colour to the constants. */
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
    constants->reserved_1c = 0;
    m_UniformBuffer.unmap();
}

/**
 * Binds the constants for the colour's draw: blend type 0 is drawn with MODEL_SHADER_FILTER only, 1 with
 * MODEL_SHADER_FILTER_BLEND_EX, the others with every shader.
 */
void OverWriteColorComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (!m_Enable) {
        return;
    }
    if ((m_BlendType == BLEND_TYPE_FILTER && shaderType != MODEL_SHADER_FILTER) ||
        (m_BlendType == BLEND_TYPE_FILTER_BLEND_EX && shaderType != MODEL_SHADER_FILTER_BLEND_EX)) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_UniformBuffer.getGpuAddress(&address);
    u64 size = m_UniformBuffer.m_Size;
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, size);
}

}  // namespace gfx
