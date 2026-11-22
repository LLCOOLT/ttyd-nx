// gfx::ModelTranslucentComponent.

#include "gfx/model_translucent_renderer.h"

namespace gfx {

static_assert(offsetof(ModelTranslucentCtrl, m_Uniforms) == 0x20, "");
static_assert(offsetof(ModelTranslucentCtrl, m_Memory) == 0x248, "");

ModelTranslucentComponent::~ModelTranslucentComponent() {
    // Finalizes the shared graphics objects, once (the memory pointer says whether they exist).
    ModelTranslucentCtrl* ctrl = m_Ctrl.get();
    if (ctrl->m_Memory != nullptr) {
        ctrl->m_Finalizer.finalize();
        ctrl->m_Memory->destroy();
        ctrl->m_Memory = nullptr;
        for (UniformBuffer& uniform : ctrl->m_Uniforms) {
            uniform.finalize();
        }
    }
}

}  // namespace gfx
