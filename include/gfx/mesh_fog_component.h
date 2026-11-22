#pragma once

// gfx::MeshFogComponent (RTTI name): a fog range for some of a model's shapes, written to their
// effect parameters each frame. Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class MeshFogComponent : public ModelComponent {
public:
    // The fog of one shape (12 bytes).
    struct ShapeFog {
        u32 m_ShapeIndex;  // 0x0
        f32 m_Start;       // 0x4
        f32 m_End;         // 0x8
    };

    ~MeshFogComponent() override;  // 0x7100948ff8
    // Writes each listed shape's range (0x71009490ac).
    void calc() override;

    models::DefaultObj* m_Model;       // 0x08
    std::vector<ShapeFog> m_ShapeFogs;  // 0x10
};

}  // namespace gfx
