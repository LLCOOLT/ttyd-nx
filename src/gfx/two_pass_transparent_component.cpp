// gfx::TwoPassTransparentComponent.

#include "gfx/two_pass_transparent_component.h"

#include <algorithm>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

TwoPassTransparentComponent::~TwoPassTransparentComponent() {}

void TwoPassTransparentComponent::initialize(models::DefaultObj* model) {
    m_Model = model;
    size_t count = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetShapeCount();
    for (size_t i = 0; i < count; i++) {
        if (m_Model->m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY) {
            u32 shapeIndex = i;
            m_Shapes.push_back(shapeIndex);
        }
    }
    setOpacity(1.0f);
}

void TwoPassTransparentComponent::setOpacity(f32 opacity) {
    f32 clamped = std::min(std::max(opacity, 0.0f), 1.0f);
    m_Opacity = clamped;
    for (u32 shapeIndex : m_Shapes) {
        m_Model->m_Shapes[shapeIndex]->m_RenderCategory = m_Opacity < 1.0f ? RENDER_CATEGORY : Shape::RENDER_CATEGORY_NONE;
        models::ShapeDraw* draw = m_Model->findShapeDraw(shapeIndex);
        if (draw != nullptr) {
            draw->m_Params->m_ClipParams[0] = 0.0f;
            draw->m_Params->m_ClipParams[1] = 0.0f;
            draw->m_Params->m_ClipParams[2] = 0.0f;
            draw->m_Params->m_ClipParams[3] = 1.0f - clamped;
            draw->m_ParamsWriteCount = 2;
        }
    }
}

}  // namespace gfx
