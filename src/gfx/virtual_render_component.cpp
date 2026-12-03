// gfx::VirtualRenderComponent.

#include "gfx/virtual_render_component.h"

#include <vector>

#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
#include "nn/g3d/g3d_ModelObj.h"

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

// 0x71009dddc0
void VirtualRenderComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (collectType != 0x14 || !m_Enable) {
        return;
    }
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    s32 materialIndex = resModel->GetShape(shapeIndex)->GetMaterialIndex();
    const nn::g3d::ResShaderAssign* assign = m_Model->m_Materials[materialIndex]->m_ShaderAssign;
    std::string archive(assign->GetShaderArchiveName());
    std::string shadingModel(assign->GetShadingModelName());
    std::shared_ptr<Shader> shader;
    if (shadingModel == "pera" || shadingModel == "mario") {
        const char* thickness = assign->FindShaderOption("thickness");
        shader = thickness != nullptr && *thickness == '1' ? m_ThickPeraShader : m_PeraShader;
    } else if (archive == "base") {
        shader = m_BaseShader;
    } else {
        shader = m_PeraShader;
    }
    shader->load(buffer.current());
}

// 0x71009de134
const nn::g3d::Aabb& VirtualRenderComponent::calcBounds() {
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    size_t count = g3dModel->GetShapeCount();
    nn::g3d::Aabb bounds;
    if (count != 0) {
        std::vector<nn::g3d::Aabb> shapeBounds;
        shapeBounds.resize(count);
        for (size_t i = 0; i < count; i++) {
            const nn::g3d::ShapeObj* shape = g3dModel->GetShape(i);
            if (shape->IsRigidBody()) {
                const nn::g3d::Aabb* submeshBounds = shape->GetSubMeshBoundingArray();
                const nn::util::Vector3fType& offset = m_Model->m_Shapes[i]->m_BoundsOffset;
                nn::g3d::Aabb& box = shapeBounds[i];
                box = submeshBounds[0];
                box.min._v = vaddq_f32(box.min._v, offset._v);
                box.max._v = vaddq_f32(box.max._v, offset._v);
                for (s32 j = 1; j < shape->GetResource()->GetSubMeshCount(); j++) {
                    box.Merge(box, submeshBounds[j]);
                }
            }
            if (i == 0) {
                bounds = shapeBounds[0];
            } else {
                bounds.Merge(bounds, shapeBounds[i]);
            }
        }
    }
    m_Bounds = bounds;
    return m_Bounds;
}

}  // namespace gfx
