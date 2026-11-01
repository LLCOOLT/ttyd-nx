// gfx::DecalRenderer, gfx::DecalRendererOnShadow.

#include "gfx/decal_renderer.h"

#include "gfx/param_archive.h"

namespace gfx {

bool DecalRenderer::destroy() {
    return true;
}

void DecalRenderer::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_OnForwardShadowOpacity = 0.5f;
        m_KururinEdgeColor = 0.9f;
    }
    archive.pushPrefix("decal");
    archive.exchange("OnForward_ShadowOpacity", &m_OnForwardShadowOpacity, m_OnForwardShadowOpacity);
    archive.pushPrefix("kururin");
    archive.exchange("EdgeColor", &m_KururinEdgeColor, m_KururinEdgeColor);
    archive.popPrefix();
    archive.popPrefix();
}

bool DecalRendererOnShadow::destroy() {
    return true;
}

}  // namespace gfx
