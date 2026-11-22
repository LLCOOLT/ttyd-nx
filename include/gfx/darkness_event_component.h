#pragma once

// gfx::DarknessEventComponent (RTTI: derives from gfx::ModelComponent): marks the shapes of a
// model for gfx::DarknessFilter. Only the mask type is declared; the class is not decompiled yet.
// The enumerator names follow the chr natives that set them (NAME_PROVENANCE.md).

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class DarknessEventComponent : public ModelComponent {
public:
    // How a shape takes part in the darkness filter's stencil mask (RTTI
    // gfx::DarknessEventComponent::MaskType: the draw elements point to the shape's value).
    enum MaskType : s32 {
        MASK_TYPE_FORCE_FAR = 1,               // SetDarknessFilter_ForceFar
        MASK_TYPE_NEAR_FILTER_RECEIVER = 2,    // SetDarknessFilter_NearFilterReceiver
    };

    ~DarknessEventComponent() override;  // 0x71009f38d0
};

}  // namespace gfx
