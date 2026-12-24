// gfx::LdrCorrectionComponent: draws one shape of a model with the "correct_preview" filter shader, reading
// the "pre_hud" colour buffer and the "LdrCorrectionFilter" render object's constants.

#include "gfx/ldr_correction_component.h"

#include <cstring>

#include "gfx/ldr_correction_filter.h"
#include "gfx/manager.h"
#include "gfx/texture.h"

namespace gfx {

LdrCorrectionComponent::LdrCorrectionComponent() {
    m_Shader = std::make_shared<Shader>("filter", "correct_preview");
    m_Shader->selectProgram();
    m_PreHud = g_Manager->findColorBuffer("pre_hud");
}

LdrCorrectionComponent::~LdrCorrectionComponent() {}

/** Has nothing to update. */
void LdrCorrectionComponent::calc() {}

/** Loads m_Shader and binds the filter's constants and m_PreHud for shape m_ShapeIndex. */
void LdrCorrectionComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (m_ShapeIndex != shapeIndex) {
        return;
    }
    m_Shader->m_Program->Load(&buffer.current());
    // The filter is looked up without an end check: it is always registered.
    std::vector<Renderer::Entry>& entries = g_Manager->m_Renderer->m_Entries;
    std::vector<Renderer::Entry>::iterator it = entries.begin();
    if (it != entries.end()) {
        while (strcmp(it->m_Name, "LdrCorrectionFilter") != 0) {
            ++it;
        }
    }
    LdrCorrectionFilter* filter = dynamic_cast<LdrCorrectionFilter*>(it->m_Obj.get());
    {
        s32 current = buffer.m_Current;
        const nn::gfx::GpuAddress& address = filter->m_Constants.gpuAddress();
        buffer.m_Buffers[current].SetConstantBuffer(4, nn::gfx::ShaderStage_Pixel, address, filter->m_Constants.m_Size);
    }
    s32 current = buffer.m_Current;
    nn::gfx::DescriptorSlot slot = m_PreHud->getSlot();
    buffer.m_Buffers[current].SetTexture(0, nn::gfx::ShaderStage_Pixel, slot);
}

}  // namespace gfx
