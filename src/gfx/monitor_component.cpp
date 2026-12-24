// gfx::MonitorComponent: a shape of a model that shows a picture as a monitor does, with a filter over it.

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <string>

#include "gfx/model_component.h"
#include "gfx/models/default_obj.h"
#include "gfx/shader.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

/** Converts an sRGB channel to linear. */
static inline f32 SrgbToLinear(f32 value) {
    if (value <= 0.04045f) {
        return value / 12.92f;
    }
    return powf((value + 0.055f) / 1.055f, 2.4f);
}

MonitorComponent::MonitorComponent() = default;

MonitorComponent::~MonitorComponent() {
    m_Constants.finalize();
}

/** Writes the filter to shape m_ShapeIndex's parameters and m_ScreenParams to the constants. */
void MonitorComponent::calc() {
    f32 r = SrgbToLinear(m_FilterColor.GetX());
    f32 g = SrgbToLinear(m_FilterColor.GetY());
    f32 b = SrgbToLinear(m_FilterColor.GetZ());
    f32 blend = m_FilterBlend;
    f32 brightness = exp2f(m_FilterBrightness);
    m_Model->setShapeEffectParams(m_ShapeIndex, r, g, b);
    m_Model->setShapeClipParams(m_ShapeIndex, blend, brightness, 0.0f, 0.0f);
    f32* constants = m_Constants.map<f32>();
    memcpy(constants, m_ScreenParams, sizeof(m_ScreenParams));
    m_Constants.unmap();
}

/**
 * Loads the shader for the filter and the target, and binds the constants to slot 11 of the vertex and pixel
 * stages, for shape m_ShapeIndex.
 */
void MonitorComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (m_ShapeIndex != shapeIndex) {
        return;
    }
    if (m_FilterEnable) {
        (!m_TargetUi ? m_FilterShader : m_TargetUiFilterShader)->m_Program->Load(&buffer.current());
    } else if (m_TargetUi) {
        m_TargetUiShader->m_Program->Load(&buffer.current());
    }
    s32 current = buffer.m_Current;
    nn::gfx::GpuAddress address;
    m_Constants.getGpuAddress(&address);
    nn::gfx::CommandBuffer& cmd = buffer.m_Buffers[current];
    cmd.SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, 0x10);
    cmd.SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, 0x10);
}

/** A "forward"/"monitor" shader with the static options of `assign`. */
static std::shared_ptr<Shader> CreateMonitorShader(const nn::g3d::ResShaderAssign* assign) {
    std::shared_ptr<Shader> shader = std::make_shared<Shader>("forward", "monitor");
    for (s32 i = 0; i < assign->GetShaderOptionCount(); i++) {
        shader->addOption(assign->GetShaderOptionName(i), atoi(assign->GetShaderOptionValue(i)));
    }
    return shader;
}

/**
 * Binds the component to shape `shapeIndex` of `model` and creates its shaders from the options of the
 * shape's material (DefaultObj::_createComponents).
 */
void MonitorComponent::initialize(models::DefaultObj* model, s32 shapeIndex) {
    m_Model = model;
    m_ShapeIndex = shapeIndex;
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(model->getResFile());
    s32 materialIndex = resModel->GetShape(shapeIndex)->GetMaterialIndex();
    const nn::g3d::ResShaderAssign* assign = m_Model->m_Materials[materialIndex]->m_ShaderAssign;
    // Read and not used.
    std::string archive(assign->GetShaderArchiveName());

    m_FilterShader = CreateMonitorShader(assign);
    m_FilterShader->addOption("enable_filter", 1);
    m_FilterShader->selectProgram();

    m_TargetUiShader = CreateMonitorShader(assign);
    m_TargetUiShader->addOption("target_ui", 1);
    m_TargetUiShader->selectProgram();

    m_TargetUiFilterShader = CreateMonitorShader(assign);
    m_TargetUiFilterShader->addOption("target_ui", 1);
    m_TargetUiFilterShader->addOption("enable_filter", 1);
    m_TargetUiFilterShader->selectProgram();

    m_Constants.initialize(m_Model->m_BufferMemory, 0x10);
    m_Constants.zero();
}

}  // namespace gfx
