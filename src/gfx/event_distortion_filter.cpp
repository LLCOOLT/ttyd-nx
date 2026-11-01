// gfx::EventDistortionFilter.

#include "gfx/event_distortion_filter.h"

#include "gfx/param_archive.h"

namespace gfx {

void EventDistortionFilter::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_IgnoresRadius = false;
        m_SavesForEvent = false;
        m_InnerRadius = 0.0f;
        m_OuterRadius = 0.01f;
        m_ClipPosY = 0.0f;
        m_ClipPosZ = 0.0f;
        m_AmplitudeBasePosZ = 0.0f;
        m_AmplitudeMaxPosZ = 0.0f;
        m_AmplitudeMax = 0.0f;
        m_ClipsYZ = false;
        m_Amplitude = 0.0f;
        m_HorizontalDistortionCycleU = 0.0f;
        m_HorizontalDistortionCycleV = 0.0f;
        m_Speed = 0.0f;
        m_Angle = 0;
        m_Center = nn::util::Vector3f::ConstantZero;
        m_ScreenCenter = nn::util::Vector3f::ConstantZero;
    }
    archive.pushPrefix("distortionFilter");
    bool visible = exchangeVisible(archive);
    archive.exchange("saveForEvent", &m_SavesForEvent, m_SavesForEvent);
    if (visible || m_SavesForEvent) {
        archive.exchange("ignoreRadiusEnable", &m_IgnoresRadius, m_IgnoresRadius);
        archive.exchange("innerRadius", &m_InnerRadius, m_InnerRadius);
        archive.exchange("outerRadius", &m_OuterRadius, m_OuterRadius);
        archive.exchange("amplitude", &m_Amplitude, m_Amplitude);
        archive.exchange("speed", &m_Speed, m_Speed);
        archive.exchange("angle", &m_Angle, m_Angle);
        archive.exchange("horizontalDistortionCycleU", &m_HorizontalDistortionCycleU, m_HorizontalDistortionCycleU);
        archive.exchange("horizontalDistortionCycleV", &m_HorizontalDistortionCycleV, m_HorizontalDistortionCycleV);
        archive.exchange("clipYZ", &m_ClipsYZ, m_ClipsYZ);
        archive.exchange("clipPosZ", &m_ClipPosZ, m_ClipPosZ);
        archive.exchange("clipPosY", &m_ClipPosY, m_ClipPosY);
        archive.exchange("amplitude_basePosZ", &m_AmplitudeBasePosZ, m_AmplitudeBasePosZ);
        archive.exchange("amplitude_maxPosZ", &m_AmplitudeMaxPosZ, m_AmplitudeMaxPosZ);
        archive.exchange("amplitude_max", &m_AmplitudeMax, m_AmplitudeMax);
    }
    archive.popPrefix();
}

}  // namespace gfx
