// gfx::TwoPassTransparentComponent: fades the shapes of a model that are drawn in the two-pass transparent
// category.

#include "gfx/two_pass_transparent_component.h"

#include <algorithm>

#include "gfx/models/default_obj.h"
#include "nn/g3d/g3d_ModelObj.h"

namespace gfx {

TwoPassTransparentComponent::~TwoPassTransparentComponent() {}

/**
 * Collects the shapes of `model` in RENDER_CATEGORY_TWO_PASS_TRANSPARENT and makes them opaque (called once
 * by the model's component factory).
 */
void TwoPassTransparentComponent::initialize(models::DefaultObj* model) {
    m_Model = model;
    size_t count = static_cast<nn::g3d::ModelObj*>(model->getG3dModel())->GetShapeCount();
    for (size_t i = 0; i < count; i++) {
        if (m_Model->m_Shapes[i]->m_RenderCategory == RENDER_CATEGORY_TWO_PASS_TRANSPARENT) {
            u32 shapeIndex = i;
            m_Shapes.push_back(shapeIndex);
        }
    }
    setOpacity(1.0f);
}

/**
 * Sets the opacity of the shapes, limited to 0..1: below 1 they are drawn in
 * RENDER_CATEGORY_TWO_PASS_TRANSPARENT with 1 - opacity in their clip parameters.
 */
void TwoPassTransparentComponent::setOpacity(f32 opacity) {
    f32 clamped = std::min(std::max(opacity, 0.0f), 1.0f);
    m_Opacity = clamped;
    for (u32 shapeIndex : m_Shapes) {
        m_Model->m_Shapes[shapeIndex]->m_RenderCategory =
            m_Opacity < 1.0f ? RENDER_CATEGORY_TWO_PASS_TRANSPARENT : RENDER_CATEGORY_DEFAULT;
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
