// gfx::OmniShadow.

#include "gfx/omni_shadow.h"

#include "gfx/manager.h"
#include "gfx/param_archive.h"

namespace gfx {

bool OmniShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void OmniShadow::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("omni_shadow");
    archive.exchange("spotLightShdowDarkness", &m_SpotLightShadowDarkness, m_SpotLightShadowDarkness);
    archive.exchange("omniShadowBias", &m_OmniShadowBias, m_OmniShadowBias);
    archive.exchange("clipDistance", &m_ClipDistance, m_ClipDistance);
    archive.exchange("offsetOmniCameraDir", &m_OffsetsOmniCameraDir, m_OffsetsOmniCameraDir);
    archive.popPrefix();
}

}  // namespace gfx
