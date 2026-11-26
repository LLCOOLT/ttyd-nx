// gfx::VirtualRenderComponent.

#include "gfx/virtual_render_component.h"

namespace gfx {

VirtualRenderComponent::VirtualRenderComponent() {
    m_PeraShader = std::make_shared<Shader>("virtual", "pera");
    m_PeraShader->addOption("thickness", 0);
    m_PeraShader->selectProgram();
    m_ThickPeraShader = std::make_shared<Shader>("virtual", "pera");
    m_ThickPeraShader->addOption("thickness", 1);
    m_ThickPeraShader->selectProgram();
    m_BaseShader = std::make_shared<Shader>("virtual", "base");
    m_BaseShader->selectProgram();
}

VirtualRenderComponent::~VirtualRenderComponent() {}

void VirtualRenderComponent::calc() {}

}  // namespace gfx
