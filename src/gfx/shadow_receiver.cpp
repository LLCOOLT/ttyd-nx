// gfx::ShadowReceiver.

#include "gfx/shadow_receiver.h"

#include "gfx/manager.h"
#include "gfx/param_archive.h"

namespace gfx {

void ShadowReceiver::exchangeParams(ParamArchive& archive) {
    if (archive.m_IsReading) {
        m_ReversesPeraCharaNormalOffset = false;
        m_ReceivesSunDynamicOnBase = true;
        m_SunShadowDarkness = 40;
        m_PointLightShadowDarkness = 100;
        m_OmniShadowBias = 0.25f;
        m_SunShadowToOcclusion = 0;
    }
    archive.pushPrefix("receiveShadow");
    archive.exchange("reversePeraCharaNormalOffset", &m_ReversesPeraCharaNormalOffset,
                     m_ReversesPeraCharaNormalOffset);
    archive.exchange("receiveSunDynamicOnBase", &m_ReceivesSunDynamicOnBase, m_ReceivesSunDynamicOnBase);
    archive.exchange("sunShadowDarkness", &m_SunShadowDarkness, m_SunShadowDarkness);
    archive.exchange("pointLightShadowDarkness", &m_PointLightShadowDarkness, m_PointLightShadowDarkness);
    archive.exchange("omniShadowBias", &m_OmniShadowBias, m_OmniShadowBias);
    archive.exchange("sunShadowToOcclusion", &m_SunShadowToOcclusion, m_SunShadowToOcclusion);
    if (archive.m_IsReading) {
        bool normalOffset = true;
        archive.exchange("normalOffset", &normalOffset, true);
        m_Manager->m_Renderer->setUsesNormalOffset(normalOffset);
        s32 appliedType = 0;
        archive.exchange("appliedType", &appliedType, 0);
        m_Manager->m_Renderer->setAppliedType(appliedType);
        s32 silhouetteType = 0;
        archive.exchange("silhouetteType", &silhouetteType, 0);
        m_Manager->m_Renderer->setSilhouetteType(silhouetteType);
        nn::util::Vector4fType scale = {nn::util::neon::VectorSet(0.0f, 0.2f, 0.2f, 0.0f)};
        archive.exchange("normalOffsetScaleParams", &scale, {{0.0f, 0.2f, 0.2f, 0.0f}});
        m_ScalesNormalOffset = scale._v[0] == 1.0f;
        m_NormalOffsetScale[0] = scale._v[1];
        m_NormalOffsetScale[1] = scale._v[2];
        m_NormalOffsetBias = scale._v[3] + 0.2f;
    } else {
        bool normalOffset = m_Manager->m_Renderer->m_UsesNormalOffset;
        archive.exchange("normalOffset", &normalOffset, normalOffset);
        s32 appliedType = m_Manager->m_Renderer->m_AppliedType;
        archive.exchange("appliedType", &appliedType, appliedType);
        s32 silhouetteType = m_Manager->m_Renderer->m_SilhouetteType;
        archive.exchange("silhouetteType", &silhouetteType, silhouetteType);
        nn::util::Vector4fType scale = {nn::util::neon::VectorSet(m_ScalesNormalOffset ? 1.0f : 0.0f, m_NormalOffsetScale[0],
                                         m_NormalOffsetScale[1], m_NormalOffsetBias - 0.2f)};
        archive.exchange("normalOffsetScaleParams", &scale, scale);
    }
    archive.exchange("useDisableSunShadowMask", &m_UsesDisableSunShadowMask, m_UsesDisableSunShadowMask);
    archive.popPrefix();
}

}  // namespace gfx
