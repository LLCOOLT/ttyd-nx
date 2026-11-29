// gfx::DarknessHandComponent.

#include "gfx/darkness_hand_component.h"

namespace gfx {

// 0x71009f86dc
DarknessHandComponent::~DarknessHandComponent() {}

void DarknessHandComponent::beginShape(CommandBuffer& buffer, u64 variant, ModelShaderType type, s32 shapeIndex) {
    if (m_IsBound) {
        m_Shader->m_Program->Load(&buffer.current());
    }
}

}  // namespace gfx
