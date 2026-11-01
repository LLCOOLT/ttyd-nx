// gfx::AuroraFilmRenderer.

#include "gfx/aurora_film_renderer.h"

#include "gfx/light_base.h"
#include "gfx/param_archive.h"

namespace gfx {

bool AuroraFilmRenderer::destroy() {
    return true;
}

void AuroraFilmRenderer::exchangeParams(ParamArchive& archive) {
    archive.pushPrefix("aurora_film");
    if (exchangeVisible(archive)) {
        Params& params = m_Params;
        archive.exchange("diffuseColor", &params.m_DiffuseColor, params.m_DiffuseColor);
        archive.exchange("specularIblIntensity", &params.m_SpecularIblIntensity, params.m_SpecularIblIntensity);
        archive.exchange("altitude", &params.m_Altitude, params.m_Altitude);
        archive.exchange("azimuth", &params.m_Azimuth, params.m_Azimuth);
        if (archive.m_IsReading) {
            params.m_DirLightDirection = CalcLightDirection(params.m_Azimuth, params.m_Altitude);
        }
        archive.exchange("dirLightColor", &params.m_DirLightColor, params.m_DirLightColor);
        archive.exchange("waterFall_UseUniqueDirLight", &params.m_WaterFallUsesUniqueDirLight,
                         params.m_WaterFallUsesUniqueDirLight);
        archive.exchange("waterFallDetailParamsX", &params.m_WaterFallDetailParams[0],
                         params.m_WaterFallDetailParams[0]);
        archive.exchange("waterFallDetailParamsY", &params.m_WaterFallDetailParams[1],
                         params.m_WaterFallDetailParams[1]);
        archive.exchange("pond_UseUniqueDirLight", &params.m_PondUsesUniqueDirLight, params.m_PondUsesUniqueDirLight);
        archive.exchange("pondAnmScale", &params.m_PondAnmScale, params.m_PondAnmScale);
        archive.exchange("auroraRepeat", &params.m_AuroraRepeat, params.m_AuroraRepeat);
        archive.exchange("pondDetailParamsX", &params.m_PondDetailParams[0], params.m_PondDetailParams[0]);
        archive.exchange("pondDetailParamsY", &params.m_PondDetailParams[1], params.m_PondDetailParams[1]);
        archive.exchange("bubbleBlower_UseUniqueDirLight", &params.m_BubbleBlowerUsesUniqueDirLight,
                         params.m_BubbleBlowerUsesUniqueDirLight);
        archive.exchange("bubbleBlowerAnmScale", &params.m_BubbleBlowerAnmScale, params.m_BubbleBlowerAnmScale);
        archive.exchange("bubbleBlowerRepeat", &params.m_BubbleBlowerRepeat, params.m_BubbleBlowerRepeat);
        archive.exchange("bubbleBlowerColorNoiseX", &params.m_BubbleBlowerColorNoise[0],
                         params.m_BubbleBlowerColorNoise[0]);
        archive.exchange("bubbleBlowerColorNoiseY", &params.m_BubbleBlowerColorNoise[1],
                         params.m_BubbleBlowerColorNoise[1]);
        archive.exchange("bubbleBlowerShapeNoiseX", &params.m_BubbleBlowerShapeNoise[0],
                         params.m_BubbleBlowerShapeNoise[0]);
        archive.exchange("bubbleBlowerShapeNoiseY", &params.m_BubbleBlowerShapeNoise[1],
                         params.m_BubbleBlowerShapeNoise[1]);
        archive.exchange("bubbleBlowerShapeNoiseZ", &params.m_BubbleBlowerShapeNoise[2],
                         params.m_BubbleBlowerShapeNoise[2]);
        archive.exchange("bubbleBlowerEnableShaderScroll", &params.m_BubbleBlowerEnablesShaderScroll,
                         params.m_BubbleBlowerEnablesShaderScroll);
        archive.exchange("bubbleBlowerPondStartScrollOffset", &params.m_BubbleBlowerPondStartScrollOffset,
                         params.m_BubbleBlowerPondStartScrollOffset);
        archive.exchange("bubbleBlowerWaterFallAnmScale", &params.m_BubbleBlowerWaterFallAnmScale,
                         params.m_BubbleBlowerWaterFallAnmScale);
    }
    archive.popPrefix();
}

}  // namespace gfx
