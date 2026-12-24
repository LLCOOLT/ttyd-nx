// gfx::HologramComponent: draws a model as a hologram, with the "chara"/"hologram" shader, at one of six
// levels with or without noise, and fades it in and out (chr::SetHologramEffectLevel, SetHologramEffectShow,
// SetHologramEffectHide).

#include "gfx/hologram_component.h"

#include <cstring>

#include "gfx/manager.h"
#include "gfx/srt.h"
#include "sys/time/manager.h"

namespace gfx {

HologramComponent::HologramComponent() {
    m_Shader = std::make_shared<Shader>("chara", "hologram");
    m_Shader->selectProgram();
    m_FadeShader = std::make_shared<Shader>("chara", "hologram");
    m_FadeShader->addOption("modelfade_pass", 1);
    m_FadeShader->selectProgram();
    m_Sampler.initialize([](nn::gfx::SamplerInfo& info) {
        info.SetAddressU(nn::gfx::TextureAddressMode_Repeat);
        info.SetAddressV(nn::gfx::TextureAddressMode_Repeat);
    });
}

HologramComponent::~HologramComponent() {
    m_Sampler.finalize();
    m_UniformBuffer.finalize();
}

/** Finds the "hologram" texture, advances the fade and writes the constants. */
void HologramComponent::calc() {
    if (!m_TextureSlot.IsValid()) {
        nn::gfx::DescriptorSlot slot = g_Manager->m_TextureLibrary->findTexture(3, "hologram");
        if (slot.IsValid()) {
            m_TextureSlot = slot;
        }
    }
    if (m_FadeDuration > 0.0f) {
        f32 step = sys::time::g_TimeManager->m_Timers[sys::time::TIMER_BASE].m_Rate * 16.666666f;
        f32 elapsed = m_FadeElapsed + step;
        if (elapsed >= m_FadeDuration) {
            elapsed = m_FadeDuration;
        }
        m_FadeElapsed = elapsed;
        m_HideRate = elapsed / m_FadeDuration;
        if (!m_IsHiding) {
            m_HideRate = 1.0f - m_HideRate;
        }
    }
    Constants* constants = m_UniformBuffer.map<Constants>();
    std::memcpy(&constants->m_Shader.m_Values[0], &m_Levels[m_LevelIndex].m_Shader.m_Values[0], 16);
    std::memcpy(&constants->m_Shader.m_Values[4], &m_Levels[m_LevelIndex].m_Shader.m_Values[4], 16);
    constants->m_Shader.m_Values[7] = m_HideRate;
    float32x4_t position = m_Model->m_Translate->m_Vec;
    constants->m_Position[0] = position[0];
    constants->m_Position[1] = position[1];
    constants->m_Position[2] = position[2];
    constants->m_Values[0] = m_Levels[m_LevelIndex].m_Values[0];
    constants->m_Values[1] = m_Levels[m_LevelIndex].m_Values[1];
    m_UniformBuffer.unmap();
}

/**
 * Binds the shader, the texture and the constants for the draws of COLLECT_TYPE_DEFAULT and
 * COLLECT_TYPE_GFX_FILTER_MASK.
 */
void HologramComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if ((collectType & ~2ull) != 9) {
        return;
    }
    Shader* shader;
    if (m_UsesFadePass && shaderType == MODEL_SHADER_SHADOW && collectType == COLLECT_TYPE_GFX_FILTER_MASK) {
        shader = m_FadeShader.get();
    } else {
        // 11 is a collect type above (COLLECT_TYPE_GFX_FILTER_MASK), but it is compared with a shader type
        // here, as in the game.
        shader = shaderType == MODEL_SHADER_MODEL_FADE ? m_FadeShader.get() : m_Shader.get();
    }
    shader->m_Program->Load(&buffer.current());
    if (m_TextureSlot.IsValid()) {
        buffer.current().SetTextureAndSampler(6, nn::gfx::ShaderStage_Pixel, m_TextureSlot, m_Sampler.m_Slot);
    }
    nn::gfx::GpuAddress address;
    m_UniformBuffer.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Pixel, address, CONSTANTS_SIZE);
}

}  // namespace gfx
