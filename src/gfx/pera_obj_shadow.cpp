// gfx::PeraObjShadow.

#include "gfx/pera_obj_shadow.h"

#include <string>

#include <string>

#include <string>

#include <string>

#include "gfx/manager.h"
#include "gfx/param_archive.h"
#include "gfx/param_archive.h"
#include "gfx/param_archive.h"
#include "gfx/param_archive.h"

namespace gfx {

bool PeraObjShadow::destroy() {
    m_Manager->delayDelete(this);
    return false;
}

void PeraObjShadow::draw(CommandBuffer& buffer) {
    drawMain(buffer, -1);
    drawPost(buffer);
}

bool PeraObjShadow::drawMain(CommandBuffer& buffer, int taskIndex) {
    _drawCore(buffer, taskIndex, false);
    return true;
}

// Stays U: main computes the command buffer's address after the texture slot is read (4 bytes
// shorter); the same two calls in DecalRendererOnShadow::drawShadow do not match either.
void PeraObjShadow::bindShadowTexture(CommandBuffer& buffer) {
    buffer.current().SetTextureAndSampler(11, nn::gfx::ShaderStage_Pixel, m_ShadowTexture->getSlot(),
                                          m_ShadowSampler.m_Slot);
    buffer.current().SetTextureAndSampler(11, nn::gfx::ShaderStage_Compute, m_ShadowTexture->getSlot(),
                                          m_ShadowSampler.m_Slot);
}

// Stays U (2508 against 2528 bytes): main keeps the two "disableScaleOffsetVolumeForNPC" calls
// apart (false when reading, true when the flag is set) where the compiler here joins them into
// one, and exchanges x27 and x28 in the channel loop.
void PeraObjShadow::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("pera_shadow");
    bool visible = !isHiddenByParams();
    archive.exchange("visible", &visible, visible);
    if (archive.m_IsReading) {
        setHiddenByParams(!visible);
    }
    archive.exchange("maxChannelCount", &m_MaxChannelCount, m_MaxChannelCount);
    for (s32 i = 0; i < m_MaxChannelCount; i++) {
        Channel& channel = m_Channels[i];
        std::string suffix = i == 0 ? "" : std::to_string(i + 1);
        archive.exchange(("thresholdAngleDeg" + suffix).c_str(), &channel.m_ThresholdAngleDeg,
                         channel.m_ThresholdAngleDeg);
        archive.exchange(("useOffsetLightDir" + suffix).c_str(), &channel.m_UseOffsetLightDir,
                         channel.m_UseOffsetLightDir);
        archive.exchange(("enableDarknessFade" + suffix).c_str(), &channel.m_EnableDarknessFade,
                         channel.m_EnableDarknessFade);
        archive.exchange(("darknessMinRate" + suffix).c_str(), &channel.m_DarknessMinRate, channel.m_DarknessMinRate);
        archive.exchange(("darknessMaxRate" + suffix).c_str(), &channel.m_DarknessMaxRate, channel.m_DarknessMaxRate);
        archive.exchange(("enableBlurFade" + suffix).c_str(), &channel.m_EnableBlurFade, channel.m_EnableBlurFade);
        archive.exchange(("blurMinRate" + suffix).c_str(), &channel.m_BlurMinRate, channel.m_BlurMinRate);
        archive.exchange(("blurMaxRate" + suffix).c_str(), &channel.m_BlurMaxRate, channel.m_BlurMaxRate);
        archive.exchange(("usePeraShadowDarkness" + suffix).c_str(), &channel.m_UsesDarkness, channel.m_UsesDarkness);
        if (archive.m_IsReading || channel.m_UsesDarkness) {
            archive.exchange(("peraShadowDarkness" + suffix).c_str(), &channel.m_Darkness, channel.m_Darkness);
        }
        archive.exchange(("usePeraShadowLightDir" + suffix).c_str(), &channel.m_UsesDir, channel.m_UsesDir);
        archive.exchange(("altitude" + suffix).c_str(), &channel.m_Altitude, channel.m_Altitude);
        archive.exchange(("azimuth" + suffix).c_str(), &channel.m_Azimuth, channel.m_Azimuth);
        archive.exchange(("darknessMappingMin" + suffix).c_str(), &channel.m_DarknessMappingMin,
                         channel.m_DarknessMappingMin);
        archive.exchange(("shadowMappingNear" + suffix).c_str(), &channel.m_ShadowMappingNear,
                         channel.m_ShadowMappingNear);
        archive.exchange(("enableCutY" + suffix).c_str(), &channel.m_EnableCutY, channel.m_EnableCutY);
        archive.exchange(("thresholdCutY" + suffix).c_str(), &channel.m_ThresholdCutY, channel.m_ThresholdCutY);
        archive.exchange(("ignoreMinimumVariance" + suffix).c_str(), &channel.m_IgnoreMinimumVariance,
                         channel.m_IgnoreMinimumVariance);
    }
    if (archive.m_IsReading) {
        archive.exchange("disableScaleOffsetVolumeForNPC", &m_DisableScaleOffsetVolumeForNpc, false);
    } else if (m_DisableScaleOffsetVolumeForNpc) {
        archive.exchange("disableScaleOffsetVolumeForNPC", &m_DisableScaleOffsetVolumeForNpc,
                         m_DisableScaleOffsetVolumeForNpc);
    }
    archive.exchange("limitBreakMode", &m_LimitBreakMode, m_LimitBreakMode);
    archive.exchange("useHighLevelShadowTexForNPC", &m_UsesHighQualityForNpc, m_UsesHighQualityForNpc);
    archive.exchange("blurSamplingCount", &m_BlurSamplingCount, m_BlurSamplingCount);
    archive.exchange("blurIntensity", &m_BlurIntensity, m_BlurIntensity);
    archive.exchange("blurBias", &m_BlurBias, m_BlurBias);
    archive.popPrefix();
}

}  // namespace gfx
