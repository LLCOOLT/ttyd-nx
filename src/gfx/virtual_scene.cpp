// gfx::VirtualScene.

#include "gfx/virtual_scene.h"

#include "gfx/param_archive.h"

namespace gfx {

void VirtualScene::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("virtual_scene");
    archive.exchange("captureRangeScale", &m_CaptureRangeScale, m_CaptureRangeScale);
    archive.exchange("captureRangeOffset", &m_CaptureRangeOffset, m_CaptureRangeOffset);
    archive.exchange("enablePostEffect", &m_EnablesPostEffect, m_EnablesPostEffect);
    archive.exchange("blurSamplingCount", &m_BlurSamplingCount, m_BlurSamplingCount);
    archive.exchange("blurIntensity", &m_BlurIntensity, m_BlurIntensity);
    archive.exchange("blurBias", &m_BlurBias, m_BlurBias);
    archive.popPrefix();
}

}  // namespace gfx
