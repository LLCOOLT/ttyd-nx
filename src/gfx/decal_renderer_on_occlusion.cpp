// gfx::DecalRendererOnOcclusion.

#include "gfx/decal_renderer_on_occlusion.h"

#include "gfx/param_archive.h"

namespace gfx {

bool DecalRendererOnOcclusion::destroy() {
    return true;
}

void DecalRendererOnOcclusion::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Opacity = 0.5f;
    }
    switch (m_Pass) {
    case PASS_OCCLUSION:
        archive.pushPrefix("occlusiondecal");
        break;
    case PASS_POST_LIGHTING:
        archive.pushPrefix("occlusiondecal_postlighting");
        break;
    }
    exchangeVisible(archive);
    archive.popPrefix();
    if (m_OpacitySource == nullptr || archive.m_IsReading) {
        archive.pushPrefix("occlusiondecal");
        archive.exchange("opacity", &m_Opacity, m_Opacity);
        archive.popPrefix();
    }
}

}  // namespace gfx
