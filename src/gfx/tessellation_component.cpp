// gfx::TessellationComponent.

#include "gfx/tessellation_component.h"

namespace gfx {

TessellationComponent::~TessellationComponent() {
    m_Constants.finalize();
}

}  // namespace gfx
