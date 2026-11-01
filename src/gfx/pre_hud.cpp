// gfx::PreHUD.

#include "gfx/pre_hud.h"

#include "gfx/param_archive.h"

namespace gfx {

void PreHUD::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_SharpenStrength = 3.0f;
        m_RoundColorLimit = 1.0f;
    }
    archive.pushPrefix("sharpen");
    if (archive.m_IsReading || m_RoundColorLimit != 1.0f) {
        archive.exchange("round_color_limit", &m_RoundColorLimit, m_RoundColorLimit);
    }
    archive.popPrefix();
}

}  // namespace gfx
