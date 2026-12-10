// The destructors of the model components that own nothing.

#include "gfx/model_component.h"

namespace gfx {

PlaneClipComponent::~PlaneClipComponent() {}

OceanClipComponent::~OceanClipComponent() {}

EventFilterComponent::~EventFilterComponent() {}

void EventFilterComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {}

}  // namespace gfx
