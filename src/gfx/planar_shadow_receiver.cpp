// gfx::PlanarShadowReceiver.

#include "gfx/planar_shadow_receiver.h"

#include "gfx/manager.h"
#include "gfx/param_archive.h"

namespace gfx {

bool PlanarShadowReceiver::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void PlanarShadowReceiver::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix(m_Name);
    archive.exchange("useReceiveShadowToBackGround", &m_ReceivesShadowOnBackground, false);
    archive.popPrefix();
}

}  // namespace gfx
