// gfx::ChargeComponent.

#include "gfx/charge_component.h"


#include "gfx/chara_env_obj.h"
#include "gfx/manager.h"

namespace gfx {

ChargeComponent::~ChargeComponent() {}


void ChargeComponent::beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) {
    if (!m_Enable || variant != 0x23) {
        return;
    }
    // An empty list stands for every shape.
    bool found = m_Shapes.empty();
    for (s32 shape : m_Shapes) {
        if (shape == shapeIndex) {
            found = true;
            break;
        }
    }
    if (!found) {
        return;
    }
    CharaEnvObj* env = g_Manager->m_Renderer->find<CharaEnvObj>("CharaEnv");
    if (env == nullptr || !env->m_RainbowTexture.IsValid()) {
        return;
    }
    const nn::gfx::DescriptorSlot& texture = env->m_RainbowTexture;
    const nn::gfx::DescriptorSlot& sampler = env->m_GoldSampler.m_Slot;
    buffer.current().SetTextureAndSampler(5, nn::gfx::ShaderStage_Pixel, texture, sampler);
}

}  // namespace gfx
