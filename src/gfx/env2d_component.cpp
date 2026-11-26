// gfx::Env2dComponent.

#include "gfx/env2d_component.h"

namespace gfx {

Env2dComponent::~Env2dComponent() {}

void Env2dComponent::addShape(s32 shapeIndex, s32 slot) {
    if (m_ShapeSlots.find(shapeIndex) != m_ShapeSlots.end()) {
        return;
    }
    m_ShapeSlots[shapeIndex] = slot;
}

}  // namespace gfx
