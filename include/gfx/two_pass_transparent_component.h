#pragma once

// gfx::TwoPassTransparentComponent (RTTI name): fades the shapes of a model that are drawn in the
// two-pass transparent category. Member names are invented (NAME_PROVENANCE.md).

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

class TwoPassTransparentComponent : public ModelComponent {
public:
    static const u16 KIND = 0x11;  // chr::SetAlphaToTargetShapes looks it up

    // The render category (Shape::m_RenderCategory) of the shapes the component fades; a shape
    // drawn opaque is put back in category 0.
    static const s32 RENDER_CATEGORY = 0x17;

    ~TwoPassTransparentComponent() override;  // 0x71003ae28c

    // Collects the shapes of `model` in RENDER_CATEGORY and makes them opaque (0x71003ae340;
    // called once by the model's component factory).
    void initialize(models::DefaultObj* model);
    // Sets the opacity of the shapes, limited to 0..1: below 1 they are drawn in RENDER_CATEGORY
    // with 1 - opacity in their clip parameters (0x71003ae544).
    void setOpacity(f32 opacity);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<u32> m_Shapes;              // 0x10: the shapes faded
    f32 m_Opacity = 1.0f;                   // 0x28
};
static_assert(sizeof(TwoPassTransparentComponent) == 0x30, "TwoPassTransparentComponent layout");
static_assert(offsetof(TwoPassTransparentComponent, m_Model) == 0x8, "TwoPassTransparentComponent layout");
static_assert(offsetof(TwoPassTransparentComponent, m_Opacity) == 0x28, "TwoPassTransparentComponent layout");

}  // namespace gfx
