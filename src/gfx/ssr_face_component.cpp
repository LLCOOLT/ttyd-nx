// gfx::SsrFaceComponent: the shapes of a model whose material asks for the screen-space reflection
// ("apply_reflection_face", "apply_ssr_texture" in its user data).

#include "gfx/ssr_face_component.h"

#include <cstdlib>

#include "gfx/command_buffer.h"
#include "gfx/models/default_obj.h"
#include "gfx/reflection_obj.h"
#include "nn/g3d/g3d_MaterialObj.h"
#include "nn/g3d/g3d_ModelObj.h"
#include "nn/g3d/g3d_ShapeObj.h"

namespace gfx {

SsrFaceComponent::~SsrFaceComponent() {}

/** Whether shader option `name` of `assign` is set and not "0". */
static inline bool ReadFlagOption(const nn::g3d::ResShaderAssign* assign, const char* name) {
    const char* value = assign->FindShaderOption(name);
    return value != nullptr && std::atoi(value) != 0;
}

/** Adds shape `shapeIndex` with the options of its material. */
void SsrFaceComponent::addShape(s32 shapeIndex) {
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    u16 materialIndex = g3d->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    const nn::g3d::ResShaderAssign* assign = resModel->GetMaterial(materialIndex)->GetShaderAssign();
    m_Shapes.push_back(
        {shapeIndex, ReadFlagOption(assign, "apply_reflection_face"), ReadFlagOption(assign, "apply_ssr_texture")});
}

/** Binds the reflection's constants of the shape's kind. */
void SsrFaceComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    for (const Shape& shape : m_Shapes) {
        if (shape.m_ShapeIndex != shapeIndex) {
            continue;
        }
        ReflectionObj* reflection = m_Renderer;
        if (reflection == nullptr) {
            return;
        }
        if (shape.m_ApplyReflectionFace) {
            s32 current = buffer.m_Current;
            const UniformBuffer& uniforms = reflection->m_ModelUniforms;
            s32 index = uniforms.m_Current;
            nn::gfx::GpuAddress address;
            uniforms.m_Buffers[index].m_Buffer.GetGpuAddress(&address);
            buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, 0x950);
            buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, 0x950);
        } else if (shape.m_ApplySsrTexture) {
            s32 current = buffer.m_Current;
            const UniformBuffer& uniforms = reflection->m_SceneUniforms;
            s32 index = uniforms.m_Current;
            nn::gfx::GpuAddress address;
            uniforms.m_Buffers[index].m_Buffer.GetGpuAddress(&address);
            buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, 0x950);
            buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, 0x950);
        } else {
            if (reflection->m_FaceTargetIndex < 0) {
                return;
            }
            s32 current = buffer.m_Current;
            nn::gfx::GpuAddress address;
            reflection->m_ModelUniforms.getGpuAddress(&address);
            buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, 0x950);
            buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, 0x950);
            buffer.m_Buffers[current].SetConstantBuffer(0xb, nn::gfx::ShaderStage_Compute, address, 0x950);
        }
        return;
    }
}

}  // namespace gfx
