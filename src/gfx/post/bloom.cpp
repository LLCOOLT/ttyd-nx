// gfx::post::Bloom.

#include "gfx/post/bloom.h"

#include "gfx/param_archive.h"

namespace gfx {
namespace post {

void Bloom::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_Threshold = 1.0f;
        m_Power = 1.0f;
        m_CustomThreshold = 1.0f;
        m_CustomPower = 1.0f;
        m_BlendFactor = 1.0f;
        m_IsMaskBinarization = false;
        m_EnablesFastMode = false;
        m_EnablesBloom = true;
        m_EnablesSmoothFilter = false;
        m_UsesMeshBloomMask = false;
    }
    archive.pushPrefix("bloom");
    bool visible = exchangeVisible(archive);
    bool expensive = !archive.m_IsReading && m_Quality != QUALITY_CHEAP;
    if (visible) {
        archive.exchange("isMaskBinarization", &m_IsMaskBinarization, m_IsMaskBinarization);
        archive.exchange("threshold", &m_Threshold, m_Threshold);
        archive.exchange("power", &m_Power, m_Power);
        archive.exchange("custom_threshold", &m_CustomThreshold, m_CustomThreshold);
        archive.exchange("custom_power", &m_CustomPower, m_CustomPower);
        archive.exchange("blendfactor", &m_BlendFactor, m_BlendFactor);
        archive.exchange("expensiveOption", &expensive, expensive);
        archive.exchange("meshBloomMask", &m_UsesMeshBloomMask, m_UsesMeshBloomMask);
        archive.exchange("enableFastMode", &m_EnablesFastMode, m_EnablesFastMode);
        archive.exchange("enableSmoothFilter", &m_EnablesSmoothFilter, m_EnablesSmoothFilter);
        archive.exchange("enableBloom", &m_EnablesBloom, m_EnablesBloom);
    }
    if (archive.m_IsReading) {
        m_Quality = expensive ? QUALITY_EXPENSIVE : QUALITY_CHEAP;
    }
    archive.popPrefix();
}

}  // namespace post
}  // namespace gfx
