// gfx::OffScreenShadowObj.

#include "gfx/off_screen_shadow_obj.h"

#include "gfx/param_archive.h"

namespace gfx {

void OffScreenShadowObj::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("drop_shadow");
    Params& params = m_Params;
    archive.exchange("enableShadow", &params.m_EnablesShadow, params.m_EnablesShadow);
    archive.exchange("enableFrameBufferShadow", &params.m_EnablesFrameBufferShadow, params.m_EnablesFrameBufferShadow);
    archive.exchange("m_azimuth", &params.m_Azimuth, params.m_Azimuth);
    archive.exchange("m_altitude", &params.m_Altitude, params.m_Altitude);
    archive.exchange("resolutionLevel", &params.m_ResolutionLevel, params.m_ResolutionLevel);
    archive.exchange("useSceneShadowOffset", &params.m_UsesSceneShadowOffset, params.m_UsesSceneShadowOffset);
    archive.exchange("dropShadowDarkness", &params.m_DropShadowDarkness, params.m_DropShadowDarkness);
    archive.exchange("maxShadowDarknessCorrection", &params.m_MaxShadowDarknessCorrection,
                     params.m_MaxShadowDarknessCorrection);
    archive.exchange("dropShadowAmount", &params.m_DropShadowAmount, params.m_DropShadowAmount);
    archive.exchange("shadowColor", &params.m_ShadowColor, params.m_ShadowColor);
    archive.exchange("blurSamplingCount", &params.m_BlurSamplingCount, params.m_BlurSamplingCount);
    archive.exchange("blurIntensity", &params.m_BlurIntensity, params.m_BlurIntensity);
    archive.exchange("blurBias", &params.m_BlurBias, params.m_BlurBias);
    archive.exchange("near", &params.m_Near, params.m_Near);
    archive.exchange("far", &params.m_Far, params.m_Far);
    archive.exchange("cameraOffset", &params.m_CameraOffset, params.m_CameraOffset);
    archive.exchange("useDistanceBlurFade", &params.m_UsesDistanceBlurFade, params.m_UsesDistanceBlurFade);
    archive.exchange("blurFadeStartDistance", &params.m_BlurFadeStartDistance, params.m_BlurFadeStartDistance);
    archive.exchange("blurFadeEndDistance", &params.m_BlurFadeEndDistance, params.m_BlurFadeEndDistance);
    archive.exchange("maxBlurIntensity", &params.m_MaxBlurIntensity, params.m_MaxBlurIntensity);
    archive.exchange("maxBlurBias", &params.m_MaxBlurBias, params.m_MaxBlurBias);
    archive.exchange("useDistanceFade", &params.m_UsesDistanceFade, params.m_UsesDistanceFade);
    archive.exchange("fadeStartDistance", &params.m_FadeStartDistance, params.m_FadeStartDistance);
    archive.exchange("fadeEndDistance", &params.m_FadeEndDistance, params.m_FadeEndDistance);
    archive.exchange("lightingBlendRate", &params.m_LightingBlendRate, params.m_LightingBlendRate);
    archive.exchange("useHalfBlur", &params.m_UsesHalfBlur, true);
    archive.exchange("useRangeCheck", &params.m_UsesRangeCheck, true);
    archive.popPrefix();
    m_AppliedParams = m_Params;
}

}  // namespace gfx
