// gfx::TessellationComponent: draws a model's materials with the "tessellation" shaders of the same names,
// the paper models' with their yflip bits.

#include "gfx/tessellation_component.h"

#include <cstdio>
#include <cstdlib>

#include "gfx/camera.h"
#include "gfx/models/default_obj.h"
#include "gfx/models/pera_chara.h"
#include "gfx/scene_obj.h"
#include "gfx/srt.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/gfx/gfx_Nvn.h"

namespace gfx {

static_assert(offsetof(TessellationComponent, m_Constants) == 0x30, "");
static_assert(offsetof(TessellationComponent, m_Factor) == 0xd8, "");

/** The shader stages the tessellation shaders replace (hull and domain). */
static const s32 TESSELLATION_STAGE_BITS = 6;

/** Whether the model is drawn with tessellation: a paper model only while yflip bit 4 is set. */
static bool UsesTessellation(TessellationComponent* component) {
    if (component->m_Model->isPeraChara()) {
        return static_cast<models::PeraChara*>(component->m_Model)->m_YFlipBits[4];
    }
    return true;
}

TessellationComponent::TessellationComponent() = default;

TessellationComponent::~TessellationComponent() {
    m_Constants.finalize();
}

/** The tessellation shader of material shader assignment `assign`. */
// FAKE: weak, so that it is only inlined at the link.
__attribute__((weak)) std::shared_ptr<Shader> CreateTessellationShader(const nn::g3d::ResShaderAssign* assign, const char* name) {
    std::shared_ptr<Shader> shader = std::make_shared<Shader>("tessellation", name);
    if (shader->m_ShadingModel != nullptr) {
        for (s32 j = 0; j < assign->GetShaderOptionCount(); j++) {
            shader->addOption(assign->GetShaderOptionName(j), std::atoi(assign->GetShaderOptionValue(j)));
        }
        shader->m_IsFresh = false;
        shader->selectProgram();
    }
    return shader;
}

/**
 * Creates a "tessellation" shader for each material of `model`, named "<archive>_<model>" of the material's
 * shader and given its options, and the constants.
 */
void TessellationComponent::setup(models::DefaultObj* model) {
    m_Model = model;
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(model->getG3dModel());
    for (s32 i = 0; i < g3d->GetMaterialCount(); i++) {
        const nn::g3d::ResShaderAssign* assign = g3d->GetMaterial(i)->GetResource()->GetShaderAssign();
        char name[0x100];
        std::snprintf(name, sizeof(name), "%s_%s", assign->GetShaderArchiveName(), assign->GetShadingModelName());
        std::shared_ptr<Shader> shader = CreateTessellationShader(assign, name);
        m_Shaders.emplace_back(shader);
    }
    m_Constants.initialize(m_Model->m_BufferMemory, sizeof(Constants));
    m_Constants.zero();
}

/** The program of the tessellation shader of shape `shapeIndex`'s material (the material has one). */
static nn::g3d::ResShaderProgram* FindShapeProgram(TessellationComponent* component, s32 shapeIndex) {
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(component->m_Model->getG3dModel());
    s32 materialIndex = g3d->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    return component->m_Shaders[materialIndex]->m_Program;
}

/** Writes the constants. */
void TessellationComponent::calc() {
    Constants* constants = m_Constants.map<Constants>();
    float32x4_t position = m_Model->m_Translate->m_Vec;
    constants->m_Position[0] = position[0];
    constants->m_Position[1] = position[1];
    constants->m_Position[2] = position[2];
    if (m_Model->isPeraChara()) {
        const bool* bits = static_cast<models::PeraChara*>(m_Model)->m_YFlipBits;
        u32 mask = 0;
        for (s32 i = 0; i < 10; i++) {
            mask |= bits[i] << i;
        }
        constants->m_YFlipBits = mask;
        constants->m_Factor = m_Factor;
    }
    m_Constants.unmap();
}

/** The camera's constants for the domain stage. */
static void SetCameraConstants(CommandBuffer& buffer, const Camera* camera) {
    nn::gfx::GpuAddress address;
    camera->m_Uniform.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(2, nn::gfx::ShaderStage_Domain, address, 0x1f0);
}

/**
 * Binds the material's tessellation shader, the patch and levels and the constants for the draws of
 * COLLECT_TYPE_DEFAULT and COLLECT_TYPE_GFX_FILTER_MASK.
 */
void TessellationComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (!m_Enabled || (collectType & ~2ull) != COLLECT_TYPE_DEFAULT) {
        return;
    }
    if (!UsesTessellation(this) || FindShapeProgram(this, shapeIndex) == nullptr) {
        return;
    }
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    s32 materialIndex = g3d->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    if (collectType == COLLECT_TYPE_GFX_FILTER_MASK) {
        m_Model->m_Materials[materialIndex]->m_Shaders[0]->m_Program->Load(&buffer.current());
    }
    const Shader* shader = m_Shaders[materialIndex].get();
    s32 current = buffer.m_Current;
    const nn::gfx::TShader<nn::gfx::DefaultApi>* program =
        static_cast<const nn::gfx::TShader<nn::gfx::DefaultApi>*>(shader->m_Program->GetShader());
    buffer.m_Buffers[current].SetShader(program, TESSELLATION_STAGE_BITS);
    nvnCommandBufferSetPatchSize(buffer.currentNvn(), 3);
    f32 outer[4] = {m_OuterLevel, m_OuterLevel, m_OuterLevel, 0.0f};
    nvnCommandBufferSetOuterTessellationLevels(buffer.currentNvn(), outer);
    f32 inner[2] = {m_InnerLevel, 0.0f};
    nvnCommandBufferSetInnerTessellationLevels(buffer.currentNvn(), inner);
    nn::gfx::GpuAddress address;
    m_Constants.getGpuAddress(&address);
    buffer.current().SetConstantBuffer(11, nn::gfx::ShaderStage_Domain, address, sizeof(Constants));
    // Not for MODEL_SHADER_COMBINE and MODEL_SHADER_COMBINE_SHADING.
    if ((shaderType & ~1ull) != MODEL_SHADER_COMBINE) {
        SetCameraConstants(buffer, m_Model->m_Scene->m_Camera);
    }
}

/** Unbinds the hull and domain shaders again. */
void TessellationComponent::endShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (!m_Enabled || (collectType & ~2ull) != COLLECT_TYPE_DEFAULT) {
        return;
    }
    if (!UsesTessellation(this) || FindShapeProgram(this, shapeIndex) == nullptr) {
        return;
    }
    buffer.current().SetShader(nullptr, TESSELLATION_STAGE_BITS);
}

}  // namespace gfx
