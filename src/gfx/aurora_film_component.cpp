// gfx::AuroraFilmComponent.

#include "gfx/aurora_film_component.h"

#include "fake.h"
#include "gfx/models/default_obj.h"
#include "math/random.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

/** The phase is random, -100 to 100. */
// FAKE: defined here and not in the header: inlined into DefaultObj::_createComponents at link time. The
// phase is random, -100 to 100.
AuroraFilmComponent::AuroraFilmComponent() {
    m_Phase = static_cast<f32>(math::g_RandomEngine()) * 2.3283064e-10f * 200.0f + -100.0f;
}

AuroraFilmComponent::~AuroraFilmComponent() {}

/** Gives each shape of the shading model m_ShadingModel the phase in its effect parameters. */
void AuroraFilmComponent::calc() {
    for (size_t i = 0; i < static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel())->GetShapeCount(); i++) {
        // FAKE: m_ShadingModel's inline text (this + 0x29) is first taken here, so LICM hoists it before the
        // name's (sp + 9) and it gets the first callee-saved register.
        FAKE_USE_VOLATILE(reinterpret_cast<const char*>(&m_ShadingModel) + 1);
        nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
        s32 materialIndex = (g3dModel->GetShape(0) + i)->GetResource()->GetMaterialIndex();
        std::string name(m_Model->m_Materials[materialIndex]->m_ShaderAssign->GetShadingModelName());
        if (m_ShadingModel == name) {
            m_Model->setShapeEffectParams(i, m_Phase, 0.0f, 0.0f);
        }
    }
}

/** Binds m_Constants to the vertex and pixel stages for type 9. */
void AuroraFilmComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (collectType != 9 || m_Constants == nullptr) {
        return;
    }
    nn::gfx::GpuAddress address;
    m_Constants->getGpuAddress(&address);
    s32 current = buffer.m_Current;
    size_t size = m_Constants->m_Size;
    buffer.m_Buffers[current].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Vertex, address, size);
    s32 current2 = buffer.m_Current;
    size_t size2 = m_Constants->m_Size;
    buffer.m_Buffers[current2].SetConstantBuffer(0xc, nn::gfx::ShaderStage_Pixel, address, size2);
}

}  // namespace gfx
