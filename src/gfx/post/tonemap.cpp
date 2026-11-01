// gfx::post::Tonemap.

#include "gfx/post/tonemap.h"

#include "gfx/param_archive.h"

namespace gfx {
namespace post {

void Tonemap::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Curve.m_MaxBrightness = 1.0f;
        m_Curve.m_Contrast = 1.0f;
        m_Curve.m_LinearSectionStart = 0.22f;
        m_Curve.m_LinearSectionLength = 0.4f;
        m_Curve.m_BlackTightness = 1.33f;
        m_Curve.m_BlackPedestal = 0.0f;
        m_Curve.m_Exponent = 1.0f;
        m_Vignette = Vignette();
    }
    archive.pushPrefix("tonemap");
    archive.pushPrefix("triple");
    Curve& curve = m_Curve;
    archive.exchange("maxBrightness", &curve.m_MaxBrightness, curve.m_MaxBrightness);
    archive.exchange("contrast", &curve.m_Contrast, curve.m_Contrast);
    archive.exchange("linearSectionStart", &curve.m_LinearSectionStart, curve.m_LinearSectionStart);
    archive.exchange("linearSectionLength", &curve.m_LinearSectionLength, curve.m_LinearSectionLength);
    archive.exchange("blackTightness", &curve.m_BlackTightness, curve.m_BlackTightness);
    archive.exchange("blackPedestal", &curve.m_BlackPedestal, curve.m_BlackPedestal);
    archive.exchange("exponent", &curve.m_Exponent, curve.m_Exponent);
    archive.popPrefix();
    archive.popPrefix();
    archive.pushPrefix("vignette");
    Vignette& vignette = m_Vignette;
    archive.exchange("visible", &vignette.m_IsVisible, vignette.m_IsVisible);
    archive.exchange("type", &vignette.m_Type, vignette.m_Type);
    archive.exchange("ellipse", &vignette.m_IsEllipse, vignette.m_IsEllipse);
    archive.exchange("radius", &vignette.m_Radius, vignette.m_Radius);
    archive.exchange("softness", &vignette.m_Softness, vignette.m_Softness);
    archive.exchange("falloff", &vignette.m_Falloff, vignette.m_Falloff);
    archive.exchange("ditherIntensity", &vignette.m_DitherIntensity, vignette.m_DitherIntensity);
    archive.popPrefix();
}

}  // namespace post
}  // namespace gfx
