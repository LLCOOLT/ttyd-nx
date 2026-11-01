#pragma once

// gfx::ModelComponent: an optional behaviour of a model (RTTI: about 50 gfx::*Component classes
// derive from it, each with a five-slot vtable). The model keeps its components in a map and
// creates them on demand (0x7100260558). Slots 2-4 are empty in the base (0x71003a96cc,
// 0x71003a96d0, 0x71003a96d4); their names describe how the overrides use them.

#include "gfx/command_buffer.h"
#include "types.h"

namespace gfx {

namespace models {
class DefaultObj;
}

class ModelComponent {
public:
    virtual ~ModelComponent() {}
    // Per-frame update of the model's materials (slot 2, no arguments).
    virtual void calc() {}
    // Sets the component's shader parameters for a draw with `type` (slot 3).
    virtual void setupShader(CommandBuffer& buffer, ModelShaderType type) {}
    // Sets per-shape state before shape `shapeIndex` is drawn with `type` (slot 4).
    virtual void setupShape(CommandBuffer& buffer, s32 pass, ModelShaderType type, s32 shapeIndex) {}
};

// Components without members of their own: the destructors are empty.

class ReplaceAlbedoComponent : public ModelComponent {
public:
    ~ReplaceAlbedoComponent() override;  // 0x71003aa478
};

class PlaneClipComponent : public ModelComponent {
public:
    ~PlaneClipComponent() override;  // 0x71003ad3e0
};

class OceanClipComponent : public ModelComponent {
public:
    ~OceanClipComponent() override;  // 0x71003af724
};

class SparklyCoatingComponent : public ModelComponent {
public:
    ~SparklyCoatingComponent() override;  // 0x71003ae61c
    void calc() override;                 // 0x71003ae648
};

class HighlightCoatingComponent : public ModelComponent {
public:
    ~HighlightCoatingComponent() override;  // 0x71003ae8fc
    void calc() override;                   // 0x71003ae928
};

class ProbeTranslateComponent : public ModelComponent {
public:
    ~ProbeTranslateComponent() override;  // 0x7100965974
    void calc() override;                 // 0x71009659a0
};

class StarEffectComponent : public ModelComponent {
public:
    ~StarEffectComponent() override;  // 0x7100965a04
    void calc() override;             // 0x7100965a30
};

class ExtraEmissionComponent : public ModelComponent {
public:
    ~ExtraEmissionComponent() override;  // 0x71009dec34
    void calc() override;                // 0x71009dec60
};

class PeraShadowComponent : public ModelComponent {
public:
    ~PeraShadowComponent() override;  // 0x71009ed9e0
    void calc() override;             // 0x71009eda0c
    void setupShader(CommandBuffer& buffer, ModelShaderType type) override;  // 0x71009ede00
};

class MapOpenComponent : public ModelComponent {
public:
    ~MapOpenComponent() override;  // 0x71009f0a58
    void calc() override;          // 0x71009f0a84
};

class EventFilterComponent : public ModelComponent {
public:
    ~EventFilterComponent() override;  // 0x71009f3aec
    void setupShader(CommandBuffer& buffer, ModelShaderType type) override;  // 0x71009f3b18
};

}  // namespace gfx
