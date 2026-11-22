// gfx::ModelReflectionComponent.

#include "gfx/model_reflection_component.h"

namespace gfx {

static_assert(offsetof(ModelReflectionComponent, m_Ctrl) == 0x20, "");

ModelReflectionComponent::~ModelReflectionComponent() {
    m_Finalizer.finalize();
    m_Ctrl->m_Finalizer.finalize();
}

}  // namespace gfx
