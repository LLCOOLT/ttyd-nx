// gfx::HologramComponent.

#include "gfx/hologram_component.h"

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

}  // namespace gfx
