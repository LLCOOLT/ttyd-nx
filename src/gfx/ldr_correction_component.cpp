// gfx::LdrCorrectionComponent.

#include "gfx/ldr_correction_component.h"

#include "gfx/manager.h"

namespace gfx {

LdrCorrectionComponent::LdrCorrectionComponent() {
    m_Shader = std::make_shared<Shader>("filter", "correct_preview");
    m_Shader->selectProgram();
    m_PreHud = g_Manager->findColorBuffer("pre_hud");
}

LdrCorrectionComponent::~LdrCorrectionComponent() {}

void LdrCorrectionComponent::calc() {}

}  // namespace gfx
