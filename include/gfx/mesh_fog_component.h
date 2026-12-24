#pragma once

// gfx::MeshFogComponent: a fog range for some of a model's shapes, written to their effect
// parameters each frame. Member names are invented.

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

/** Gives chosen shapes of a model a fog range of their own. */
class MeshFogComponent : public ModelComponent {
public:
    // Its key in ModelObj::m_Components.
    static const u16 KIND = 0x2b;
    /** The fog of one shape (12 bytes). */
    struct ShapeFog {
        u32 m_ShapeIndex;  // 0x0
        f32 m_Start;       // 0x4
        f32 m_End;         // 0x8
    };

    MeshFogComponent();
    ~MeshFogComponent() override;
    /** Writes each listed shape's range. */
    void calc() override;
    /** Adds the fog of a shape from the "MeshFogParams" user data of the shape's bone. */
    void addShape(models::DefaultObj* model, s32 shapeIndex);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<ShapeFog> m_ShapeFogs;  // 0x10
};
static_assert(sizeof(MeshFogComponent) == 0x28, "MeshFogComponent layout");
static_assert(offsetof(MeshFogComponent, m_Model) == 0x8, "MeshFogComponent layout");
static_assert(offsetof(MeshFogComponent, m_ShapeFogs) == 0x10, "MeshFogComponent layout");
static_assert(sizeof(MeshFogComponent::ShapeFog) == 0xc, "MeshFogComponent::ShapeFog layout");
static_assert(offsetof(MeshFogComponent::ShapeFog, m_End) == 0x8, "MeshFogComponent::ShapeFog layout");

}  // namespace gfx
