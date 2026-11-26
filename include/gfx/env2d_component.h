#pragma once

// gfx::Env2dComponent (RTTI name): binds the constants of gfx::Env2dObj's slots to the shapes of
// a model that were given one. Member names are invented (NAME_PROVENANCE.md).

#include <map>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class Env2dComponent : public ModelComponent {
public:
    ~Env2dComponent() override;  // 0x71009f3b1c
    // Slots 3 and 4 (0x71009f3b8c, 0x71009f3cec) bind the slot of the shape being drawn with
    // shader type 0 or 0x12; they take the shape index, a parameter ModelComponent's slots do not
    // declare yet, so they are not written here.

    // Gives shape `shapeIndex` the Env2dObj slot `slot`, unless it has one (0x71009f3e1c).
    void addShape(s32 shapeIndex, s32 slot);

    std::map<s32, s32> m_ShapeSlots;  // 0x08: Env2dObj slot by shape index
};

}  // namespace gfx
