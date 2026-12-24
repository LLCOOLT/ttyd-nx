#pragma once

// gfx::TwoPassTransparentComponent: fades the shapes of a model that are drawn in the two-pass
// transparent category. Member names are invented.

#include <vector>

#include "gfx/model_component.h"
#include "types.h"

namespace gfx {

/** Fades the shapes of a model that gfx::TwoPassTransparent draws. */
class TwoPassTransparentComponent : public ModelComponent {
public:
    static const u16 KIND = 0x11;  // chr::SetAlphaToTargetShapes looks it up

    ~TwoPassTransparentComponent() override;

    /**
     * Collects the shapes of `model` in RENDER_CATEGORY_TWO_PASS_TRANSPARENT and makes them opaque (called
     * once by the model's component factory).
     */
    void initialize(models::DefaultObj* model);
    /**
     * Sets the opacity of the shapes, limited to 0..1: below 1 they are drawn in
     * RENDER_CATEGORY_TWO_PASS_TRANSPARENT with 1 - opacity in their clip parameters, at 1 in the default
     * category.
     */
    void setOpacity(f32 opacity);

    models::DefaultObj* m_Model = nullptr;  // 0x08
    std::vector<u32> m_Shapes;              // 0x10: the shapes faded
    f32 m_Opacity = 1.0f;                   // 0x28
};
static_assert(sizeof(TwoPassTransparentComponent) == 0x30, "TwoPassTransparentComponent layout");
static_assert(offsetof(TwoPassTransparentComponent, m_Model) == 0x8, "TwoPassTransparentComponent layout");
static_assert(offsetof(TwoPassTransparentComponent, m_Opacity) == 0x28, "TwoPassTransparentComponent layout");

}  // namespace gfx
