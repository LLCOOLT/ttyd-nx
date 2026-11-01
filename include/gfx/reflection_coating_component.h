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
    // A shape that is drawn with the coating.
    struct Coating {
        s32 m_ShapeIndex;                      // 0x00
        s32 m_SubIndex;                        // 0x04: the second index it was added with
        nn::gfx::DescriptorSlot m_TextureSlot;  // 0x08: the "DM" texture of the "Coating" value
    };

    ReflectionCoatingComponent();            // 0x7100a7f608
    ~ReflectionCoatingComponent() override;  // 0x7100a7f6e8

    // Not decompiled yet: 0x7100a7f7fc adds a coating for a shape, slot 3 (0x7100a7fca4) binds
    // the textures.

    models::DefaultObj* m_Model = nullptr;  // 0x08: the first model a coating was added for
    std::vector<Coating> m_Coatings;        // 0x10
    util::Sampler m_Sampler;                // 0x28: trilinear
};

}  // namespace gfx
