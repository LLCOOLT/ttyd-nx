// gfx::VirtualRenderComponent: draws a model's "pera", "mario" and "base" materials with the "virtual"
// shaders.

#include "gfx/virtual_render_component.h"

#include <vector>

#include "gfx/models/default_obj.h"
#include "gfx/shape.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

VirtualRenderComponent::VirtualRenderComponent() {
    m_PeraShaders[0] = std::make_shared<Shader>("virtual", "pera");
    m_PeraShaders[0]->addOption("thickness", 0);
    m_PeraShaders[0]->selectProgram();
    m_PeraShaders[1] = std::make_shared<Shader>("virtual", "pera");
    m_PeraShaders[1]->addOption("thickness", 1);
    m_PeraShaders[1]->selectProgram();
    m_BaseShader = std::make_shared<Shader>("virtual", "base");
    m_BaseShader->selectProgram();
}

VirtualRenderComponent::~VirtualRenderComponent() {}

/** Has nothing to update. */
void VirtualRenderComponent::calc() {}

/** The shader for the material's shading model: pera and mario by their thickness option. */
// FAKE: an invented function, not static, so that it is only inlined at the link.
std::shared_ptr<Shader> SelectVirtualShader(const VirtualRenderComponent* component,
                                            const nn::g3d::ResShaderAssign* assign) {
    std::string archive(assign->GetShaderArchiveName());
    std::string shadingModel(assign->GetShadingModelName());
    if (shadingModel == "pera" || shadingModel == "mario") {
        const char* thickness = assign->FindShaderOption("thickness");
        return component->m_PeraShaders[thickness != nullptr && *thickness == '1'];
    }
    if (archive == "base") {
        return component->m_BaseShader;
    }
    return component->m_PeraShaders[0];
}

/**
 * While m_Enable is set, loads for COLLECT_TYPE_VIRTUAL the "virtual" shader for the shape's material, picked
 * by its shading model ("pera" and "mario" by their "thickness" option) and archive ("base").
 */
void VirtualRenderComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {
    if (collectType != COLLECT_TYPE_VIRTUAL || !m_Enable) {
        return;
    }
    const nn::g3d::ResModel* resModel = static_cast<const nn::g3d::ResModel*>(m_Model->getResFile());
    s32 materialIndex = resModel->GetShape(shapeIndex)->GetMaterialIndex();
    const nn::g3d::ResShaderAssign* assign = m_Model->m_Materials[materialIndex]->m_ShaderAssign;
    std::shared_ptr<Shader> shader = SelectVirtualShader(this, assign);
    shader->load(buffer.current());
}

/**
 * Merges the submesh boxes of the model's rigid shapes, moved by each shape's offset, into m_Bounds and
 * returns it (called by gfx::VirtualScene).
 */
const nn::g3d::Aabb& VirtualRenderComponent::calcBounds() {
    nn::g3d::ModelObj* g3dModel = static_cast<nn::g3d::ModelObj*>(m_Model->getG3dModel());
    int count = g3dModel->GetShapeCount();
    nn::g3d::Aabb bounds;
    {
        std::vector<nn::g3d::Aabb> shapeBounds;
        if (count != 0) {
            shapeBounds.resize(count);
            for (int i = 0; i < count; i++) {
                const nn::g3d::ShapeObj* shape = g3dModel->GetShape(i);
                if (shape->IsRigidBody()) {
                    const nn::g3d::Aabb* submeshBounds = shape->GetSubMeshBoundingArray();
                    const nn::util::Vector3fType& offset = m_Model->m_Shapes[i]->m_BoundsOffset;
                    shapeBounds[i].min = submeshBounds[0].min;
                    shapeBounds[i].max = submeshBounds[0].max;
                    shapeBounds[i].min._v = vaddq_f32(offset._v, shapeBounds[i].min._v);
                    nn::g3d::Aabb& box = shapeBounds[i];
                    box.max._v = vaddq_f32(offset._v, box.max._v);
                    for (s32 j = 1; j < shape->GetResource()->GetSubMeshCount(); j++) {
                        shapeBounds[i].Merge(shapeBounds[i], submeshBounds[j]);
                    }
                }
                if (i != 0) {
                    bounds.Merge(bounds, shapeBounds[i]);
                } else {
                    bounds = shapeBounds[0];
                }
            }
        }
    }
    m_Bounds = bounds;
    return m_Bounds;
}

}  // namespace gfx
