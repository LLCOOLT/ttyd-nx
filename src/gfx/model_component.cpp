// The destructors of the model components (gfx::ModelComponent) that own nothing.

#include "gfx/model_component.h"

namespace gfx {

PlaneClipComponent::~PlaneClipComponent() {}

OceanClipComponent::~OceanClipComponent() {}

EventFilterComponent::~EventFilterComponent() {}

/** Has nothing to bind: gfx::EventFilter draws the shapes that have the component. */
void EventFilterComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {}

}  // namespace gfx
