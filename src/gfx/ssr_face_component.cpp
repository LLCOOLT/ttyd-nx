// gfx::SsrFaceComponent.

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

// Whether shader option `name` of `assign` is set and not "0".
static inline bool ReadFlagOption(const nn::g3d::ResShaderAssign* assign, const char* name) {
    const char* value = assign->FindShaderOption(name);
    return value != nullptr && std::atoi(value) != 0;
}

// 0x7100a7d27c
void SsrFaceComponent::addShape(s32 shapeIndex) {
    nn::g3d::ModelObj* g3d = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    u16 materialIndex = g3d->GetShape(shapeIndex)->GetResource()->GetMaterialIndex();
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    const nn::g3d::ResShaderAssign* assign = resModel->GetMaterial(materialIndex)->GetShaderAssign();
    m_Shapes.push_back(
        {shapeIndex, ReadFlagOption(assign, "apply_reflection_face"), ReadFlagOption(assign, "apply_ssr_texture")});
}

// 0x7100a7d464
void SsrFaceComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    const Shape* shape = m_Shapes.data();
    const Shape* end = shape + m_Shapes.size();
    for (; shape != end; shape++) {
        if (shape->m_ShapeIndex == shapeIndex) {
            break;
        }
    }
    if (shape == end) {
        return;
    }
    ReflectionObj* reflection = m_Renderer;
    if (reflection == nullptr) {
        return;
    }
    nn::gfx::GpuAddress address;
    if (shape->m_ApplyReflectionFace) {
        reflection->m_UniformBuffers[1].getGpuAddress(&address);
    } else if (shape->m_ApplySsrTexture) {
        reflection->m_UniformBuffers[0].getGpuAddress(&address);
    } else {
        if (reflection->m_FaceTargetIndex < 0) {
            return;
        }
        reflection->m_UniformBuffers[1].getGpuAddress(&address);
        buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, 0x950);
        buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, 0x950);
        buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Compute, address, 0x950);
        return;
    }
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Vertex, address, 0x950);
    buffer.current().SetConstantBuffer(0xb, nn::gfx::ShaderStage_Pixel, address, 0x950);
}

}  // namespace gfx
