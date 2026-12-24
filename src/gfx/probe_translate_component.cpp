// gfx::ProbeTranslateComponent: moves the light probes along with a locator of a model.

#include "gfx/model_component.h"

#include "gfx/lct/locator.h"
#include "gfx/manager.h"
#include "gfx/models/default_obj.h"

namespace gfx {

ProbeTranslateComponent::~ProbeTranslateComponent() {}

/**
 * While the model is shown, moves the renderer's probe follow position: to zero in follow mode 0, to the
 * locator in mode 1.
 */
void ProbeTranslateComponent::calc() {
    if (m_Model == nullptr || (m_Model->m_HideFlags & RenderObj::HIDE_MASK) != 0) {
        return;
    }
    Renderer* renderer = g_Manager->m_Renderer;
    if (renderer->m_ProbeFollowMode != Renderer::PROBE_FOLLOW_NOTHING) {
        if (renderer->m_ProbeFollowMode == Renderer::PROBE_FOLLOW_LOCATOR) {
            // FAKE: the locator's position is copied as a whole vector, with the number behind it.
            renderer->m_ProbeFollowPosition = *reinterpret_cast<const nn::util::Vector3fType*>(&m_Locator->m_WorldPos);
        }
    } else {
        renderer->m_ProbeFollowPosition = nn::util::Vector3f::ConstantZero;
    }
}

}  // namespace gfx
