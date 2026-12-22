// gfx::DarknessEventComponent.

#include "gfx/darkness_event_component.h"

namespace gfx {

DarknessEventComponent::DarknessEventComponent() = default;

// 0x71009f38d0
DarknessEventComponent::~DarknessEventComponent() {}

DarknessEventComponent::MaskType* DarknessEventComponent::getMaskType(s32 shapeIndex) {
    return m_MaskTypes.empty() ? nullptr : &m_MaskTypes[shapeIndex];
}

}  // namespace gfx
