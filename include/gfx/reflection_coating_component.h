#pragma once

// gfx::ReflectionCoatingComponent: binds a reflection texture to the shapes whose material has a
// "Coating" user value (RTTI name). Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "gfx/util/sampler.h"
#include "nn/gfx/gfx_DescriptorSlot.h"
#include "types.h"

namespace gfx {

class ReflectionCoatingComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components (DefaultObj::_createComponents).
    static const u16 KIND = 0x24;
    // A shape that is drawn with the coating.
    struct Coating {
        s32 m_ShapeIndex;                      // 0x00
        s32 m_SubIndex;                        // 0x04: the second index it was added with
        nn::gfx::DescriptorSlot m_TextureSlot;  // 0x08: the "DM" texture of the "Coating" value
    };

    ReflectionCoatingComponent();            // 0x7100a7f608
    ~ReflectionCoatingComponent() override;  // 0x7100a7f6e8

    // The shader type of the coating pass, the only one beginShape binds for.
    static const u64 COATING_SHADER_TYPE = 0x10;

    // Adds a coating for shape `shapeIndex` of `model` with the "DM" texture of its material's
    // "Coating" value (0x7100a7f7fc).
    void addCoating(models::DefaultObj* model, s32 shapeIndex, s32 subIndex);
    // Binds the shape's coating texture at slot 2 of the pixel stage (0x7100a7fca4).
    void beginShape(CommandBuffer& buffer, u64 shaderType, ModelShaderType collectType, s32 shapeIndex) override;

    models::DefaultObj* m_Model = nullptr;  // 0x08: the first model a coating was added for
    std::vector<Coating> m_Coatings;        // 0x10
    util::Sampler m_Sampler;                // 0x28: trilinear
};
static_assert(sizeof(ReflectionCoatingComponent) == 0xa8, "ReflectionCoatingComponent layout");
static_assert(offsetof(ReflectionCoatingComponent, m_Model) == 0x8, "ReflectionCoatingComponent layout");
static_assert(offsetof(ReflectionCoatingComponent, m_Sampler) == 0x28, "ReflectionCoatingComponent layout");
static_assert(sizeof(ReflectionCoatingComponent::Coating) == 0x10, "ReflectionCoatingComponent::Coating layout");
static_assert(offsetof(ReflectionCoatingComponent::Coating, m_TextureSlot) == 0x8,
              "ReflectionCoatingComponent::Coating layout");

}  // namespace gfx
