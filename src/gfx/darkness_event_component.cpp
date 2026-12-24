// gfx::DarknessEventComponent: marks the shapes of a model for gfx::DarknessFilter. The enumerators are named
// after the chr script functions that set them.

#include "gfx/darkness_event_component.h"

namespace gfx {

DarknessEventComponent::DarknessEventComponent() = default;

DarknessEventComponent::~DarknessEventComponent() {}

/** The mask type of shape `shapeIndex`, or null while the component is attached to no model. */
DarknessEventComponent::MaskType* DarknessEventComponent::getMaskType(s32 shapeIndex) {
    return m_MaskTypes.empty() ? nullptr : &m_MaskTypes[shapeIndex];
}

}  // namespace gfx
