// The destructors of the model components that own nothing.

#include "gfx/model_component.h"

namespace gfx {

ReplaceAlbedoComponent::~ReplaceAlbedoComponent() {}

PlaneClipComponent::~PlaneClipComponent() {}

OceanClipComponent::~OceanClipComponent() {}

HighlightCoatingComponent::~HighlightCoatingComponent() {}

ProbeTranslateComponent::~ProbeTranslateComponent() {}

StarEffectComponent::~StarEffectComponent() {}

ExtraEmissionComponent::~ExtraEmissionComponent() {}

PeraShadowComponent::~PeraShadowComponent() {}

void PeraShadowComponent::calc() {}

void PeraShadowComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {}

MapOpenComponent::~MapOpenComponent() {}

EventFilterComponent::~EventFilterComponent() {}

void EventFilterComponent::beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) {}

}  // namespace gfx
