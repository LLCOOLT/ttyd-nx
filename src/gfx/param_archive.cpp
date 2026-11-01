// gfx::RenderObj::exchangeVisible. Only inlined copies exist (ThinLTO inlines it into each
// exchangeParams).

#include "gfx/param_archive.h"

namespace gfx {

bool RenderObj::exchangeVisible(ParamArchive& archive) {
    if (!archive.m_IsReading) {
        bool visible = !isHiddenByParams();
        archive.exchange("visible", &visible, visible);
        return visible;
    }
    bool visible = m_IsVisible;
    archive.exchange("visible", &visible, visible);
    setHiddenByParams(!visible);
    return visible;
}

}  // namespace gfx
