// gfx::RenderObj::exchangeVisible, in a file of its own.

#include "gfx/param_archive.h"

namespace gfx {

/** Exchanges the "visible" parameter as hide flag 1; true when the object is visible. */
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
