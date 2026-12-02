// gfx::DarknessHandComponent.

#include "gfx/darkness_hand_component.h"

namespace gfx {

DarknessHandComponent::DarknessHandComponent() {
    m_Shader = std::make_shared<Shader>("forward", "darkness_hand");
    m_Shader->selectProgram();
}

// 0x71009f86dc
DarknessHandComponent::~DarknessHandComponent() {}

void DarknessHandComponent::beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) {
    if (m_IsBound) {
        m_Shader->m_Program->Load(&buffer.current());
    }
}

}  // namespace gfx
